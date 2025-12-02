#include "KVStore.hpp"

#include <utility>  // std::move
#include <cstdio>   // optional logging

void KVStore::set(const std::string& key, const std::string& value) {
    // Writer needs exclusive access to the shared data.
    std::unique_lock<std::shared_mutex> lock(mtx_);
    map_[key] = value;
    // optional debug:
    // std::fprintf(stdout, "KVStore::set key='%s' size=%zu\n", key.c_str(), map_.size());
}

bool KVStore::get(const std::string& key, std::string& out_value) const {
    // Multiple readers may run concurrently.
    std::shared_lock<std::shared_mutex> lock(mtx_);
    auto it = map_.find(key);
    if (it == map_.end()) return false;
    out_value = it->second;
    return true;
}

bool KVStore::remove(const std::string& key) {
    std::unique_lock<std::shared_mutex> lock(mtx_);
    auto n = map_.erase(key);
    return n > 0;
}

size_t KVStore::size() const {
    std::shared_lock<std::shared_mutex> lock(mtx_);
    return map_.size();
}
