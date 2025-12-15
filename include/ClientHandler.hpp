#pragma once
#include <memory>
#include <string>
#include "UserManager.hpp"

class KVStore;

class ClientHandler {
public:
    ClientHandler(int client_fd, std::shared_ptr<KVStore> store, std::shared_ptr<UserManager> user_manager);
    ~ClientHandler();

    void handle();

private:
    int client_fd_;
    std::shared_ptr<KVStore> store_;
    std::shared_ptr<UserManager> user_manager_;
    bool authenticated_;
    bool is_admin_;
    std::string username_;

    // Helper methods
    bool send_all(const char* data, std::size_t len);
    bool send_string(const std::string& s);
    void trim_crlf(std::string& s);
    void split_once(const std::string& s, char sep, std::string& token, std::string& rest);
    bool valid_key(const std::string& key);

    // Command handlers
    void handle_auth_command(const std::string& args);
    void handle_get_command(const std::string& args);
    void handle_set_command(const std::string& args);
    void handle_del_command(const std::string& args);

    // Admin-only user management commands
    void handle_useradd_command(const std::string& args);
    void handle_userdel_command(const std::string& args);
    void handle_userpasswd_command(const std::string& args);
    void handle_userlist_command(const std::string& args);

    // Helper for admin authorization
    bool require_admin_auth(const std::string& command_name);
};





