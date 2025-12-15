// src/KVStore.cpp
#include "KVStore.hpp"

#include <fcntl.h>       // open flags
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>      // ::write, ::fsync, ::close, ::read
#include <cerrno>
#include <cstring>
#include <system_error>
#include <stdexcept>
#include <fstream>
#include <sstream>
#include <vector>
#include <iostream>

KVStore::KVStore(const std::string& wal_path)
    : wal_fd_(-1), wal_path_(wal_path)   // initialize wal_fd_ first to match declaration order
{
    // Open WAL (create if missing) in append mode.
    wal_fd_ = ::open(wal_path_.c_str(), O_CREAT | O_WRONLY | O_APPEND, 0644);
    if (wal_fd_ < 0) {
        throw std::system_error(errno, std::generic_category(), "KVStore: open wal failed");
    }

    // Replay existing WAL into map_
    try {
        replay_wal();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "KVStore ctor: replay_wal failed: %s\n", e.what());
        // keep running with empty map_
    }
}

KVStore::~KVStore() {
    if (wal_fd_ >= 0) {
        ::close(wal_fd_);
        wal_fd_ = -1;
    }
}

//
// low-level helper: ensure all bytes are written
//
static void write_all_fd(int fd, const void* data, size_t len) {
    const char* p = static_cast<const char*>(data);
    size_t total = 0;
    while (total < len) {
        ssize_t w = ::write(fd, p + total, len - total);
        if (w < 0) {
            if (errno == EINTR) continue;
            throw std::system_error(errno, std::generic_category(), "write failed");
        }
        total += static_cast<size_t>(w);
    }
}

static void write_str_fd(int fd, const std::string& s) {
    write_all_fd(fd, s.data(), s.size());
}

//
// Public API
//

void KVStore::set(const std::string& key, const std::string& val) {
    if (key.find('\n') != std::string::npos || val.find('\n') != std::string::npos) {
        throw std::invalid_argument("key/value must not contain newline");
    }

    // prepare WAL line (text)
    std::string line;
    line.reserve(4 + key.size() + 1 + val.size() + 1);
    line.append("SET ");
    line.append(key);
    line.push_back(' ');
    line.append(val);
    line.push_back('\n');

    // 1) write WAL under wal_mtx_ to prevent interleaving
    {
        std::lock_guard<std::mutex> wl(wal_mtx_);
        write_str_fd(wal_fd_, line);
        if (::fsync(wal_fd_) != 0) {
            int e = errno;
            std::fprintf(stderr, "KVStore::set: fsync failed: %s\n", std::strerror(e));
            throw std::system_error(e, std::generic_category(), "fsync failed");
        }
    }

    // 2) apply to in-memory map_ under exclusive lock
    {
        std::unique_lock<std::shared_mutex> l(mtx_);
        map_[key] = val;
    }
}

bool KVStore::get(const std::string& key, std::string& val) const {
    std::shared_lock<std::shared_mutex> l(mtx_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    val = it->second;
    return true;
}

bool KVStore::del(const std::string& key) {
    if (key.find('\n') != std::string::npos) {
        throw std::invalid_argument("key must not contain newline");
    }

    // prepare WAL line
    std::string line;
    line.reserve(4 + key.size() + 1);
    line.append("DEL ");
    line.append(key);
    line.push_back('\n');

    // 1) write WAL
    {
        std::lock_guard<std::mutex> wl(wal_mtx_);
        write_str_fd(wal_fd_, line);
        if (::fsync(wal_fd_) != 0) {
            int e = errno;
            std::fprintf(stderr, "KVStore::del: fsync failed: %s\n", std::strerror(e));
            throw std::system_error(e, std::generic_category(), "fsync failed");
        }
    }

    // 2) apply to in-memory map_
    {
        std::unique_lock<std::shared_mutex> l(mtx_);
        auto it = map_.find(key);
        if (it == map_.end()) return false;
        map_.erase(it);
        return true;
    }
}

size_t KVStore::size() const{
    std::shared_lock<std::shared_mutex> l(mtx_);
    return map_.size();
}


//
// WAL replay (text-based)
// - Reads all lines, drops last line if file does not end with '\n' (partial write)
// - Applies SET/DEL to in-memory map_ (without re-appending to WAL)
//
void KVStore::replay_wal() {
    std::ifstream ifs(wal_path_, std::ios::in | std::ios::binary);
    if (!ifs.is_open()) {
        // no WAL; nothing to replay
        return;
    }

    std::vector<std::string> lines;
    std::string line;
    while (std::getline(ifs, line)) {
        lines.push_back(line); // getline removes trailing '\n'
    }

    // Detect whether file ends with newline; if not, last line is partial and must be dropped.
    bool drop_last_partial = false;
    {
        std::ifstream tail(wal_path_, std::ios::in | std::ios::binary);
        if (tail.is_open()) {
            tail.seekg(0, std::ios::end);
            std::streamoff sz = tail.tellg();
            if (sz > 0) {
                tail.seekg(sz - 1);
                char last = 0;
                tail.get(last);
                if (last != '\n' && !lines.empty()) {
                    drop_last_partial = true;
                }
            }
        }
    }
    if (drop_last_partial) {
        std::fprintf(stderr, "KVStore::replay_wal: dropping partial last line from WAL\n");
        lines.pop_back();
    }

    size_t applied = 0;
    for (const auto& l : lines) {
        if (l.empty()) continue;
        std::istringstream iss(l);
        std::string cmd;
        if (!(iss >> cmd)) continue;

        if (cmd == "SET") {
            std::string key;
            if (!(iss >> key)) continue;
            std::string val;
            // remainder (including spaces) is value
            std::getline(iss, val);
            if (!val.empty() && val.front() == ' ') val.erase(0,1);
            {
                std::unique_lock<std::shared_mutex> wl(mtx_);
                map_[key] = val;
            }
            applied++;
        } else if (cmd == "DEL") {
            std::string key;
            if (!(iss >> key)) continue;
            {
                std::unique_lock<std::shared_mutex> wl(mtx_);
                map_.erase(key);
            }
            applied++;
        } else {
            std::fprintf(stderr, "KVStore::replay_wal: unknown cmd '%s'\n", cmd.c_str());
        }
    }

    std::fprintf(stderr, "KVStore::replay_wal: applied %zu records\n", applied);
}
