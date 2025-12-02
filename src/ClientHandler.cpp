#include "ClientHandler.hpp"
#include "KVStore.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <sys/socket.h>
#include <unistd.h>

// Maximum allowed single-line command length (prevents memory blowups).
static constexpr std::size_t MAX_LINE_LEN = 8192;
// Limits for key/value lengths to keep storage predictable.
static constexpr std::size_t MAX_KEY_LEN = 256;
static constexpr std::size_t MAX_VALUE_LEN = 4096;

// Helper: send all bytes in 'data'. Returns true on success, false on fatal send error.
static bool send_all(int fd, const char* data, std::size_t len) {
    std::size_t total = 0;
    while (total < len) {
        ssize_t n = ::send(fd, data + total, len - total, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (n == 0) {
            // Shouldn't normally happen for send, treat as error.
            return false;
        }
        total += static_cast<std::size_t>(n);
    }
    return true;
}

static bool send_string(int fd, const std::string& s) {
    return send_all(fd, s.data(), s.size());
}

// RAII for client fd: ensures fd is closed on scope exit (unless set to -1).
struct FdCloser {
    int fd;
    explicit FdCloser(int fd_) : fd(fd_) {}
    ~FdCloser() {
        if (fd >= 0) {
            ::close(fd);
        }
    }
    // release ownership (so caller can manage closing manually)
    int release() {
        int tmp = fd;
        fd = -1;
        return tmp;
    }
};

// Trim trailing '\r' and '\n' from a line (in place).
static void trim_crlf(std::string& s) {
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) {
        s.pop_back();
    }
}

// Very small helper to split the first token and the rest.
// If no separator found, token == whole string, rest == empty.
static void split_once(const std::string& s, char sep,
                       std::string& token, std::string& rest) {
    std::size_t p = s.find(sep);
    if (p == std::string::npos) {
        token = s;
        rest.clear();
    } else {
        token = s.substr(0, p);
        rest = s.substr(p + 1);
    }
}

// Validate a key: non-empty, no whitespace, not too long.
static bool valid_key(const std::string& key) {
    if (key.empty() || key.size() > MAX_KEY_LEN) return false;
    for (char c : key) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') return false;
    }
    return true;
}

void handle_client(int client_fd, std::shared_ptr<KVStore> store) {
    FdCloser closer(client_fd); // ensures close on exit

    // Read buffer holds bytes received but not yet processed into lines.
    std::string read_buf;
    read_buf.reserve(1024);

    char tmp[4096];

    for (;;) {
        ssize_t n = ::recv(client_fd, tmp, sizeof(tmp), 0);
        if (n == 0) {
            // Peer closed connection gracefully.
            return;
        }
        if (n < 0) {
            if (errno == EINTR) continue; // retry
            std::fprintf(stderr, "handle_client: recv() failed: %s\n", std::strerror(errno));
            return;
        }

        // Append received bytes to buffer
        read_buf.append(tmp, static_cast<std::size_t>(n));

        // Defensive check: if the buffer grows beyond some sane upper bound, deny.
        if (read_buf.size() > MAX_LINE_LEN) {
            std::fprintf(stderr, "handle_client: client sent too long line (> %zu), closing\n", MAX_LINE_LEN);
            send_string(client_fd, "ERR line too long\n");
            return;
        }

        // Process all full lines (terminated by '\n') in read_buf.
        std::size_t line_start = 0;
        while (true) {
            std::size_t nl = read_buf.find('\n', line_start);
            if (nl == std::string::npos) {
                // Move any processed prefix out of the buffer to keep it small.
                if (line_start > 0) {
                    read_buf.erase(0, line_start);
                }
                break;
            }

            // Extract the line including possible CRLF.
            std::string line = read_buf.substr(line_start, nl - line_start + 1);
            line_start = nl + 1; // advance for next iteration

            trim_crlf(line);
            if (line.empty()) {
                // ignore empty lines
                continue;
            }

            // Parse the command name (first token)
            std::string cmd;
            std::string args;
            split_once(line, ' ', cmd, args);

            if (cmd == "QUIT") {
                // polite goodbye
                send_string(client_fd, "BYE\n");
                return;
            } else if (cmd == "GET") {
                // args should be the key (no additional tokens)
                std::string key = args;
                // strip leading spaces
                while (!key.empty() && key.front() == ' ') key.erase(0,1);
                if (!valid_key(key)) {
                    send_string(client_fd, "ERR invalid key\n");
                    continue;
                }

                std::string value;
                if (store->get(key, value)) {
                    if (value.size() > MAX_VALUE_LEN) {
                        send_string(client_fd, "ERR value too large\n");
                        continue;
                    }
                    if (!send_all(client_fd, "VALUE ", 6)) return;
                    if (!send_all(client_fd, value.data(), value.size())) return;
                    if (!send_all(client_fd, "\n", 1)) return;
                } else {
                    send_string(client_fd, "NOT_FOUND\n");
                }
            } else if (cmd == "SET") {
                // args: "<key> <value...>"
                std::string key;
                std::string value_part;
                split_once(args, ' ', key, value_part);
                // trim leading space of key if any
                while (!key.empty() && key.front() == ' ') key.erase(0,1);
                // trim leading space of value_part
                while (!value_part.empty() && value_part.front() == ' ') value_part.erase(0,1);

                if (!valid_key(key)) {
                    send_string(client_fd, "ERR invalid key\n");
                    continue;
                }
                if (value_part.size() > MAX_VALUE_LEN) {
                    send_string(client_fd, "ERR value too large\n");
                    continue;
                }

                store->set(key, value_part);
                send_string(client_fd, "OK\n");
            } else {
                send_string(client_fd, "ERR unknown command\n");
            }
        } // end processing lines within read_buf
    } // end recv loop
}
