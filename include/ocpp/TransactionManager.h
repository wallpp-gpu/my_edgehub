#pragma once

#include <string>
#include <cstdint>

namespace ocpp {

enum class TransactionState {
    Idle,
    Authorizing,
    Starting,
    Active,
    Stopping,
    Completed,
    Failed
};

const char* transactionStateName(TransactionState state) noexcept;

std::string utcNow();

struct Transaction{
    int transactionId{-1};

    std::string idTag;

    std::string startTime;
    std::string stopTime;

    std::int64_t meterStart{0};

    std::int64_t meterStop{0};

    TransactionState state{TransactionState::Idle};

    std::string error;
};

class TransactionManager {
public:
    bool begin(const std::string& idTag);

    void setStarted(std::int64_t meter);

    void activate(int transactionId);

    void prepareStop(std::int64_t meter);

    void complete();

    void fail(const std::string& reason);

    const Transaction& current() const noexcept;

private:
    Transaction transaction_;
};

}