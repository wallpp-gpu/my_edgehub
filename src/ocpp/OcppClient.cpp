//建立一个请求管理模块

#include "ocpp/OcppClient.h"

#include <iostream>
#include <utility>
#include <vector>

namespace ocpp {

// 避免业务回调的异常导致后台线程退出
static void invokeHandler(const OcppClient::ResponseHandler& handler, CallStatus status, const Json& payload){
    if(!handler){
        return;
    }

    try{
        handler(status, payload);
    }catch (const std::exception& e){
        std::cerr << "[OCPP] Callback error: " << e.what() << std::endl;
    }catch (...){
        std::cerr << "[OCPP] Unknown callback error" << std::endl;
    }
}

//当WebSocket收到消息时，会执行onMessagae(message)
OcppClient::OcppClient(){
    transport_.setMessageHandler([this](const std::string& text){
        onMessage(text);
    });
}

OcppClient::~OcppClient(){
    stop();
}

void OcppClient::start(const std::string& host, const std::string& port, const std::string& target){
    if(running_.exchange(true)){
        return;
    }

    try {
        transport_.start(host, port, target);

        timeoutThread_ = std::thread(&OcppClient::timeoutLoop, this);


    }catch(...){
        stop();
        throw;
    }
}

bool OcppClient::isConnected() const noexcept{
    return transport_.isConnected();
}

//消息id生成
std::string OcppClient::generateMessageId(){
    auto id = nextId_.fetch_add(1, std::memory_order_relaxed);

    return "msg-" + std::to_string(id);
}

//发送Call,保存pending等待处理，当服务器发送处理结果时，处理pendings
bool OcppClient::sendCall(const std::string& action, const Json& payload, ResponseHandler handler){
    if(action.empty() || !payload.is_object()){
        return false;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    if(!running_.load() || !transport_.isConnected()){
        return false;
    }

    // 上一条 CALL 尚未完成
    if(!pendingCalls_.empty()){
        return false;
    }

    std::string uniqueId = generateMessageId();

    std::string text = encodeCall(uniqueId, action, payload);

    PendingCall pending;

    pending.action = action;

    pending.deadline = Clock::now() + std::chrono::seconds(10);

    pending.handler = std::move(handler);

    pendingCalls_.emplace(uniqueId, std::move(pending));


    try{
        transport_.send(std::move(text));
    }catch(...){
        pendingCalls_.erase(uniqueId);

        throw;
    }

    return true;

}

//消息接收与分发
void OcppClient::onMessage(const std::string& text){
    if(!running_.load()){
        return;
    }

    auto message = decodeMessage(text);

    if(!message){
        std::cerr << "[OCPP] Invalid message: " << text << std::endl;
        return;
    }

    switch (message->type){
        case MessageType::Call:
            handleCall(*message);
            break;

        case MessageType::CallResult:
        case MessageType::CallError:
            handleResponse(*message);

            break;
    }
}

void OcppClient::handleResponse(const OcppMessage& message){
    ResponseHandler handler;

    {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = pendingCalls_.find(message.uniqueId);

        if(it == pendingCalls_.end()){
            std::cerr << "[OCPP] Unknown response ID: " << message.uniqueId << std::endl;

            return;
        }

        handler = std::move(it->second.handler);

        pendingCalls_.erase(it);

        if(message.type == MessageType::CallResult){
            invokeHandler(handler, CallStatus::Success, message.payload);
        }else{
            Json error = {
                {"code", message.errorCode},
                {"description", message.errorDescription},
                {"details", message.errorCode}
            };

            invokeHandler(handler, CallStatus::RemoteError, error);
        }
    }
}

//服务器主动发送请求给radxa
void OcppClient::handleCall(const OcppMessage& message){
    std::cout << "[OCPP] Incoming CALL: " << message.action << std::endl;

    transport_.send(
        encodeCallError(
            message.uniqueId,
            "NotImplemented",
            "Action is not implemented",
            Json::object()
        )
    );
}

//超时处理
void OcppClient::checkTimeouts(){
    std::vector<ResponseHandler> expired;

    bool connected = transport_.isConnected();

    auto now = Clock::now();

    {
        std::lock_guard<std::mutex> lock(mutex_);

        for(auto it = pendingCalls_.begin(); it != pendingCalls_.end();){
            if(!connected || now >= it->second.deadline){
                expired.push_back(std::move(it->second.handler));

                it = pendingCalls_.erase(it);
            }else{
                ++it;
            }
        }
    }

    for(auto& handler : expired){
        invokeHandler(handler, connected ? CallStatus::Timeout : CallStatus::Disconnected, Json::object());

    }
}

void OcppClient::timeoutLoop(){
    std::unique_lock<std::mutex> lock(mutex_);

    while(running_.load()){
        //超时线程每200ms检查一次请求状态
        cv_.wait_for(lock, std::chrono::milliseconds(200), [this](){
            return !running_.load();
        });

        if(!running_.load()){
            break;
        }

        lock.unlock();

        checkTimeouts();

        lock.lock();
    }
}

void OcppClient::stop()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);

        running_.store(false);
    }

    cv_.notify_all();

    if (timeoutThread_.joinable()) {
        timeoutThread_.join();
    }

    transport_.stop();

    std::vector<ResponseHandler> handlers;

    {
        std::lock_guard<std::mutex> lock(mutex_);

        for (auto& [id, pending] : pendingCalls_) {

            handlers.push_back(
                std::move(pending.handler)
            );
        }

        pendingCalls_.clear();
    }

    for (auto& handler : handlers) {

        invokeHandler(
            handler,
            CallStatus::Disconnected,
            Json::object()
        );
    }
}

} // namespace ocpp