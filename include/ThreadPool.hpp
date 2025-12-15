#pragma once

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

// A simple fixed-size thread pool.
//
// - Starts N worker threads in the constructor.
// - You can submit tasks: void() callables.
// - Destructor waits for tasks to finish and joins threads.
class ThreadPool {
public:
    explicit ThreadPool(std::size_t num_threads);
    ~ThreadPool();

    // Submit a task to be executed by the pool.
    // This function is thread-safe.
    void submit(std::function<void()> task);
    void shutdown();
    void join();
    // Non-copyable, non-movable for now (keep it simple).
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

private:
    void worker_loop();  // main function of each worker thread

    std::vector<std::thread> workers_;           // worker threads
    std::queue<std::function<void()>> tasks_;    // task queue

    std::mutex mtx_;                  // protects tasks_ and stopping_
    std::condition_variable cv_;      // signals when new tasks arrive or shutdown

    bool stopping_ = false;           // signals workers to exit
};
