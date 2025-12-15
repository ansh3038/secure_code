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

ClientHandler::ClientHandler(int client_fd, std::shared_ptr<KVStore> store, std::shared_ptr<UserManager> user_manager)
    : client_fd_(client_fd), store_(store), user_manager_(user_manager), authenticated_(false), is_admin_(false) {
}

ClientHandler::~ClientHandler() {
    if (client_fd_ >= 0) {
        ::close(client_fd_);
    }
}

// Helper: send all bytes in 'data'. Returns true on success, false on fatal send error.
bool ClientHandler::send_all(const char* data, std::size_t len) {
    std::size_t total = 0;
    while (total < len) {
        ssize_t n = ::send(client_fd_, data + total, len - total, 0);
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

bool ClientHandler::send_string(const std::string& s) {
    return send_all(s.data(), s.size());
}

// Trim trailing '\r' and '\n' from a line (in place).
void ClientHandler::trim_crlf(std::string& s) {
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) {
        s.pop_back();
    }
}

// Very small helper to split the first token and the rest.
// If no separator found, token == whole string, rest == empty.
void ClientHandler::split_once(const std::string& s, char sep,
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
bool ClientHandler::valid_key(const std::string& key) {
    if (key.empty() || key.size() > MAX_KEY_LEN) return false;
    for (char c : key) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') return false;
    }
    return true;
}

void ClientHandler::handle() {

    // Read buffer holds bytes received but not yet processed into lines.
    std::string read_buf;
    read_buf.reserve(1024);

    char tmp[4096];

    for (;;) {
        ssize_t n = ::recv(client_fd_, tmp, sizeof(tmp), 0);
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
            send_string("ERR line too long\n");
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
            
            if (cmd != "AUTH" && cmd != "QUIT" && !authenticated_){
                send_string("Not Authenticated. \n");
                continue;
            }
            else if (cmd == "QUIT") {
                // polite goodbye
                send_string("BYE\n");
                return;
            }
            else if (cmd == "GET") {
                // args should be the key (no additional tokens)
                std::string key = args;
                // strip leading spaces
                while (!key.empty() && key.front() == ' ') key.erase(0,1);
                if (!valid_key(key)) {
                    send_string("ERR invalid key\n");
                    continue;
                }

                std::string value;
                if (store_->get(key, value)) {
                    if (value.size() > MAX_VALUE_LEN) {
                        send_string("ERR value too large\n");
                        continue;
                    }
                    if (!send_all("VALUE ", 6)) return;
                    if (!send_all(value.data(), value.size())) return;
                    if (!send_all("\n", 1)) return;
                } else {
                    send_string("NOT_FOUND\n");
                }
            }
            else if (cmd == "SET") {
                // args: "<key> <value...>"
                std::string key;
                std::string value_part;
                split_once(args, ' ', key, value_part);
                // trim leading space of key if any
                while (!key.empty() && key.front() == ' ') key.erase(0,1);
                // trim leading space of value_part
                while (!value_part.empty() && value_part.front() == ' ') value_part.erase(0,1);

                if (!valid_key(key)) {
                    send_string("ERR invalid key\n");
                    continue;
                }
                if (value_part.size() > MAX_VALUE_LEN) {
                    send_string("ERR value too large\n");
                    continue;
                }

                store_->set(key, value_part);
                send_string("OK\n");
            }
            else if (cmd == "DEL"){
                std::string key = args;
                // strip leading spaces
                while (!key.empty() && key.front() == ' ') key.erase(0,1);
                if (!valid_key(key)) {
                    send_string("ERR invalid key\n");
                    continue;
                }
                if(store_->del(key)){
                    send_string("OK\n");

                }
                else{
                    send_string("NOT_FOUND\n");
                }
            }
            else if (cmd == "AUTH"){
                handle_auth_command(args);
            }
            else if (cmd == "USERADD"){
                handle_useradd_command(args);
            }
            else if (cmd == "USERDEL"){
                handle_userdel_command(args);
            }
            else if (cmd == "USERPASSWD"){
                handle_userpasswd_command(args);
            }
            else if (cmd == "USERLIST"){
                handle_userlist_command(args);
            }
            else {
                send_string("ERR unknown command\n");
            }
        } // end processing lines within read_buf
    } // end recv loop
}

void ClientHandler::handle_auth_command(const std::string& args){
    std::string username;
    std::string password;
    split_once(args, ' ', username, password);

    while(!username.empty() && username.front() == ' ') username.erase(0, 1);
    while(!password.empty() && password.front() == ' ') password.erase(0, 1);

    if (username.empty() || password.empty()){
        send_string("ERR: Invalid format used. Use AUTH <username> <password>\n");
        return;
    }

    if (user_manager_->validateCredentials(username, password)) {
        authenticated_ = true;
        username_ = username;
        is_admin_ = (username == "admin");  // Only 'admin' user has admin privileges
        send_string("OK authenticated\n");
    } else {
        authenticated_ = false;
        username_.clear();
        is_admin_ = false;
        send_string("ERR invalid credentials\n");
    }
}

bool ClientHandler::require_admin_auth(const std::string& command_name) {
    if (!authenticated_) {
        send_string("ERR not authenticated\n");
        return false;
    }
    if (!is_admin_) {
        send_string("ERR admin privileges required for " + command_name + "\n");
        return false;
    }
    return true;
}

void ClientHandler::handle_useradd_command(const std::string& args) {
    if (!require_admin_auth("USERADD")) return;

    std::string username;
    std::string password;
    split_once(args, ' ', username, password);

    // Trim whitespace
    while (!username.empty() && username.front() == ' ') username.erase(0, 1);
    while (!password.empty() && password.front() == ' ') password.erase(0, 1);

    if (username.empty() || password.empty()) {
        send_string("ERR invalid format. Use: USERADD <username> <password>\n");
        return;
    }

    if (user_manager_->addUser(username, password)) {
        if (user_manager_->saveUsers()) {
            send_string("OK user '" + username + "' added successfully\n");
        } else {
            send_string("ERR failed to save user database\n");
        }
    } else {
        send_string("ERR failed to add user '" + username + "'\n");
    }
}

void ClientHandler::handle_userdel_command(const std::string& args) {
    if (!require_admin_auth("USERDEL")) return;

    std::string username = args;
    while (!username.empty() && username.front() == ' ') username.erase(0, 1);

    if (username.empty()) {
        send_string("ERR invalid format. Use: USERDEL <username>\n");
        return;
    }

    if (username == "admin") {
        send_string("ERR cannot delete admin user\n");
        return;
    }

    if (user_manager_->removeUser(username)) {
        if (user_manager_->saveUsers()) {
            send_string("OK user '" + username + "' removed successfully\n");
        } else {
            send_string("ERR failed to save user database\n");
        }
    } else {
        send_string("ERR user '" + username + "' not found\n");
    }
}

void ClientHandler::handle_userpasswd_command(const std::string& args) {
    if (!require_admin_auth("USERPASSWD")) return;

    std::string username;
    std::string new_password;
    split_once(args, ' ', username, new_password);

    // Trim whitespace
    while (!username.empty() && username.front() == ' ') username.erase(0, 1);
    while (!new_password.empty() && new_password.front() == ' ') new_password.erase(0, 1);

    if (username.empty() || new_password.empty()) {
        send_string("ERR invalid format. Use: USERPASSWD <username> <new_password>\n");
        return;
    }

    if (user_manager_->changePassword(username, new_password)) {
        if (user_manager_->saveUsers()) {
            send_string("OK password changed for user '" + username + "'\n");
        } else {
            send_string("ERR failed to save user database\n");
        }
    } else {
        send_string("ERR user '" + username + "' not found\n");
    }
}

void ClientHandler::handle_userlist_command(const std::string& args) {
    (void)args; // Unused parameter
    if (!require_admin_auth("USERLIST")) return;

    // For client response, we need to format the user list differently
    // than the console output from listUsers()
    auto users = user_manager_->getUserList();

    if (users.empty()) {
        send_string("OK no users found\n");
        return;
    }

    std::string response = "OK users:\n";
    for (const auto& username : users) {
        response += "  " + username + "\n";
    }
    response += "Total: " + std::to_string(users.size()) + " users\n";

    send_string(response);
}

