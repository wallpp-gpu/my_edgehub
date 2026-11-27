#ifndef EDGEHUB_COMPLETION_QUEUE_H
#define EDGEHUB_COMPLETION_QUEUE_H

#include "Completion.h"

#include <mutex>
#include <queue>

class CompletionQueue{
public:
    void push(Completion completion);
    bool tryPop(Completion& completion);

private:
    std::queue<Completion> queue_;
    std::mutex mutex_;
};

#endif