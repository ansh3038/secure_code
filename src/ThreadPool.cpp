#include "ThreadPool.hpp"

#include <cstdio>

// Constructor: spawn worker threads.
ThreadPool::ThreadPool(std::size_t num_threads) {
    if (num_threads == 0) {
        num_threads = 1;  // avoid being dumb
    }

    workers_.reserve(num_threads);
    for (std::size_t i = 0; i < num_threads; ++i) {
        workers_.emplace_back(&ThreadPool::worker_loop, this);
    }
}

// Destructor: signal shutdown, wake workers, join threads.
ThreadPool::~ThreadPool() {
    {
        std::lock_guard<std::mutex> lock(mtx_);
        stopping_ = true;
    }
    cv_.notify_all();

    for (std::thread& t : workers_) {
        if (t.joinable()) {
            t.join();
        }
    }
}

void ThreadPool::shutdown(){
    {
        std::unique_lock<std::mutex> l(mtx_);
        stopping_ = true;
    }
    cv_.notify_all();
}

void ThreadPool::join(){
    for (auto &t : workers_) if (t.joinable()) t.join();
}


// Add a new task to the queue.
void ThreadPool::submit(std::function<void()> task) {
    {
        std::lock_guard<std::mutex> lock(mtx_);
        tasks_.push(std::move(task));
    }
    cv_.notify_one();
}

// Main routine for each worker thread.
void ThreadPool::worker_loop() {
    for (;;) {
        std::function<void()> task;

        {
            std::unique_lock<std::mutex> lock(mtx_);

            // Wait until there's a task OR we're stopping.
            cv_.wait(lock, [this]() {
                return stopping_ || !tasks_.empty();
            });

            // If stopping_ and no tasks left, exit the worker.
            if (stopping_ && tasks_.empty()) {
                return;
            }

            // Pop one task from the queue.
            task = std::move(tasks_.front());
            tasks_.pop();
        }

        // Execute task outside the lock so other workers can grab tasks.
        try {
            task();
        } catch (...) {
            std::fprintf(stderr, "ThreadPool: task threw an exception, ignoring\n");
        }
    }
}
