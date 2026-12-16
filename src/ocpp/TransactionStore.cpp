#include "ocpp/TransactionStore.h"

#include <memory>
#include <stdexcept>

namespace ocpp{

namespace {

auto prepare(sqlite3* db, const char* sql){
    sqlite3_stmt* stmt = nullptr;

    int ret = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);

    //表示智能指针销毁时调用 sqlite3_finalize()
    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> ptr(stmt, sqlite3_finalize);

    if(ret != SQLITE_OK){
        throw std::runtime_error(sqlite3_errmsg(db));
    }

    return ptr;
}

void check(sqlite3* db, int ret, int expected = SQLITE_OK){
    if(ret != expected){
        throw std::runtime_error(sqlite3_errmsg(db));
    }
}

}

TransactionStore::TransactionStore(const std::string& path){
    if(sqlite3_open(path.c_str(), &db_) != SQLITE_OK){
        sqlite3_close(db_);
        throw std::runtime_error("open database failed");
    }

    //保存充电订单和累计电量
    const char* sql = R"(
        CREATE TABLE IF NOT EXISTS transactions (
            local_id INTEGER PRIMARY KEY,
            transaction_id INTEGER,
            id_tag TEXT,
            start_time TEXT,
            stop_time TEXT,
            meter_start INTEGER,
            meter_stop INTEGER,
            state TEXT,
            error TEXT,
            uncertain INTEGER
        );

        
        CREATE TABLE IF NOT EXISTS meter_state (
            id INTEGER PRIMARY KEY,
            energy REAL
        );

        INSERT OR IGNORE INTO meter_state VALUES(1, 0);
    )";

    if(sqlite3_exec(db_, sql, nullptr, nullptr, nullptr) != SQLITE_OK){
        sqlite3_close(db_);
        throw std::runtime_error("Create tables failed");
    }
}

TransactionStore::~TransactionStore(){
    sqlite3_close(db_);
}

//保存交易
std::int64_t TransactionStore::save(
    std::int64_t localId,
    const Transaction& tx,
    bool uncertain)
{
    std::lock_guard<std::mutex> lock(mutex_);

    auto stmt = prepare(db_, R"(
        INSERT OR REPLACE INTO transactions
        VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?);
    )");

    auto* s = stmt.get();

    check(db_, localId == 0
        ? sqlite3_bind_null(s, 1)
        : sqlite3_bind_int64(s, 1, localId));

    check(db_, sqlite3_bind_int(s, 2, tx.transactionId));

    check(db_, sqlite3_bind_text(s, 3,
        tx.idTag.c_str(), -1, SQLITE_TRANSIENT));

    check(db_, sqlite3_bind_text(s, 4,
        tx.startTime.c_str(), -1, SQLITE_TRANSIENT));

    check(db_, sqlite3_bind_text(s, 5,
        tx.stopTime.c_str(), -1, SQLITE_TRANSIENT));

    check(db_, sqlite3_bind_int64(s, 6, tx.meterStart));
    check(db_, sqlite3_bind_int64(s, 7, tx.meterStop));

    check(db_, sqlite3_bind_text(s, 8,
        transactionStateName(tx.state), -1, SQLITE_TRANSIENT));

    check(db_, sqlite3_bind_text(s, 9,
        tx.error.c_str(), -1, SQLITE_TRANSIENT));

    check(db_, sqlite3_bind_int(s, 10, uncertain));

    check(db_, sqlite3_step(s), SQLITE_DONE);

    return localId == 0
        ? sqlite3_last_insert_rowid(db_)
        : localId;
}

//保存累计电量
void TransactionStore::saveEnergy(double energy)
{
    std::lock_guard<std::mutex> lock(mutex_);

    auto stmt = prepare(db_,
        "UPDATE meter_state "
        "SET energy = MAX(energy, ?) WHERE id = 1;");

    check(db_, sqlite3_bind_double(stmt.get(), 1, energy));
    check(db_, sqlite3_step(stmt.get()), SQLITE_DONE);
}

//读取累计电量
double TransactionStore::loadEnergy()
{
    std::lock_guard<std::mutex> lock(mutex_);

    auto stmt = prepare(db_,
        "SELECT energy FROM meter_state WHERE id = 1;");

    check(db_, sqlite3_step(stmt.get()), SQLITE_ROW);

    return sqlite3_column_double(stmt.get(), 0);
}

//检测未完成交易
bool TransactionStore::hasUnresolved()
{
    std::lock_guard<std::mutex> lock(mutex_);

    auto stmt = prepare(db_, R"(
        SELECT 1 FROM transactions
        WHERE uncertain = 1
        OR state IN (
            'Authorizing', 'Starting', 'Active', 'Stopping'
        )
        LIMIT 1;
    )");

    int ret = sqlite3_step(stmt.get());

    if (ret == SQLITE_ROW)
        return true;

    check(db_, ret, SQLITE_DONE);

    return false;
}

//查询历史记录
Json TransactionStore::history()
{
    std::lock_guard<std::mutex> lock(mutex_);

    auto stmt = prepare(db_,
        "SELECT * FROM transactions "
        "ORDER BY local_id DESC LIMIT 100;");

    Json result = Json::array();

    int ret;

    while ((ret = sqlite3_step(stmt.get())) == SQLITE_ROW)
    {
        auto* s = stmt.get();

        auto text = [s](int col) -> std::string {
            auto* p = sqlite3_column_text(s, col);
            return p ? reinterpret_cast<const char*>(p) : "";
        };

        auto start = sqlite3_column_int64(s, 5);
        auto stop = sqlite3_column_int64(s, 6);

        result.push_back({
            {"local_id", sqlite3_column_int64(s, 0)},
            {"transaction_id", sqlite3_column_int(s, 1)},
            {"id_tag", text(2)},
            {"start_time", text(3)},
            {"stop_time", text(4)},
            {"meter_start", start},
            {"meter_stop", stop},
            {"state", text(7)},
            {"error", text(8)},
            {"uncertain", sqlite3_column_int(s, 9) != 0}
        });
    }

    check(db_, ret, SQLITE_DONE);

    return result;
}

}