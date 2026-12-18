#include "server/server.hpp"
#include "server/network.hpp"
#include "server/http_parser.hpp"
#include "server/http_response.hpp"
#include "server/api_handler.hpp"
#include "server/item_store.hpp"
#include "server/worker_pool.hpp"

#include <atomic>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <cstddef>
#include <deque>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <utility>
#include <vector>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>

namespace http_server {
namespace {

using namespace std::chrono_literals;

static_assert(std::atomic<bool>::is_always_lock_free);

std::atomic<bool> stop_requested{false};

bool stopping() noexcept {
    return stop_requested.load(std::memory_order_relaxed);
}

void stopHandler(int) noexcept {
    stop_requested.store(true, std::memory_order_relaxed);
}

void setupSignals() {
    struct sigaction action{};
    sigemptyset(&action.sa_mask);
    action.sa_handler = stopHandler;

    if (sigaction(SIGINT, &action, nullptr) == -1 ||
        sigaction(SIGTERM, &action, nullptr) == -1) {
        throw std::runtime_error("Failed to configure stop signals");
    }

    action.sa_handler = SIG_IGN;

    if (sigaction(SIGPIPE, &action, nullptr) == -1) {
        throw std::runtime_error("Failed to ignore SIGPIPE");
    }
}

class ClientSocket {
public:
    explicit ClientSocket(int fd) : fd_(fd) {}

    ~ClientSocket() {
        NetworkServer::closeSocket(fd_);
    }

    ClientSocket(const ClientSocket&) = delete;
    ClientSocket& operator=(const ClientSocket&) = delete;

    ClientSocket(ClientSocket&& other) noexcept
        : fd_(std::exchange(other.fd_, -1)) {}

private:
    int fd_;
};

void setNonBlocking(int fd) {
    const int flags = fcntl(fd, F_GETFL, 0);

    if (flags == -1 ||
        fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        throw std::runtime_error("Failed to set non-blocking mode");
    }
}

// Wake the dispatcher when a worker finishes, without polling idle
// client sockets from inside the worker pool.
class WakePipe {
public:
    WakePipe() {
        int fds[2];
        if (::pipe(fds) < 0) {
            throw std::runtime_error("Failed to create wake pipe");
        }
        read_fd_ = fds[0];
        write_fd_ = fds[1];
        try {
            setNonBlocking(read_fd_);
            setNonBlocking(write_fd_);
        } catch (...) {
            ::close(read_fd_);
            ::close(write_fd_);
            throw;
        }
    }

    ~WakePipe() {
        ::close(read_fd_);
        ::close(write_fd_);
    }

    WakePipe(const WakePipe&) = delete;
    WakePipe& operator=(const WakePipe&) = delete;

    int fd() const noexcept { return read_fd_; }

    void notify() noexcept {
        const char byte = 1;
        while (::write(write_fd_, &byte, 1) < 0 && errno == EINTR) {}
        // EAGAIN means the pipe already contains a wake notification.
    }

    void drain() noexcept {
        char bytes[4096];
        // Bound the loop so a busy set of workers cannot delay dispatch.
        for (int i = 0; i < 16; ++i) {
            const auto n = ::read(read_fd_, bytes, sizeof(bytes));
            if (n < 0 && errno == EINTR) {
                continue;
            }
            if (n <= 0) {
                break;
            }
        }
    }

private:
    int read_fd_;
    int write_fd_;
};

bool sendAll(int fd, std::string_view data) {
    const auto deadline = std::chrono::steady_clock::now() + 5s;

    while (!data.empty()) {
        if (std::chrono::steady_clock::now() >= deadline) {
            return false;
        }

        const int sent = NetworkServer::sendToSocket(
            fd, data.data(), data.size());

        if (sent > 0) {
            data.remove_prefix(static_cast<std::size_t>(sent));
            continue;
        }

        if (sent < 0 && errno == EINTR) {
            continue;
        }

        if (sent < 0 &&
            (errno == EAGAIN || errno == EWOULDBLOCK)) {

            pollfd descriptor{fd, POLLOUT, 0};

            const int ready = poll(&descriptor, 1, 200);

            if (ready < 0 && errno != EINTR) {
                return false;
            }

            if (ready > 0 &&
                (descriptor.revents &
                 (POLLERR | POLLHUP | POLLNVAL))) {
                return false;
            }

            continue;
        }

        return false;
    }

    return true;
}

// Parser state belongs to the TCP connection, not to a worker.
struct Connection {
    Connection(int socket_fd, ClientSocket&& owner)
        : fd(socket_fd), socket(std::move(owner)) {}

    const int fd;
    ClientSocket socket;
    HttpParser parser;
    std::chrono::steady_clock::time_point idle_since =
        std::chrono::steady_clock::now();
};

enum class SliceResult {
    Wait,
    Again,
    Close
};

SliceResult handleClientSlice(Connection& connection, ItemStore& store) {
    constexpr std::size_t kRequestsPerSlice = 32;
    constexpr std::size_t kReadsPerSlice = 64;
    std::size_t requests = 0;
    std::size_t reads = 0;

    const int fd = connection.fd;
    auto& parser = connection.parser;
    char buffer[4096];

    while (!stopping()) {
        const auto result = parser.parseNext();

        if (result.status == ParseStatus::Error) {
            HttpResponse response;
            response.status = 400;
            response.body = R"({"error":"Bad Request"})";
            response.keep_alive = false;

            sendAll(fd, response.serialize());
            return SliceResult::Close;
        }

        if (result.status == ParseStatus::Complete) {
            HttpResponse response =
                handleApiRequest(*result.request, store);

            if (stopping()) {
                response.keep_alive = false;
            }

            if (!sendAll(fd, response.serialize()) ||
                !response.keep_alive) {
                return SliceResult::Close;
            }

            if (++requests >= kRequestsPerSlice) {
                // Yield to other connections, but preserve this socket
                // and any pipelined requests buffered in its parser.
                return SliceResult::Again;
            }

            continue;
        }

        if (reads >= kReadsPerSlice) {
            return SliceResult::Again;
        }

        const int count = NetworkServer::readFromSocket(
            fd, buffer, sizeof(buffer));

        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                // No input currently available: yield the worker.
                return SliceResult::Wait;
            }
            return SliceResult::Close;
        }

        if (count == 0) {
            return SliceResult::Close;
        }

        ++reads;
        parser.append(std::string_view(
            buffer, static_cast<std::size_t>(count)));
    }

    return SliceResult::Close;
}

using ConnectionPtr = std::unique_ptr<Connection>;

struct Completion {
    ConnectionPtr connection;
    SliceResult result;
};

// This mutex protects only ownership transfer of connection state.
// WorkerPool still uses the original lock-free MPMC queue for tasks.
class Handoff {
public:
    void put(ConnectionPtr& connection) {
        const int fd = connection->fd;
        std::lock_guard lock(mutex_);
        auto [it, inserted] = submitted_.try_emplace(fd);
        if (!inserted) {
            throw std::logic_error("Connection submitted twice");
        }
        it->second = std::move(connection);
    }

    ConnectionPtr take(int fd) {
        std::lock_guard lock(mutex_);
        auto it = submitted_.find(fd);
        if (it == submitted_.end()) {
            return {};
        }
        auto connection = std::move(it->second);
        submitted_.erase(it);
        return connection;
    }

    void complete(ConnectionPtr connection, SliceResult result) {
        std::lock_guard lock(mutex_);
        completed_.push_back({std::move(connection), result});
    }

    std::deque<Completion> collect() {
        std::deque<Completion> result;
        std::lock_guard lock(mutex_);
        result.swap(completed_);
        return result;
    }

private:
    std::mutex mutex_;
    std::unordered_map<int, ConnectionPtr> submitted_;
    std::deque<Completion> completed_;
};

class NotifyOnExit {
public:
    explicit NotifyOnExit(WakePipe& wake) : wake_(wake) {}
    ~NotifyOnExit() { wake_.notify(); }

    NotifyOnExit(const NotifyOnExit&) = delete;
    NotifyOnExit& operator=(const NotifyOnExit&) = delete;

private:
    WakePipe& wake_;
};

} // namespace

Server::Server(Config config) : config_(config) {}

int Server::run() {
    stop_requested.store(false, std::memory_order_relaxed);
    setupSignals();

    ItemStore store;
    WakePipe wake;
    Handoff handoff;

    WorkerPool pool(config_.threads, [&store, &wake, &handoff](int fd) {
        NotifyOnExit notify(wake);
        auto connection = handoff.take(fd);
        if (!connection) {
            return;
        }

        const auto result = handleClientSlice(*connection, store);

        if (result != SliceResult::Close && !stopping()) {
            handoff.complete(std::move(connection), result);
        }
        // Otherwise RAII closes the socket. The worker exception handler
        // also remains safe: local ownership is destroyed on unwind.
    });

    try {
        NetworkServer network(config_.port);
        setNonBlocking(network.getServerSocket());

        std::cout << "Worker threads: " << pool.size() << '\n';

        // Only the dispatcher accesses idle and ready.
        std::unordered_map<int, ConnectionPtr> idle;
        std::deque<ConnectionPtr> ready;
        std::vector<pollfd> descriptors;

        while (!stopping()) {
            // Drain before collecting, so no completion wakeup is lost.
            wake.drain();

            for (auto& completion : handoff.collect()) {
                auto& connection = completion.connection;
                if (completion.result == SliceResult::Again) {
                    ready.push_back(std::move(connection));
                } else {
                    connection->idle_since =
                        std::chrono::steady_clock::now();
                    const int fd = connection->fd;
                    idle.emplace(fd, std::move(connection));
                }
            }

            // Submit in FIFO order. If the bounded MPMC queue is full,
            // retain ownership and wait for a worker notification.
            while (!ready.empty() && !stopping()) {
                const int fd = ready.front()->fd;
                handoff.put(ready.front());

                if (!pool.submit(fd)) {
                    ready.front() = handoff.take(fd);
                    break;
                }

                ready.pop_front();
            }

            if (stopping()) {
                break;
            }

            const auto now = std::chrono::steady_clock::now();

            descriptors.clear();
            descriptors.push_back({network.getServerSocket(), POLLIN, 0});
            descriptors.push_back({wake.fd(), POLLIN, 0});

            for (auto it = idle.begin(); it != idle.end();) {
                if (now - it->second->idle_since >= 10s) {
                    it = idle.erase(it);
                } else {
                    descriptors.push_back({it->first, POLLIN, 0});
                    ++it;
                }
            }

            const int events =
                ::poll(descriptors.data(), descriptors.size(), 200);

            if (events < 0) {
                if (errno == EINTR) {
                    continue;
                }
                throw std::runtime_error("poll failed");
            }

            if (stopping()) {
                break;
            }

            if (events == 0) {
                continue;
            }

            // Dispatch existing clients before accepting new connections.
            for (std::size_t i = 2; i < descriptors.size(); ++i) {
                const auto& descriptor = descriptors[i];
                if (!descriptor.revents) {
                    continue;
                }

                auto it = idle.find(descriptor.fd);
                if (it == idle.end()) {
                    continue;
                }

                if (descriptor.revents & POLLNVAL) {
                    idle.erase(it);
                    continue;
                }

                // A hangup may also have buffered data, so let the
                // worker perform the final read before closing.
                if (descriptor.revents & (POLLIN | POLLHUP | POLLERR)) {
                    ready.push_back(std::move(it->second));
                    idle.erase(it);
                }
            }

            if (descriptors[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
                throw std::runtime_error("Listening socket failed");
            }

            if (descriptors[1].revents & (POLLERR | POLLHUP | POLLNVAL)) {
                throw std::runtime_error("Wake pipe failed");
            }

            if (descriptors[0].revents & POLLIN) {
                // Bound accept work so existing clients aren't starved.
                for (int i = 0; i < 64 && !stopping(); ++i) {
                    const int fd = network.acceptClient();
                    if (fd < 0) {
                        break;
                    }

                    ClientSocket guard(fd);
                    setNonBlocking(fd);
                    auto connection =
                        std::make_unique<Connection>(fd, std::move(guard));

                    // Try reading immediately; if no data is ready,
                    // the worker yields and the dispatcher polls it.
                    ready.push_back(std::move(connection));
                }
            }
        }
    } catch (...) {
        stop_requested.store(true, std::memory_order_relaxed);
        pool.stop();
        throw;
    }

    stop_requested.store(true, std::memory_order_relaxed);
    pool.stop();

    std::cout << "Server stopped\n";
    return 0;
}

} // namespace http_server
