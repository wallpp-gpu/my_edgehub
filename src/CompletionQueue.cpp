#include "CompletionQueue.h"

void CompletionQueue::push(Completion completion){
    std::lock_guard<std::mutex> lock(mutex_);
    queue_.push(std::move(completion));
}

bool CompletionQueue::tryPop(Completion& completion){
    std::lock_guard<std::mutex> lock(mutex_);
    if(queue_.empty()){
        return false;
    }

    completion = std::move(queue_.front());

    queue_.pop();

    return true;
}