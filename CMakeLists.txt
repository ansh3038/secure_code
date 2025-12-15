cmake_minimum_required(VERSION 3.15)
project(secure_server LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Wpedantic -Werror)

include_directories(${CMAKE_SOURCE_DIR}/include)

# Source files for the server
set(SRC_FILES
    src/KVStore.cpp
    src/TcpServer.cpp
    src/ThreadPool.cpp
    src/ClientHandler.cpp
    src/UserManager.cpp
    src/main.cpp
)

# Main server executable
add_executable(secure_server ${SRC_FILES})

find_package(Threads REQUIRED)
target_link_libraries(secure_server PRIVATE Threads::Threads)



