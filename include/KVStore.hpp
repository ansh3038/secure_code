#pragma once

#include <shared_mutex>
#include <unordered_map>
#include <cstdio>
#include <string>


class KVStore{
public:	
	KVStore() = default;
	~KVStore() = default;
	
	void set(const std::string& key, const std::string& val);

	bool get(const std::string& key, std::string& val) const;

	bool remove(const std::string& key);

	size_t size() const;

private:
	
	mutable std::shared_mutex mtx_;
	std::unordered_map<std::string, std::string> map_;
};
