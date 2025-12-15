#include "TcpServer.hpp"
#include "ClientHandler.hpp"
#include "UserManager.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

TcpServer::TcpServer(std::uint16_t port, std::size_t num_threads,
                     const std::string& wal_file, const std::string& users_file)
    : listen_fd_(-1),
      port_(port),
      pool_(num_threads),
      store_(std::make_shared<KVStore>(wal_file)),
      user_manager_(std::make_shared<UserManager>(users_file)) {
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

    struct sockaddr_in client_addr;
    while (!stopping_.load(std::memory_order_relaxed)) {
        socklen_t client_len = sizeof(client_addr);

        int client_fd = ::accept(listen_fd_, reinterpret_cast<struct sockaddr*>(&client_addr), &client_len);
        if (client_fd < 0) {
            if (stopping_.load(std::memory_order_relaxed)) {
                break;
            }
            if (errno == EINTR) {
                continue; // interrupted by signal, re-loop
            }
            if (errno == EBADF || errno == EINVAL) {
                break;
            }
            std::fprintf(stderr, "TcpServer: accept error: %s\n", std::strerror(errno));
            continue;
        }

        if (stopping_.load(std::memory_order_relaxed)) {
            ::shutdown(client_fd, SHUT_RDWR);
            ::close(client_fd);
            break;
        }
        auto store_copy = store_;
        auto user_manager_copy = user_manager_;
        auto client_handler = std::make_shared<ClientHandler>(client_fd, store_copy, user_manager_copy);
        pool_.submit([client_handler]() {
            client_handler->handle();
        });
    }
    try {
        pool_.shutdown(); // implement in ThreadPool
        pool_.join();
    } 
    catch (...) {
    }
}

void TcpServer::stop(){
    bool expected = false;
    if (!stopping_.compare_exchange_strong(expected, true)){
        return;
    }
    if (listen_fd_ >= 0){
        ::shutdown(listen_fd_, SHUT_RDWR);
        ::close(listen_fd_);
        listen_fd_ = -1;
    }
}

