#pragma once

#include <cstdint>
#include <cstddef>
#include <memory>

#include "KVStore.hpp"
#include "ThreadPool.hpp"

// TcpServer: simple blocking acceptor + handoff to ThreadPool.
class TcpServer {
public:
    // Construct server that will listen on 'port' and use 'num_threads' workers.
    TcpServer(std::uint16_t port, std::size_t num_threads);

    // Close listening fd on destruction.
    ~TcpServer();

    // Blocking run: enter accept loop.
    void run();

private:
    int listen_fd_ = -1;
    std::uint16_t port_;
    ThreadPool pool_;
    std::shared_ptr<KVStore> store_;

    // Helpers
    void setup_listening_socket();
    void accept_loop();
};
