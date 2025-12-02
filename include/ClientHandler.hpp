#pragma once
#include <memory>

class KVStore;

void handle_client(int client_fd, std::shared_ptr<KVStore> store);


