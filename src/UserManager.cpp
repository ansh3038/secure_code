#include "UserManager.hpp"

#include <fstream>
#include <sstream>
#include <iostream>
#include <iomanip>
#include <cstdio>

UserManager::UserManager(const std::string& config_file)
    : config_file_(config_file) {
    // Load users on construction
    if (!loadUsers()) {
        std::fprintf(stderr, "UserManager: Warning - could not load users from %s\n",
                     config_file_.c_str());
    }
}

UserManager::~UserManager() {
    // Optionally save on destruction (for now, we'll skip this)
}

bool UserManager::loadUsers() {
    std::ifstream file(config_file_);
    if (!file.is_open()) {
        // Create default users if file doesn't exist
        users_["admin"] = encryptPassword("secret123");
        users_["user"] = encryptPassword("password");
        return saveUsers(); // Save the default users
    }

    users_.clear();
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') {
            continue; // Skip empty lines and comments
        }

        std::istringstream iss(line);
        std::string username, encrypted_password;
        if (iss >> username >> encrypted_password) {
            users_[username] = encrypted_password;
        }
    }

    std::fprintf(stderr, "UserManager: Loaded %zu users from %s\n",
                 users_.size(), config_file_.c_str());
    return true;
}

bool UserManager::validateCredentials(const std::string& username, const std::string& password) {
    auto it = users_.find(username);
    if (it == users_.end()) {
        return false; // User not found
    }

    std::string decrypted_password = decryptPassword(it->second);
    return decrypted_password == password;
}

bool UserManager::addUser(const std::string& username, const std::string& password) {
    if (username.empty() || password.empty()) {
        return false;
    }

    users_[username] = encryptPassword(password);
    return true;
}

bool UserManager::removeUser(const std::string& username) {
    auto it = users_.find(username);
    if (it == users_.end()) {
        return false; // User not found
    }

    users_.erase(it);
    return true;
}

bool UserManager::changePassword(const std::string& username, const std::string& new_password) {
    if (new_password.empty()) {
        return false;
    }

    auto it = users_.find(username);
    if (it == users_.end()) {
        return false; // User not found
    }

    it->second = encryptPassword(new_password);
    return true;
}

std::vector<std::string> UserManager::getUserList() const {
    std::vector<std::string> usernames;
    usernames.reserve(users_.size());

    for (const auto& pair : users_) {
        usernames.push_back(pair.first);
    }

    return usernames;
}

bool UserManager::saveUsers() {
    std::ofstream file(config_file_);
    if (!file.is_open()) {
        std::fprintf(stderr, "UserManager: Error - could not open %s for writing\n",
                     config_file_.c_str());
        return false;
    }

    file << "# User configuration file\n";
    file << "# Format: username encrypted_password\n";
    file << "\n";

    for (const auto& pair : users_) {
        file << pair.first << " " << pair.second << "\n";
    }

    return true;
}

std::string UserManager::encryptPassword(const std::string& password) {
    std::string key = getEncryptionKey();
    std::string encrypted = password;

    for (size_t i = 0; i < encrypted.length(); ++i) {
        encrypted[i] ^= key[i % key.length()];
    }

    // Convert to hex for storage
    std::ostringstream hex_stream;
    hex_stream << std::hex << std::setfill('0');
    for (unsigned char c : encrypted) {
        hex_stream << std::setw(2) << (int)c;
    }

    return hex_stream.str();
}

std::string UserManager::decryptPassword(const std::string& encrypted_hex) {
    // Convert from hex
    std::string encrypted;
    for (size_t i = 0; i < encrypted_hex.length(); i += 2) {
        std::string byte_string = encrypted_hex.substr(i, 2);
        char byte = (char)std::strtol(byte_string.c_str(), nullptr, 16);
        encrypted.push_back(byte);
    }

    // XOR decrypt (same as encrypt)
    std::string key = getEncryptionKey();
    for (size_t i = 0; i < encrypted.length(); ++i) {
        encrypted[i] ^= key[i % key.length()];
    }

    return encrypted;
}

std::string UserManager::getEncryptionKey() {
    // Simple static key for learning purposes
    // In production, this should be more secure
    return "SecureKey2024!";
}


