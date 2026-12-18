#include "server/network.hpp"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstring>
#include <stdexcept>
#include <iostream>
#include <cerrno>

namespace http_server {

NetworkServer::NetworkServer(uint16_t port, int backlog) {
    // Создаём TCP-сокет
    server_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd_ < 0) {
        throw std::runtime_error("Failed to create socket");
    }
    
    // Разрешаем повторное использование порта (чтобы не ждать после перезапуска)
    int opt = 1;
    if (setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        close(server_fd_);
        throw std::runtime_error("Failed to set socket options");
    }
    
    // Настраиваем адрес
    struct sockaddr_in address;
    std::memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;  // Слушаем на всех интерфейсах
    address.sin_port = htons(port);
    
    // Привязываем сокет к порту
    if (bind(server_fd_, (struct sockaddr*)&address, sizeof(address)) < 0) {
        close(server_fd_);
        throw std::runtime_error("Failed to bind to port " + std::to_string(port));
    }
    
    // Начинаем слушать соединения
    if (listen(server_fd_, backlog) < 0) {
        close(server_fd_);
        throw std::runtime_error("Failed to listen on port " + std::to_string(port));
    }
    
    std::cout << "Server listening on port " << port << std::endl;
}

NetworkServer::~NetworkServer() {
    if (server_fd_ >= 0) {
        close(server_fd_);
    }
}


int NetworkServer::acceptClient() {
    struct sockaddr_in client_address;
    socklen_t client_len = sizeof(client_address);

    int client_fd = accept(
        server_fd_,
        (struct sockaddr*)&client_address,
        &client_len
    );

    if (client_fd < 0) {
        if (errno == EINTR ||
            errno == EAGAIN ||
            errno == EWOULDBLOCK ||
            errno == ECONNABORTED) {
            return -1;
        }

        throw std::runtime_error(
            "Failed to accept client connection");
    }

    std::cout << "Client connected: "
              << inet_ntoa(client_address.sin_addr)
              << ":" << ntohs(client_address.sin_port)
              << std::endl;

    return client_fd;
}


int NetworkServer::readFromSocket(int socket_fd, char* buffer, size_t buffer_size) {
    ssize_t bytes_read = read(socket_fd, buffer, buffer_size);
    if (bytes_read < 0) {
        return -1;  // Ошибка
    }
    return static_cast<int>(bytes_read);
}

int NetworkServer::sendToSocket(int socket_fd, const char* data, size_t data_size) {
    ssize_t bytes_sent = write(socket_fd, data, data_size);
    if (bytes_sent < 0) {
        return -1;  // Ошибка
    }
    return static_cast<int>(bytes_sent);
}

void NetworkServer::closeSocket(int socket_fd) {
    if (socket_fd >= 0) {
        close(socket_fd);
    }
}

}  // namespace http_server