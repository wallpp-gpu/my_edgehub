#pragma once

#include "ocpp/WebSocketClient.h"
#include "ocpp/OcppMessage.h"

#include <unordered_map>
#include <functional>
#include <mutex>
#include <atomic>
#include <thread>
#include <chrono>
#include <condition_variable>
#include <cstdint>

namespace ocpp {

enum class CallStatus {
    Success, 
    RemoteError,
    Timeout,
    Disconnected
};

class OcppClient final {
public:
    using Clock = std::chrono::steady_clock;

    using ResponseHandler = std::function<void(CallStatus, const Json&)>;

    OcppClient();

    ~OcppClient();

    void start(const std::string& host, const std::string& port, const std::string& target);

    void stop();

    bool isConnected() const noexcept;

    bool sendCall(const std::string& action, const Json& payload, ResponseHandler handler);


private:
    //待处理
    struct PendingCall {
        std::string action;

        Clock::time_point deadline;

        ResponseHandler handler;
    };

    std::string generateMessageId();

    void onMessage(const std::string&  text);

    void handleResponse(const OcppMessage& message);

    void handleCall(const OcppMessage& message);

    void timeoutLoop();

    void checkTimeouts();

private:
    WebSocketClient transport_;

    std::mutex mutex_;

    std::condition_variable cv_;

    std::unordered_map<std::string, PendingCall> pendingCalls_;

    std::atomic<std::uint64_t> nextId_{1};

    std::atomic<bool> running_{false};

    std::thread timeoutThread_;

};

}