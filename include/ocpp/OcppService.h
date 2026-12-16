#pragma once

#include "ocpp/OcppClient.h"
#include "charger/ChargeController.h"
#include "ocpp/TransactionManager.h"
#include "ocpp/TransactionStore.h"

#include <mutex>

#include <boost/asio.hpp>

#include <atomic>
#include <chrono>
#include <thread>
#include <string>
#include <optional>

namespace ocpp {

enum class RegistrationState {
    Unregistered,
    Registering,
    Accepted,
    Pending,
    Rejected
};

const char* registrationStateName(RegistrationState state) noexcept;

class OcppService final{
public:
    explicit OcppService(charger::ChargeController& controller, TransactionStore& store);

    ~OcppService();

    void start(const std::string& host, const std::string& port, const std::string& target);

    void stop();

    bool isConnected() const noexcept;

    RegistrationState registrationState() const noexcept;

    int heartbeatInterval() const noexcept;

    //用户验证
    bool requestStart(std::string idTag);

    bool requestStop();

    Json transactionStatus() const;

private:
    using Clock = std::chrono::steady_clock;

    //周期任务
    void scheduleTick();

    void tick();

    //OCPP业务消息
    void sendBootNotification();

    void sendHeartbeat();

    void sendStatusNotification(int connectorId, charger::ChargeState state);

    //用户验证
    void sendAuthorize();

    void sendStartTransaction();

    void sendStopTransaction();

    void publishTransaction();

    bool stopLocalDevice();

    //metervalue
    void sendMeterValues();

private:
    //引用已有的充电业务控制器
    charger::ChargeController& controller_;

    OcppClient client_;

    boost::asio::io_context ioc_;

    boost::asio::steady_timer timer_;              //回调时间

    std::atomic<RegistrationState> registration_{  //注册状态
        RegistrationState::Unregistered
    };

    std::atomic<int> heartbeatInterval_{60};        //心跳间隔

    Clock::time_point nextBoot_{};                  //下一次注册时间

    Clock::time_point nextHeartbeat_{};             //下一次心跳时间

    Clock::time_point nextStatusAttempt_{};         //下一次状态查询时间

    std::optional<charger::ChargeState>
        lastReportedState_;

    bool stationReported_{false};

    bool requestPending_{false};                     //防止重复发

    bool started_{false};                            //是否开启

    std::thread serviceThread_;

    //用户验证
    TransactionManager transactionManager_;

    // HTTP线程与业务线程之间的状态快照
    mutable std::mutex transactionMutex_;

    Json transactionSnapshot_ = {
        {"state", "Idle"},
        {"transaction_id", -1},
        {"id_tag", ""},
        {"meter_start", 0},
        {"meter_stop", 0},
        {"start_time", ""},
        {"stop_time", ""},
        {"error", ""}
    };

    // 防止重复提交启动请求
    std::atomic<bool> transactionBusy_{false};

    std::atomic<bool> serviceRunning_{false};

    // 以下变量只允许业务线程访问
    bool stopRequested_{false};

    bool startSubmitted_{false};

    bool transactionUncertain_{false};

    Clock::time_point nextTransactionAttempt_{};

    Clock::time_point nextMeterReport_{};

    //用于保存数据
    TransactionStore& store_;

    std::int64_t localId_{0};

    std::atomic<bool> storageHealthy_{true};

    Clock::time_point nextMeterSave_{};
};

}