# 🚀 Secure Server - Multi-threaded TCP Key-Value Store

A high-performance, multi-threaded TCP server implementation in C++20 featuring persistent key-value storage, session-based authentication, and runtime user management.

## 📋 Table of Contents
- [Features](#-features)
- [Architecture](#-architecture)
- [Quick Start](#-quick-start)
- [Protocol Reference](#-protocol-reference)
- [Configuration](#-configuration)
- [Security](#-security)
- [Building](#-building)
- [Usage Examples](#-usage-examples)
- [Contributing](#-contributing)

## ✨ Features

### Core Functionality
- **Multi-threaded TCP Server** - Concurrent client handling with thread pool
- **Persistent Key-Value Store** - In-memory storage with Write-Ahead Logging (WAL)
- **Session-based Authentication** - Per-connection user authentication
- **Runtime User Management** - Admin can manage users without server restart
- **Crash Recovery** - Automatic data restoration from WAL on startup
- **Flexible Configuration** - Custom file paths for data and user storage

### Technical Highlights
- **Modern C++20** - RAII, smart pointers, and STL containers
- **Thread Safety** - Proper synchronization for concurrent operations
- **Encrypted Storage** - User passwords stored with encryption
- **Resource Management** - Automatic cleanup and graceful shutdown
- **Production Ready** - Comprehensive error handling and logging

## 🏗️ Architecture

### System Overview
```
┌─────────────────────────────────────────────────────────────┐
│                    Secure Server                            │
├─────────────────────────────────────────────────────────────┤
│  ┌─────────────┐  ┌─────────────┐  ┌─────────────────────┐  │
│  │ TcpServer   │  │ ThreadPool  │  │ ClientHandler       │  │
│  │             │  │             │  │ - Command parsing   │  │
│  │ - Accept    │  │ - Worker    │  │ - Authentication    │  │
│  │ - Listen    │  │   threads   │  │ - Session mgmt      │  │
│  └─────────────┘  └─────────────┘  └─────────────────────┘  │
├─────────────────────────────────────────────────────────────┤
│  ┌─────────────┐  ┌─────────────┐  ┌─────────────────────┐  │
│  │ KVStore     │  │ UserManager │  │ Write-Ahead Log     │  │
│  │             │  │             │  │                     │  │
│  │ - GET/SET   │  │ - Auth      │  │ - Persistence       │  │
│  │ - DEL ops   │  │ - Users     │  │ - Recovery          │  │
│  └─────────────┘  └─────────────┘  └─────────────────────┘  │
└─────────────────────────────────────────────────────────────┘
```

### Data Flow
```
Client Request → TcpServer → ThreadPool → ClientHandler
                                              ↓
                                         Authentication
                                              ↓
                                         Command Processing
                                              ↓
                                    ┌─────────┴─────────┐
                                    ↓                   ↓
                               KVStore              UserManager
                                    ↓                   ↓
                               Write-Ahead Log    users.conf
```

## 🚀 Quick Start

### Prerequisites
- C++20 compatible compiler (GCC 10+, Clang 12+, MSVC 2019+)
- CMake 3.15+
- Unix-like system (Linux, macOS)

### Build and Run
```bash
# Clone and build
git clone <repository-url>
cd secure_server
mkdir build && cd build
cmake .. && make

# Start server (default: port 5000, 8 threads)
./secure_server

# Or with custom configuration
./secure_server 8080 4 /var/log/app.wal /etc/app/users.conf
```

### First Steps
```bash
# Connect to server
nc localhost 5000

# Authenticate as admin (default credentials)
AUTH admin secret123

# Basic operations
SET mykey myvalue
GET mykey
DEL mykey

# Admin operations
USERLIST
USERADD alice password123
USERPASSWD alice newpassword
USERDEL alice
```

## 📡 Protocol Reference

### Connection Flow
```
Client                          Server
  │                              │
  ├─── TCP Connection ──────────→│
  │                              │
  ├─── AUTH admin secret123 ────→│
  │                              │
  │←──── OK authenticated ───────┤
  │                              │
  ├─── SET mykey myvalue ───────→│
  │                              │
  │←──── OK ─────────────────────┤
  │                              │
  ├─── GET mykey ───────────────→│
  │                              │
  │←──── VALUE myvalue ──────────┤
  │                              │
  ├─── QUIT ────────────────────→│
  │                              │
  │←──── Connection Closed ──────┤
```

### Command Reference

#### Basic Commands (All Users)
| Command | Syntax | Description | Response |
|---------|--------|-------------|----------|
| `AUTH` | `AUTH <username> <password>` | Authenticate user | `OK authenticated` / `ERR invalid credentials` |
| `GET` | `GET <key>` | Retrieve value | `VALUE <value>` / `NOT_FOUND` |
| `SET` | `SET <key> <value>` | Store key-value pair | `OK` / `ERR <reason>` |
| `DEL` | `DEL <key>` | Delete key | `OK` / `NOT_FOUND` |
| `QUIT` | `QUIT` | Close connection | Connection closed |

#### Admin Commands (Admin Only)
| Command | Syntax | Description | Response |
|---------|--------|-------------|----------|
| `USERADD` | `USERADD <username> <password>` | Add new user | `OK user '<username>' added successfully` |
| `USERDEL` | `USERDEL <username>` | Remove user | `OK user '<username>' removed successfully` |
| `USERPASSWD` | `USERPASSWD <username> <password>` | Change password | `OK password changed for user '<username>'` |
| `USERLIST` | `USERLIST` | List all users | `OK users:\n  <username1>\n  <username2>\n...` |

### Authentication Flow
```
┌─────────────────────────────────────────────────────────────┐
│                Authentication Workflow                      │
├─────────────────────────────────────────────────────────────┤
│                                                             │
│  Client Connects                                            │
│       ↓                                                     │
│  ┌─────────────────┐                                        │
│  │ Unauthenticated │ ──── Only AUTH/QUIT allowed            │
│  │     State       │                                        │
│  └─────────────────┘                                        │
│       ↓ AUTH command                                        │
│  ┌─────────────────┐                                        │
│  │ Credential      │ ──── UserManager validates             │
│  │ Validation      │                                        │
│  └─────────────────┘                                        │
│       ↓ Success                                             │
│  ┌─────────────────┐                                        │
│  │ Authenticated   │ ──── All commands available            │
│  │ State           │ ──── Admin role if username="admin"    │
│  └─────────────────┘                                        │
│                                                             │
└─────────────────────────────────────────────────────────────┘
```

## ⚙️ Configuration

### Command Line Arguments
```bash
./secure_server [port] [num_threads] [wal_file] [users_file]
```

| Parameter | Default | Description |
|-----------|---------|-------------|
| `port` | `5000` | TCP port to listen on |
| `num_threads` | `hardware_concurrency` | Worker thread count |
| `wal_file` | `data.wal` | Write-Ahead Log file path |
| `users_file` | `users.conf` | User database file path |

### Configuration Examples
```bash
# Development setup
./secure_server 8080 2 dev_data.wal dev_users.conf

# Production setup
./secure_server 8080 16 /var/log/myapp.wal /etc/myapp/users.conf

# Testing with temporary files
./secure_server 9000 1 /tmp/test.wal /tmp/test_users.conf
```

## 🔒 Security

### Authentication System
```
┌─────────────────────────────────────────────────────────────┐
│                    Security Architecture                    │
├─────────────────────────────────────────────────────────────┤
│                                                             │
│  ┌─────────────────┐    ┌─────────────────┐                │
│  │   users.conf    │    │  Session State  │                │
│  │                 │    │                 │                │
│  │ admin: 2000...  │    │ authenticated_  │                │
│  │ alice: 240a... │────→│ is_admin_      │                │
│  │ bob:   2000...  │    │ username_      │                │
│  └─────────────────┘    └─────────────────┘                │
│         ↑                        ↓                         │
│  ┌─────────────────┐    ┌─────────────────┐                │
│  │ XOR Encryption  │    │ Command Auth    │                │
│  │ + Hex Encoding  │    │ Validation      │                │
│  └─────────────────┘    └─────────────────┘                │
│                                                             │
└─────────────────────────────────────────────────────────────┘
```

### Security Features
- **Encrypted Password Storage** - XOR encryption with hex encoding
- **Session-based Authentication** - Per-connection authentication state
- **Role-based Access Control** - Admin privileges for user management
- **Input Validation** - Key/value length limits and sanitization
- **Admin Protection** - Cannot delete the admin user
- **Secure Defaults** - Default admin credentials (change immediately!)

### Default Credentials
```
Username: admin
Password: secret123
```
**⚠️ IMPORTANT: Change default credentials immediately in production!**

## 🛠️ Building

### Build Requirements
- **C++20 Compiler**: GCC 10+, Clang 12+, or MSVC 2019+
- **CMake**: Version 3.15 or higher
- **Threading Library**: POSIX threads (usually included)

### Build Process
```bash
# Create build directory
mkdir build && cd build

# Configure with CMake
cmake ..

# Build the project
make

# Optional: Build with specific compiler
CXX=clang++ cmake ..
make
```

### Build Options
```bash
# Debug build
cmake -DCMAKE_BUILD_TYPE=Debug ..

# Release build (default)
cmake -DCMAKE_BUILD_TYPE=Release ..

# With specific C++ standard
cmake -DCMAKE_CXX_STANDARD=20 ..
```

## 📚 Usage Examples

### Basic Client Session
```bash
# Connect and perform basic operations
echo -e "AUTH admin secret123
SET user:1:name Alice
SET user:1:email alice@example.com
GET user:1:name
GET user:1:email
DEL user:1:email
GET user:1:email
QUIT" | nc localhost 5000
```

**Output:**
```
OK authenticated
OK
OK
VALUE Alice
VALUE alice@example.com
OK
NOT_FOUND
```

### Admin User Management
```bash
# Complete user management workflow
echo -e "AUTH admin secret123
USERLIST
USERADD alice alice123
USERADD bob bob456
USERLIST
USERPASSWD alice newalice999
USERDEL bob
USERLIST
QUIT" | nc localhost 5000
```

**Output:**
```
OK authenticated
OK users:
  admin
  user
Total: 2 users
OK user 'alice' added successfully
OK user 'bob' added successfully
OK users:
  admin
  user
  alice
  bob
Total: 4 users
OK password changed for user 'alice'
OK user 'bob' removed successfully
OK users:
  admin
  user
  alice
Total: 3 users
```

### Multi-client Testing
```bash
# Terminal 1: Start server
./secure_server 8080 4

# Terminal 2: Client 1
echo -e "AUTH alice password123
SET shared_counter 1
GET shared_counter" | nc localhost 8080

# Terminal 3: Client 2
echo -e "AUTH bob password456
GET shared_counter
SET shared_counter 2" | nc localhost 8080

# Terminal 4: Client 3
echo -e "AUTH alice password123
GET shared_counter" | nc localhost 8080
```

### Persistence Testing
```bash
# Add data
echo -e "AUTH admin secret123
SET persistent_key persistent_value
SET another_key another_value" | nc localhost 5000

# Stop server (Ctrl+C)
# Restart server
./secure_server

# Verify data persisted
echo -e "AUTH admin secret123
GET persistent_key
GET another_key" | nc localhost 5000
```

## 📁 Project Structure

```
secure_server/
├── README.md                 # This file
├── CMakeLists.txt           # Build configuration
├── include/                 # Header files
│   ├── TcpServer.hpp       # TCP server implementation
│   ├── ThreadPool.hpp      # Thread pool management
│   ├── KVStore.hpp         # Key-value store
│   ├── ClientHandler.hpp   # Client connection handling
│   └── UserManager.hpp     # User authentication
├── src/                    # Source files
│   ├── main.cpp           # Application entry point
│   ├── TcpServer.cpp      # TCP server implementation
│   ├── ThreadPool.cpp     # Thread pool implementation
│   ├── KVStore.cpp        # Key-value store implementation
│   ├── ClientHandler.cpp  # Client handling logic
│   └── UserManager.cpp    # User management implementation
├── build/                 # Build directory (created by cmake)
│   └── secure_server      # Compiled executable
├── data.wal              # Write-Ahead Log (created at runtime)
└── users.conf            # User database (created at runtime)
```

## 🔧 Troubleshooting

### Common Issues

#### Port Already in Use
```bash
# Error: bind() failed: Address already in use
# Solution: Use different port or kill existing process
./secure_server 8080 4

# Or find and kill existing process
lsof -ti:5000 | xargs kill -9
```

#### Permission Denied
```bash
# Error: Permission denied when binding to port < 1024
# Solution: Use port > 1024 or run with sudo (not recommended)
./secure_server 8080 4
```

#### File Permission Issues
```bash
# Error: Cannot write to WAL or users file
# Solution: Check file permissions
chmod 644 data.wal users.conf
```

### Debug Mode
```bash
# Build in debug mode for detailed logging
cd build
cmake -DCMAKE_BUILD_TYPE=Debug ..
make
./secure_server
```

## 🚀 Performance

### Benchmarking
```bash
# Simple performance test
time echo -e "AUTH admin secret123
$(for i in {1..1000}; do echo "SET key$i value$i"; done)
$(for i in {1..1000}; do echo "GET key$i"; done)" | nc localhost 5000
```

### Tuning Parameters
- **Thread Count**: Match to CPU cores for CPU-bound workloads
- **Key/Value Limits**: Adjust `MAX_KEY_LEN` and `MAX_VALUE_LEN` in source
- **WAL Frequency**: Currently synchronous (every operation)

## 🤝 Contributing

### Development Setup
```bash
# Clone repository
git clone <repository-url>
cd secure_server

# Create development build
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Debug ..
make

# Run tests
./secure_server 9999 2 test.wal test_users.conf
```

### Code Style
- **C++20 Standard**: Modern C++ features preferred
- **RAII**: Resource management through constructors/destructors
- **const-correctness**: Use const wherever possible
- **Error Handling**: Comprehensive error checking and reporting

### Adding Features
1. **New Commands**: Add to `ClientHandler::handle()` and implement handler
2. **Storage Backends**: Extend `KVStore` interface
3. **Authentication**: Extend `UserManager` for new auth methods
4. **Protocols**: Add new protocol parsers to `ClientHandler`

## 📄 License

This project is created for educational purposes. Feel free to use, modify, and distribute.

## 🙏 Acknowledgments

- Built with modern C++20 features
- Inspired by Redis and other key-value stores
- Educational project for learning system programming

---

**⭐ Star this repository if you found it helpful!**
