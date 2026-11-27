#include "ThreadPool.h"

ThreadPool::ThreadPool(std::size_t threadCount)
    : threadCount_(threadCount)
{
}

void ThreadPool::start(){
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if(running_){
            return;
        }
        running_ = true;

        workers_.reserve(threadCount_);
        for(std::size_t i = 0; i < threadCount_; ++i){
            workers_.emplace_back(&ThreadPool::workerLoop, this);
        }
    }
}

bool ThreadPool::submit(Task task){
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if(!running_){
            return false;
        }
        tasks_.push(std::move(task));
    }
    cv_.notify_one();
    return true;
}

void ThreadPool::workerLoop(){
    while(true){
        Task task;
        {
            std::unique_lock<std::mutex> lock(mutex_);

            cv_.wait(lock, [this](){
                return !running_ || !tasks_.empty();
            });

            if(!running_ && tasks_.empty()){
                return;
            }
            task = std::move(tasks_.front());
            tasks_.pop();
        }
        try{
            task();
        }catch(const std::exception& e){
            //日志系统
        }catch(...){

        }
    }
}

void ThreadPool::stop(){
    {
        std::lock_guard<std::mutex> lock(mutex_);

        if(!running_){
            return;
        }
        running_ = false;
    }
    cv_.notify_all();

    for(auto& it : workers_){
        if(it.joinable()){
            it.join();
        }
    }
    workers_.clear();
}

ThreadPool::~ThreadPool(){
    stop();
}