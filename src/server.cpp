
#include "server/server.hpp"
#include "server/network.hpp"
#include "server/http_parser.hpp"
#include "server/http_response.hpp"
#include "server/api_handler.hpp"
#include "server/item_store.hpp"

#include <cerrno>
#include <csignal>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <poll.h>

namespace http_server {
namespace {

volatile std::sig_atomic_t stop_requested = 0;

void stopHandler(int) {
    stop_requested = 1;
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

bool waitReadable(int fd) {
    while (!stop_requested) {
        pollfd descriptor{fd, POLLIN, 0};

        const int ready = poll(&descriptor, 1, 200);

        if (ready > 0) {
            return !stop_requested &&
                   !(descriptor.revents & POLLNVAL);
        }

        if (ready < 0 && errno != EINTR) {
            throw std::runtime_error("poll failed");
        }
    }

    return false;
}

bool sendAll(int fd, std::string_view data) {
    while (!data.empty()) {
        const int sent = NetworkServer::sendToSocket(
            fd, data.data(), data.size());

        if (sent < 0 && errno == EINTR && !stop_requested) {
            continue;
        }

        if (sent <= 0) {
            return false;
        }

        data.remove_prefix(static_cast<std::size_t>(sent));
    }

    return true;
}

void handleClient(int fd, ItemStore& store) {
    HttpParser parser;
    char buffer[4096];

    while (!stop_requested) {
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
            HttpResponse response = handleApiRequest(*result.request, store);

            if (stop_requested) {
                response.keep_alive = false;
            }

            if (!sendAll(fd, response.serialize()) ||
                !response.keep_alive) {
                return;
            }

            continue;
        }

        if (!waitReadable(fd)) {
            return;
        }

        const int count = NetworkServer::readFromSocket(
            fd, buffer, sizeof(buffer));

        if (count < 0 && errno == EINTR) {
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
    stop_requested = 0;
    setupSignals();

    NetworkServer network(config_.port);
    ItemStore store;

    while (waitReadable(network.getServerSocket())) {
        int client_fd;

        try {
            client_fd = network.acceptClient();
        } catch (const std::runtime_error&) {
            if (stop_requested) {
                break;
            }
            throw;
        }

        try {
            handleClient(client_fd, store);
        } catch (...) {
            NetworkServer::closeSocket(client_fd);
            throw;
        }

        NetworkServer::closeSocket(client_fd);
    }

    std::cout << "Server stopped\n";
    return 0;
}

} // namespace http_server
