#include "ocpp/TransactionManager.h"

#include <ctime>
#include <chrono>

namespace ocpp {

const char* transactionStateName(TransactionState state) noexcept{
    switch(state){
        case TransactionState::Idle:
            return "Idle";
        case TransactionState::Authorizing:
            return "AUthorizing";
        case TransactionState::Starting:
            return "Starting";
        case TransactionState::Active:
            return "Active";
        case TransactionState::Stopping:
            return "Stopping";
        case TransactionState::Completed:
            return "Completed";
        case TransactionState::Failed:
            return "Failed";
    }

    return "Unknown";
}

std::string utcNow(){
    auto now = std::chrono::system_clock::now();

    std::time_t time = std::chrono::system_clock::to_time_t(now);

    std::tm tm{};

    gmtime_r(&time, &tm);  //线程安全 UTC 时间转换函数

    char buffer[32]{};
    std::strftime(buffer,sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &tm);

    return buffer;
}

bool TransactionManager::begin(const std::string& idTag){
    if(transaction_.state != TransactionState::Idle && transaction_.state != TransactionState::Completed && transaction_.state != TransactionState::Failed){
        return false;
    }

    transaction_ = Transaction{};

    transaction_.idTag = idTag;

    transaction_.state = TransactionState::Authorizing;

    return true;
}

void TransactionManager::setStarted(std::int64_t meter){
    transaction_.meterStart = meter;
    transaction_.startTime = utcNow();

    transaction_.state = TransactionState::Starting;
}

void TransactionManager::activate(int transactionId){
    transaction_.transactionId = transactionId;

    transaction_.state = TransactionState::Active;
}

void TransactionManager::prepareStop(std::int64_t meter){
    transaction_.meterStop = meter;

    transaction_.stopTime = utcNow();

    transaction_.state = TransactionState::Stopping;
}

void TransactionManager::complete(){
    transaction_.state = TransactionState::Completed;
}

void TransactionManager::fail(const std::string& reason){
    transaction_.error = reason;

    transaction_.state = TransactionState::Failed;
}

const Transaction& TransactionManager::current()const noexcept{
    return transaction_;
}

}