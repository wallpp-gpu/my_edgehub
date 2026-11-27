#ifndef EDGEHUB_THREAD_POOL_H
#define EDGEHUB_THREAD_POOL_H

#include <condition_variable>
#include <mutex>
#include <cstddef>
#include <functional>
#include <queue>
#include <thread>
#include <vector>

class ThreadPool{
public:
    using Task = std::function<void()>;
    explicit ThreadPool(std::size_t threadCount);

    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;
    
    void start();
    void stop();
    bool submit(Task task);

private:
    void workerLoop();

private:
    std::size_t threadCount_;
    std::vector<std::thread> workers_;
    std::queue<Task> tasks_;
    std::mutex mutex_;
    std::condition_variable cv_;
    bool running_{false};
};

#endif