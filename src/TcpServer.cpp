#include "TcpServer.hpp"
#include "ClientHandler.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

TcpServer::TcpServer(std::uint16_t port, std::size_t num_threads)
    : listen_fd_(-1),
      port_(port),
      pool_(num_threads),
      store_(std::make_shared<KVStore>()) {
    setup_listening_socket();
}

TcpServer::~TcpServer() {
    if (listen_fd_ >= 0) {
        if (close(listen_fd_) < 0) {
            std::fprintf(stderr, "Warning: close(listen_fd_) failed: %s\n",
                         std::strerror(errno));
        }
        listen_fd_ = -1;
    }
}

void TcpServer::setup_listening_socket() {
    listen_fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd_ < 0) {
        int e = errno;
        char buf[128];
        std::snprintf(buf, sizeof(buf), "socket() failed: %s", std::strerror(e));
        throw std::runtime_error(buf);
    }

    int opt = 1;
    if (::setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        int e = errno;
        char buf[128];
        std::snprintf(buf, sizeof(buf),
                      "setsockopt(SO_REUSEADDR) failed: %s", std::strerror(e));
        ::close(listen_fd_);
        listen_fd_ = -1;
        throw std::runtime_error(buf);
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port_);

    if (::bind(listen_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        int e = errno;
        char buf[256];
        std::snprintf(buf, sizeof(buf),
                      "bind() failed on port %u: %s",
                      static_cast<unsigned>(port_), std::strerror(e));
        ::close(listen_fd_);
        listen_fd_ = -1;
        throw std::runtime_error(buf);
    }

    if (::listen(listen_fd_, SOMAXCONN) < 0) {
        int e = errno;
        char buf[128];
        std::snprintf(buf, sizeof(buf), "listen() failed: %s", std::strerror(e));
        ::close(listen_fd_);
        listen_fd_ = -1;
        throw std::runtime_error(buf);
    }

    std::fprintf(stdout, "TcpServer: listening on port %u (fd=%d)\n",
                 static_cast<unsigned>(port_), listen_fd_);
}

void TcpServer::run() {
    accept_loop();
}

void TcpServer::accept_loop() {
    for (;;) {
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);

        int client_fd = ::accept(listen_fd_,
                                 reinterpret_cast<sockaddr*>(&client_addr),
                                 &client_len);
        if (client_fd < 0) {
            if (errno == EINTR) {
                continue;
            }

            std::fprintf(stderr, "TcpServer: accept() failed: %s\n", std::strerror(errno));
            continue;
        }

        auto store_copy = store_;

        char ip_str[INET_ADDRSTRLEN] = {0};
        if (::inet_ntop(AF_INET, &client_addr.sin_addr, ip_str, sizeof(ip_str)) == nullptr) {
            std::snprintf(ip_str, sizeof(ip_str), "unknown");
        }
        unsigned client_port = static_cast<unsigned>(ntohs(client_addr.sin_port));
        std::fprintf(stdout, "TcpServer: accepted fd=%d from %s:%u\n", client_fd, ip_str, client_port);

        pool_.submit([client_fd, store_copy]() {
            handle_client(client_fd, store_copy);
        });
    }
}
