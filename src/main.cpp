#include "TcpServer.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <signal.h>
// Print how to use the program
static TcpServer *g_server = nullptr;

static void print_usage(const char* progname) {
    std::fprintf(stderr,
                 "Usage: %s [port] [num_threads] [wal_file] [users_file]\n"
                 "  port         : TCP port to listen on (default: 5000)\n"
                 "  num_threads  : worker threads (default: hardware_concurrency or 4)\n"
                 "  wal_file     : WAL file path (default: data.wal)\n"
                 "  users_file   : users config file path (default: users.conf)\n",
                 progname);
}

extern "C" void sigterm_handler(int sig){
    (void) sig;
    if (g_server) g_server->stop();
}


int main(int argc, char* argv[]) {
    std::uint16_t port = 5000;
    std::size_t num_threads = std::thread::hardware_concurrency();
    if (num_threads == 0) {
        num_threads = 4; // fallback if hardware_concurrency is not implemented
    }
    std::string wal_file = "data.wal";
    std::string users_file = "users.conf";

    if (argc >= 2) {
        char* end = nullptr;
        long p = std::strtol(argv[1], &end, 10);
        if (*end != '\0' || p <= 0 || p > 65535) {
            std::fprintf(stderr, "Invalid port: %s\n", argv[1]);
            print_usage(argv[0]);
            return 1;
        }
        port = static_cast<std::uint16_t>(p);
    }

    if (argc >= 3) {
        char* end = nullptr;
        long t = std::strtol(argv[2], &end, 10);
        if (*end != '\0' || t <= 0) {
            std::fprintf(stderr, "Invalid num_threads: %s\n", argv[2]);
            print_usage(argv[0]);
            return 1;
        }
        num_threads = static_cast<std::size_t>(t);
    }

    if (argc >= 4) {
        wal_file = argv[3];
    }

    if (argc >= 5) {
        users_file = argv[4];
    }
    ::signal(SIGINT,  sigterm_handler);    
    ::signal(SIGTERM, sigterm_handler);    
    ::signal(SIGPIPE, SIG_IGN);

    std::fprintf(stdout,
                 "Starting server on port %u with %zu worker threads\n",
                 static_cast<unsigned>(port), num_threads);
    std::fprintf(stdout,
                 "WAL file: %s\n", wal_file.c_str());
    std::fprintf(stdout,
                 "Users file: %s\n", users_file.c_str());

    try {
        TcpServer server(port, num_threads, wal_file, users_file);
        g_server = &server;
        server.run();  // blocking call: enters accept loop
    } catch (const std::exception& ex) {
        std::fprintf(stderr, "Fatal error: %s\n", ex.what());
        return 1;
    } catch (...) {
        std::fprintf(stderr, "Fatal error: unknown exception\n");
        return 1;
    }

    return 0;
}
