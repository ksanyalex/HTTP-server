#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

#include "server/network.hpp"

#include <iostream>
#include <cassert>
#include <cstring>
#include <cstdlib>
#include <string>
#include <thread>
#include <chrono>

using namespace http_server;

void test_create_server() {
    std::cout << "Test 1: Creating server on port 18080..." << std::endl;

    NetworkServer server(18080);

    std::cout << "[OK] Server created successfully" << std::endl;
}

void test_bind_to_busy_port() {
    std::cout << "Test 2: Binding to busy port..." << std::endl;

    NetworkServer server1(18081);

    bool caught = false;
    try {
        NetworkServer server2(18081);
    } catch (const std::runtime_error& e) {
        caught = true;
        std::cout << "Caught expected exception: " << e.what() << std::endl;
    }

    if (!caught) {
        std::cerr << "Error: should throw exception when port is busy" << std::endl;
        std::exit(1);
    }

    std::cout << "[OK] Busy port test passed" << std::endl;
}

void test_read_write() {
    std::cout << "Test 3: Read/write through socket..." << std::endl;

    NetworkServer server(18082);

    std::thread client_thread([&server]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

        int client_fd = socket(AF_INET, SOCK_STREAM, 0);
        if (client_fd < 0) {
            std::cerr << "Failed to create client socket" << std::endl;
            return;
        }

        struct sockaddr_in server_address;
        std::memset(&server_address, 0, sizeof(server_address));
        server_address.sin_family = AF_INET;
        server_address.sin_port = htons(18082);
        server_address.sin_addr.s_addr = inet_addr("127.0.0.1");

        if (connect(client_fd, (struct sockaddr*)&server_address, sizeof(server_address)) < 0) {
            std::cerr << "Failed to connect to server" << std::endl;
            close(client_fd);
            return;
        }

        const char* message = "GET /test HTTP/1.1\r\nHost: localhost\r\n\r\n";
        NetworkServer::sendToSocket(client_fd, message, std::strlen(message));

        // Ждём ответ от сервера перед закрытием сокета
        char response_buffer[1024];
        int bytes_read = NetworkServer::readFromSocket(client_fd, response_buffer, sizeof(response_buffer) - 1);

        if (bytes_read > 0) {
            response_buffer[bytes_read] = '\0';
            std::string response(response_buffer);
            if (response.find("200 OK") == std::string::npos) {
                std::cerr << "Warning: unexpected response: " << response << std::endl;
            }
        }

        NetworkServer::closeSocket(client_fd);
    });

    int client_fd = server.acceptClient();

    char buffer[1024];
    int bytes_read = NetworkServer::readFromSocket(client_fd, buffer, sizeof(buffer) - 1);

    if (bytes_read <= 0) {
        std::cerr << "Error: failed to read from client" << std::endl;
        NetworkServer::closeSocket(client_fd);
        std::exit(1);
    }

    buffer[bytes_read] = '\0';

    std::string received(buffer);
    if (received.find("GET /test HTTP/1.1") == std::string::npos) {
        std::cerr << "Error: received wrong data: " << received << std::endl;
        NetworkServer::closeSocket(client_fd);
        std::exit(1);
    }

    const char* response = "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nHello";
    int bytes_sent = NetworkServer::sendToSocket(client_fd, response, std::strlen(response));

    if (bytes_sent <= 0) {
        std::cerr << "Error: failed to send response" << std::endl;
        NetworkServer::closeSocket(client_fd);
        std::exit(1);
    }

    NetworkServer::closeSocket(client_fd);
    client_thread.join();

    std::cout << "[OK] Read/write test passed" << std::endl;
}

int main() {
    std::cout << "=== Running network tests ===" << std::endl;

    test_create_server();
    test_bind_to_busy_port();
    test_read_write();

    std::cout << "=== All network tests passed ===" << std::endl;
    return 0;
}
