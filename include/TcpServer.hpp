#pragma once

#include <cstdint>
#include <cstddef>
#include <memory>
#include <atomic>
#include "KVStore.hpp"
#include "ThreadPool.hpp"
#include "UserManager.hpp"

// TcpServer: simple blocking acceptor + handoff to ThreadPool.
class TcpServer {
public:
    // Construct server that will listen on 'port' and use 'num_threads' workers.
    TcpServer(std::uint16_t port, std::size_t num_threads,
              const std::string& wal_file = "data.wal",
              const std::string& users_file = "users.conf");

    // Close listening fd on destruction.
    ~TcpServer();

    // Blocking run: enter accept loop.
    void run();
    void stop();

private:
    int listen_fd_ = -1;
    std::uint16_t port_;
    ThreadPool pool_;
    std::shared_ptr<KVStore> store_;
    std::shared_ptr<UserManager> user_manager_;
    std::atomic<bool> stopping_{false};
    // Helpers
    void setup_listening_socket();
    void accept_loop();
};
