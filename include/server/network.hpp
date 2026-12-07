#pragma once
#include <cstdint>
#include <string>

namespace http_server {

class NetworkServer {
public:
    
    explicit NetworkServer(uint16_t port, int backlog = 128);
    
    ~NetworkServer();
    
    NetworkServer(const NetworkServer&) = delete;
    NetworkServer& operator=(const NetworkServer&) = delete;
    
    int acceptClient();
    
    static int readFromSocket(int socket_fd, char* buffer, size_t buffer_size);
    
    static int sendToSocket(int socket_fd, const char* data, size_t data_size);
    
    static void closeSocket(int socket_fd);
    
    int getServerSocket() const { return server_fd_; }

private:
    int server_fd_;
};

}  // namespace http_server