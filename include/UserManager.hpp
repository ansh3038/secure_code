#pragma once

#include <string>
#include <unordered_map>
#include <vector>

class UserManager {
public:
    explicit UserManager(const std::string& config_file = "users.conf");
    ~UserManager();

    // Load users from configuration file
    bool loadUsers();

    // Validate username/password combination
    bool validateCredentials(const std::string& username, const std::string& password);

    // Add a new user
    bool addUser(const std::string& username, const std::string& password);

    // Remove a user
    bool removeUser(const std::string& username);

    // Change user password
    bool changePassword(const std::string& username, const std::string& new_password);

    // Get list of usernames (for client API)
    std::vector<std::string> getUserList() const;

    // Save users to configuration file
    bool saveUsers();

private:
    std::string config_file_;
    std::unordered_map<std::string, std::string> users_; // username -> encrypted_password

    // Simple encryption/decryption (XOR-based for learning purposes)
    std::string encryptPassword(const std::string& password);
    std::string decryptPassword(const std::string& encrypted_password);

    // Helper to generate encryption key
    std::string getEncryptionKey();
};

