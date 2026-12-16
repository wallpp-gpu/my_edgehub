#pragma once

#include "ocpp/TransactionManager.h"
#include "ocpp/OcppMessage.h"
#include <sqlite3.h>
#include <mutex>

namespace ocpp{

class TransactionStore{
public:
    explicit TransactionStore(const std::string& path);

    ~TransactionStore();

    TransactionStore(const TransactionStore&) = delete;
    TransactionStore& operator=(const TransactionStore&) = delete;

    std::int64_t save(std::int64_t localId, const Transaction& tx, bool uncertain);

    void saveEnergy(double energy);
    double loadEnergy();

    bool hasUnresolved();

    Json history();

private:
    sqlite3* db_{nullptr};
    std::mutex mutex_;
};

}