#pragma once

#include <shared_mutex>
#include <unordered_map>
#include <cstdio>
#include <string>
#include <mutex>
#include <string>

class KVStore{
public:	
	explicit KVStore(const std::string& wal_path = "data.wal");
	~KVStore();
	
	void set(const std::string& key, const std::string& val);

	bool get(const std::string& key, std::string& val) const;

	bool del(const std::string& key);

	size_t size() const;

private:
	
	mutable std::shared_mutex mtx_;
	std::unordered_map<std::string, std::string> map_;
	
	int wal_fd_ = -1;
	std::string wal_path_;
	std::mutex wal_mtx_;

	void open_wal();
	void append_wal_set(const std::string &key, const std::string& val);
	void append_wal_del(const std::string &key);
	void replay_wal();
};
