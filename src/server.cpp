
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
#include <thread>
#include <fcntl.h>
#include <poll.h>
#include <cstddef>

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

    void release() noexcept {
        fd_ = -1;
    }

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

bool waitReadable(int fd, bool client = false) {
    const auto deadline = std::chrono::steady_clock::now() + 10s;

    while (!stopping()) {
        if (client &&
            std::chrono::steady_clock::now() >= deadline) {
            return false;
        }

        pollfd descriptor{fd, POLLIN, 0};

        const int ready = poll(&descriptor, 1, 200);

        if (ready > 0) {
            return !stopping() &&
                   !(descriptor.revents & POLLNVAL);
        }

        if (ready < 0 && errno != EINTR) {
            throw std::runtime_error("poll failed");
        }
    }

    return false;
}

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

void handleClient(int fd, ItemStore& store) {
    constexpr std::size_t kMaxRequestsPerConnection = 32;
    std::size_t requests_handled = 0;

    HttpParser parser;
    char buffer[4096];

    while (!stopping()) {
        const auto result = parser.parseNext();

        if (result.status == ParseStatus::Error) {
            HttpResponse response;
            response.status = 400;
            response.body = R"({"error":"Bad Request"})";
            response.keep_alive = false;

            sendAll(fd, response.serialize());
            return;
        }

        if (result.status == ParseStatus::Complete) {
            HttpResponse response =
                handleApiRequest(*result.request, store);

            ++requests_handled;

            if (stopping() ||
                requests_handled >= kMaxRequestsPerConnection) {
                response.keep_alive = false;
            }

            if (!sendAll(fd, response.serialize()) ||
                !response.keep_alive) {
                return;
            }

            continue;
        }

        if (!waitReadable(fd, true)) {
            return;
        }

        const int count = NetworkServer::readFromSocket(
            fd, buffer, sizeof(buffer));

        if (count < 0 &&
            (errno == EINTR ||
             errno == EAGAIN ||
             errno == EWOULDBLOCK)) {
            continue;
        }

        if (count <= 0) {
            return;
        }

        parser.append(std::string_view(
            buffer, static_cast<std::size_t>(count)));
    }
}

} // namespace

Server::Server(Config config) : config_(config) {}

int Server::run() {
    stop_requested.store(false, std::memory_order_relaxed);
    setupSignals();

    ItemStore store;

    WorkerPool pool(config_.threads, [&store](int fd) {
        ClientSocket client(fd);
        handleClient(fd, store);
    });

    try {
        NetworkServer network(config_.port);

        setNonBlocking(network.getServerSocket());

        std::cout << "Worker threads: "
                  << pool.size() << '\n';

        while (waitReadable(network.getServerSocket())) {
            const int client_fd = network.acceptClient();

            if (client_fd < 0) {
                continue;
            }

            ClientSocket client(client_fd);

            setNonBlocking(client_fd);

            while (!stopping()) {
                if (pool.submit(client_fd)) {
                    client.release();
                    break;
                }

                std::this_thread::sleep_for(1ms);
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
