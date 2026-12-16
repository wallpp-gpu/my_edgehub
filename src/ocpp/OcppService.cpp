#include "ocpp/OcppService.h"

#include <iostream>
#include <utility>
#include <stdexcept>

namespace ocpp {

const char* registrationStateName(RegistrationState state) noexcept{
    switch (state){
        case RegistrationState::Unregistered:
            return "Unregistered";

        case RegistrationState::Registering:
            return "Registering";

        case RegistrationState::Accepted:
            return "Accepted";

        case RegistrationState::Pending:
            return "Pending";

        case RegistrationState::Rejected:
            return "Rejected";
    }
    
    return "Unknown";
}

OcppService::OcppService(charger::ChargeController& controller, TransactionStore& store) : controller_(controller), timer_(ioc_), store_(store){
    if(store_.hasUnresolved()){
        transactionBusy_.store(true);
        transactionUncertain_ = true;
        transactionManager_.fail("Unresolved transaction in database");
        publishTransaction();
    }
}

OcppService::~OcppService(){
    stop();
}

void OcppService::start(const std::string& host, const std::string& port, const std::string& target){
    if(started_){
        return;
    }

    started_ = true;

    nextBoot_ = Clock::now();

    try{
        client_.start(host, port, target);
        scheduleTick();

        serviceRunning_.store(true);

        serviceThread_ = std::thread([this](){
            ioc_.run();
        });

    }catch(...){
        stop();

        throw;
    }
}

void OcppService::stop(){
    serviceRunning_.store(false);
    //停止业务定时任务
    ioc_.stop();

    if(serviceThread_.joinable()){
        serviceThread_.join();
    }

    boost::system::error_code ec;

    timer_.cancel(ec);

    stopLocalDevice();

    try{
        if(storageHealthy_.load()){
            store_.saveEnergy(controller_.snapshot().telemetry.totalEnergyWh);
        }
    }catch(const std::exception& e){
        std::cerr << "[DB] " << e.what() << std::endl;
    }

    //等待协议层、传输层线程退出
    client_.stop();

    registration_.store(RegistrationState::Unregistered);
}

//状态查询接口
bool OcppService::isConnected() const noexcept
{
    return client_.isConnected();
}

RegistrationState
OcppService::registrationState() const noexcept
{
    return registration_.load();
}

int OcppService::heartbeatInterval() const noexcept
{
    return heartbeatInterval_.load();
}

//业务周期调度器
void OcppService::scheduleTick(){
    timer_.expires_after(std::chrono::milliseconds(200));

    timer_.async_wait([this](const boost::system::error_code& ec){
        if(ec){
            return;
        }
        tick();

        scheduleTick();
    });
}

//调度
void OcppService::tick()
{
    auto now = Clock::now();

    if (storageHealthy_.load() &&
        now >= nextMeterSave_)
    {
        try {
            store_.saveEnergy(
                controller_.snapshot().telemetry.totalEnergyWh
            );
        } catch (const std::exception& e) {

            std::cerr << "[DB] " << e.what() << std::endl;

            storageHealthy_.store(false);
            transactionBusy_.store(true);
            transactionUncertain_ = true;

            controller_.stopCharge();

            transactionManager_.fail("Meter save failed");

            publishTransaction();
        }

        nextMeterSave_ = now + std::chrono::seconds(5);
    }

    auto txState = transactionManager_.current().state;

    // 1. 检查 WebSocket 连接
    if (!client_.isConnected()) {

        registration_.store(
            RegistrationState::Unregistered
        );

        stationReported_ = false;

        lastReportedState_.reset();

        if(txState == TransactionState::Starting && !startSubmitted_ && !requestPending_){
            if(stopLocalDevice()){
                transactionManager_.fail("Disconnected before transaction report");
            }
            transactionBusy_.store(false);

            publishTransaction();
        }

        return;
    }

    // 2. 当前仍有请求等待响应
    if (requestPending_) {
        return;
    }

    // 3. 尚未注册成功
    if (registration_.load() !=
        RegistrationState::Accepted)
    {
        if (now >= nextBoot_) {

            sendBootNotification();
        }

        return;
    }

    //交易调度,数据库异常，停止交易
    if(storageHealthy_.load() && !transactionUncertain_ && now >= nextTransactionAttempt_){
        switch(txState){
            case TransactionState::Authorizing:
                sendAuthorize();
                return;
            case TransactionState::Starting:
                sendStartTransaction();
                return;
            case TransactionState::Stopping:
                sendStopTransaction();
                return;
            default:
                break;
        }
    }

    // 4. 首次上报整桩状态
    if (!stationReported_ &&
        now >= nextStatusAttempt_)
    {
        sendStatusNotification(
            0,
            charger::ChargeState::Available
        );

        return;
    }

    // 5. 获取当前充电状态
    auto snapshot = controller_.snapshot();

    // 6. 优先处理到期的心跳
    if (now >= nextHeartbeat_) {

        sendHeartbeat();

        return;
    }

    // 7. 状态变化检测
    if ((!lastReportedState_ ||
        *lastReportedState_ != snapshot.state) &&
        now >= nextStatusAttempt_)
    {
        sendStatusNotification(
            1,
            snapshot.state
        );

        return;
    }

    //8. meter
    if(!requestPending_ && txState == TransactionState::Active && !transactionUncertain_ && now >= nextMeterReport_){
        sendMeterValues();
    }
}

//bootnotification自动注册,重要函数
void OcppService::sendBootNotification()
{
    Json payload = {

        {"chargePointVendor", "EdgeHub"},

        {"chargePointModel", "A7A-STM32"},

        {"chargePointSerialNumber", "CP-001"},

        {"firmwareVersion", "1.0.0"}
    };

    requestPending_ = true;

    registration_.store(
        RegistrationState::Registering
    );

    bool accepted = client_.sendCall(

        "BootNotification",

        payload,

        [this](
            CallStatus status,
            const Json& response)
        {
            boost::asio::post(

                ioc_,

                [this, status, response]()
                {
                    requestPending_ = false;

                    auto now = Clock::now();

                    // 网络异常或者请求超时
                    if (status != CallStatus::Success) {

                        registration_.store(
                            RegistrationState::Unregistered
                        );

                        nextBoot_ =
                            now + std::chrono::seconds(10);

                        return;
                    }

                    try {

                        std::string result =
                            response.at("status")
                                .get<std::string>();

                        if (!response.at("interval")
                                     .is_number_integer() ||
                            !response.at("currentTime")
                                     .is_string()) {

                            throw std::runtime_error(
                                "Invalid BootNotification response"
                            );
                        }

                        int interval =
                            response.at("interval")
                                .get<int>();

                        if (interval < 0) {

                            throw std::runtime_error(
                                "Invalid interval"
                            );
                        }

                        if (result == "Accepted") {

                            heartbeatInterval_.store(
                                interval
                            );

                            nextHeartbeat_ =
                                interval == 0
                                    ? Clock::time_point::max()
                                    : now + std::chrono::seconds(
                                        interval
                                    );

                            lastReportedState_.reset();

                            stationReported_ = false;

                            nextStatusAttempt_ = now;

                            registration_.store(
                                RegistrationState::Accepted
                            );

                            std::cout
                                << "[OCPP] Registered, interval="
                                << interval
                                << "s\n";

                        } else if (result == "Pending") {

                            registration_.store(
                                RegistrationState::Pending
                            );

                            nextBoot_ =
                                now + std::chrono::seconds(
                                    interval > 0 ? interval : 60
                                );

                        } else if (result == "Rejected") {

                            registration_.store(
                                RegistrationState::Rejected
                            );

                            nextBoot_ =
                                now + std::chrono::seconds(
                                    interval > 0 ? interval : 60
                                );

                        } else {

                            throw std::runtime_error(
                                "Unknown registration status"
                            );
                        }

                    } catch (const std::exception& e) {

                        std::cerr
                            << "[OCPP] Boot error: "
                            << e.what()
                            << std::endl;

                        registration_.store(
                            RegistrationState::Unregistered
                        );

                        nextBoot_ =
                            now + std::chrono::seconds(10);
                    }
                }
            );
        }
    );

    if (!accepted) {

        requestPending_ = false;

        registration_.store(
            RegistrationState::Unregistered
        );

        nextBoot_ =
            Clock::now() + std::chrono::seconds(1);
    }
}

//实现心跳
void OcppService::sendHeartbeat()
{
    requestPending_ = true;

    bool accepted = client_.sendCall(
        "Heartbeat",
        Json::object(),
        [this](CallStatus status, const Json& response)
        {
            boost::asio::post(ioc_, [this, status, response](){

                requestPending_ = false;

                if(status == CallStatus::Success &&
                   response.contains("currentTime") &&
                   response["currentTime"].is_string())
                {
                    std::cout << "[OCPP] Heartbeat OK: "
                              << response["currentTime"]
                              << std::endl;
                }else{
                    std::cerr << "[OCPP] Heartbeat failed\n";
                }

                int interval = heartbeatInterval_.load();

                nextHeartbeat_ =
                    interval == 0
                    ? Clock::time_point::max()
                    : Clock::now() +
                      std::chrono::seconds(interval);
            });
        }
    );

    if(!accepted){
        requestPending_ = false;
        nextHeartbeat_ =
            Clock::now() + std::chrono::seconds(1);
    }
}

//状态上报
void OcppService::sendStatusNotification(int connectorId, charger::ChargeState state){
    Json payload = {

        {"connectorId", connectorId},

        {"status",
            charger::chargeStateName(state)},

        {"errorCode",
            state == charger::ChargeState::Faulted
                ? "OtherError"
                : "NoError"}
    };

    requestPending_ = true;

    bool accepted = client_.sendCall(

        "StatusNotification",

        payload,

        [this, connectorId, state](
            CallStatus status,
            const Json&)
        {
            boost::asio::post(

                ioc_,

                [this, connectorId, state, status]()
                {
                    requestPending_ = false;

                    if (status == CallStatus::Success) {

                        //桩级：上电报一次 Available，进入维护模式报 Unavailable，整个桩故障报 Faulted。变化很少。
                        //连接器级：插枪 Preparing → 开始充电 Charging → 暂停 SuspendedEV → 充满 Finishing → 拔枪 Available。一天可能变几十次。
                        if (connectorId == 0) {

                            stationReported_ = true;

                        } else {

                            lastReportedState_ = state;
                        }

                        nextStatusAttempt_ = Clock::now();

                        std::cout
                            << "[OCPP] Connector "
                            << connectorId
                            << " status: "
                            << charger::chargeStateName(state)
                            << std::endl;

                    } else {

                        nextStatusAttempt_ =
                            Clock::now() +
                            std::chrono::seconds(5);

                        std::cerr
                            << "[OCPP] Status report failed\n";
                    }
                }
            );
        }
    );

    if (!accepted) {

        requestPending_ = false;

        nextStatusAttempt_ =
            Clock::now() + std::chrono::seconds(1);
    }
}

//实现交易状态发布
void OcppService::publishTransaction(){
    if(storageHealthy_.load() && (localId_ != 0 || transactionManager_.current().state == TransactionState::Authorizing)){
        try{
            store_.saveEnergy(controller_.snapshot().telemetry.totalEnergyWh);
            localId_ = store_.save(localId_, transactionManager_.current(), transactionUncertain_);
        }catch(const std::exception& e){
            std::cerr << "[DB]" << e.what() << std::endl;

            storageHealthy_.store(false);
            transactionBusy_.store(true);
            transactionUncertain_ = true;

            controller_.stopCharge();

            transactionManager_.fail("Database error");
        }
    }

    const auto& tx = transactionManager_.current();

    Json data = {
        {"state",
            transactionStateName(tx.state)},

        {"transaction_id", tx.transactionId},

        {"local_id", localId_},
        {"storage_healthy", storageHealthy_.load()},

        {"id_tag", tx.idTag},

        {"meter_start", tx.meterStart},

        {"meter_stop", tx.meterStop},

        {"start_time", tx.startTime},

        {"stop_time", tx.stopTime},

        {"error", tx.error}
    };
    std::lock_guard<std::mutex> lock(transactionMutex_);

    transactionSnapshot_ = std::move(data);
}

//得到交易状态快照
Json OcppService::transactionStatus() const {
    std::lock_guard<std::mutex> lock(transactionMutex_);

    return transactionSnapshot_;
}

//交易启动
bool OcppService::requestStart(std::string idTag){
    if(!storageHealthy_.load()){
        return false;
    }

    if(idTag.empty() || idTag.size() > 20){
        return false;
    }

    if(!serviceRunning_.load() || !client_.isConnected() || registration_.load() != RegistrationState::Accepted){
        return false;
    }

    if(transactionBusy_.exchange(true)){
        return false;
    }

    boost::asio::post(ioc_, [this, idTag = std::move(idTag)](){
        if(!client_.isConnected() || registration_.load() != RegistrationState::Accepted || controller_.snapshot().state != charger::ChargeState::Available){
            transactionBusy_.store(false);
            return;
        }
        if (!transactionManager_.begin(idTag)) {
            transactionBusy_.store(false);
            return;
        }

        //这里不直接发送 Authorize，而是由下一次 tick() 统一调度。
        stopRequested_ = false;
        startSubmitted_ = false;
        transactionUncertain_ = false;
        localId_ = 0;
        nextTransactionAttempt_ = Clock::now();
        publishTransaction();
    });

    return true;
}

bool OcppService::requestStop(){
    if(!serviceRunning_.load()){
        return false;
    }
    boost::asio::post(ioc_, [this](){
        auto state = transactionManager_.current().state;
        if(state == TransactionState::Authorizing){
            transactionManager_.fail("Cancelled by user");
            transactionBusy_.store(false);
            publishTransaction();
            return;
        }
        if(state != TransactionState::Starting && state != TransactionState::Active){
            return;
        }
        stopRequested_ = true;
        if(!stopLocalDevice()){
            return;
        }

        if(state == TransactionState::Active){
            transactionManager_.prepareStop(static_cast<std::int64_t>(controller_.snapshot().telemetry.totalEnergyWh));
            nextTransactionAttempt_ = Clock::now();
        }else if(!startSubmitted_){
            transactionManager_.fail("cannelled before transaction report");
            transactionBusy_.store(false);
        }

        publishTransaction();

    });

    return true;
}

//实现authorize,授权成功后启动模拟设备，然后进入 Starting 状态，等待发送交易开始消息。
void OcppService::sendAuthorize(){
    Json payload = {
        {
            "idTag", transactionManager_.current().idTag
        }
    };
    requestPending_ = true;
    bool accepted = client_.sendCall(
        "Authorize",
        payload,
        [this](CallStatus status,const Json& response){
            boost::asio::post(ioc_,[this, status, response](){
                requestPending_ = false;
                if(transactionManager_.current().state != TransactionState::Authorizing){
                    return;
                }
                bool authorized = false;
                try{
                    authorized = status == CallStatus::Success && response.at("idTagInfo").at("status") == "Accepted";

                }catch(const Json::exception&){
                    authorized = false;
                }

                if(!authorized){
                    transactionManager_.fail("Authorization failed");
                    transactionBusy_.store(false);
                    publishTransaction();
                    return;
                }
                auto meter = static_cast<std::int64_t>(controller_.snapshot().telemetry.totalEnergyWh);
                auto result = controller_.startCharge();
                if(result != charger::ChargeResult::Success){
                    transactionManager_.fail("Device start failed");
                    transactionBusy_.store(false);
                    publishTransaction();
                    return;
                }
                transactionManager_.setStarted(meter);
                nextTransactionAttempt_ = Clock::now();
                publishTransaction();
                std::cout << "[OCPP] Authorization accepted\n";
            });
        }
    );
    if(!accepted){
        requestPending_ = false;
        nextTransactionAttempt_ = Clock::now() + std::chrono::seconds(1);
    }
}

//实现 StartTransaction
/*停止本地设备。
标记交易结果不确定。
禁止开始下一笔交易。*/
void OcppService::sendStartTransaction(){
    const auto& tx = transactionManager_.current();

    Json payload = {
        {"connectorId", 1},
        {"idTag", tx.idTag},
        {"meterStart", tx.meterStart},
        {"timestamp", tx.startTime}
    };

    requestPending_ = true;

    bool accepted = client_.sendCall(
        "StartTransaction", payload, [this](CallStatus status, const Json& response){
            boost::asio::post(ioc_, [this, status, response](){
                requestPending_ = false;
                if(!storageHealthy_.load()){
                    return;
                }
                if(transactionManager_.current().state != TransactionState::Starting){
                    return;
                }
                int transactionId = -1;
                bool authorized = false;
                
                try{
                    if(status == CallStatus::Success && response.at("transactionId").is_number_integer()){
                        transactionId = response.at("transactionId").get<int>();

                        authorized = response.at("idTagInfo").at("status") == "Accepted";
                    }
                }catch(const Json::exception&){
                    authorized = false;
                }

                if(transactionId < 0){
                    if(!stopLocalDevice()){
                        return;
                    }
                    transactionUncertain_ = true;
                    transactionManager_.fail("StartTransaction result uncertain");

                    publishTransaction();
                    return;
                }

                transactionManager_.activate(transactionId);
                nextMeterReport_ = Clock::now() + std::chrono::seconds(5);
                if(!authorized || stopRequested_){
                    if(!stopLocalDevice()){
                        return;
                    }
                    transactionManager_.prepareStop(static_cast<std::int64_t>(controller_.snapshot().telemetry.totalEnergyWh));
                }
                nextTransactionAttempt_ = Clock::now();

                publishTransaction();

                std::cout << "[OCPP] Transaction ID: " << transactionId << std::endl;

            });
        }
    );
    if(accepted){
        startSubmitted_ = true;
    }else{
        requestPending_ = false;
        nextTransactionAttempt_ = Clock::now() + std::chrono::seconds(1);
    }
}

//实现stopTransaction
void OcppService::sendStopTransaction(){
    const auto& tx = transactionManager_.current();

    Json payload = {
        {"transactionId", tx.transactionId},
        {"meterStop", tx.meterStop},
        {"timestamp", tx.stopTime},
        {"reason","Local"}
    };
    requestPending_ = true;

    bool accepted = client_.sendCall(
        "StopTransaction",
        payload,

        [this](CallStatus status, const Json&)
        {
            boost::asio::post(
                ioc_,
                [this, status]()
                {
                    requestPending_ = false;
                    if(!storageHealthy_.load()){
                        return;
                    }

                    if (status == CallStatus::Success) {

                        transactionManager_.complete();

                        transactionBusy_.store(false);

                        publishTransaction();

                        std::cout
                            << "[OCPP] Transaction completed\n";

                    } else {

                        // 保留原交易信息，避免覆盖
                        transactionUncertain_ = true;

                        transactionManager_.fail(
                            "StopTransaction not confirmed"
                        );

                        publishTransaction();
                    }
                }
            );
        }
    );

    if (!accepted) {

        requestPending_ = false;

        nextTransactionAttempt_ =
            Clock::now() + std::chrono::seconds(1);
    }
}

bool OcppService::stopLocalDevice()
{
    auto snapshot = controller_.snapshot();

    if (snapshot.telemetry.state ==
        charger::DeviceState::Idle)
    {
        return true;
    }

    controller_.stopCharge();

    if (controller_.snapshot().telemetry.state !=
        charger::DeviceState::Idle)
    {
        transactionManager_.fail(
            "Device failed to stop"
        );

        transactionUncertain_ = true;

        publishTransaction();

        return false;
    }

    return true;
}

void OcppService::sendMeterValues(){
    const auto& tx = transactionManager_.current();
    if(tx.state != TransactionState::Active || tx.transactionId < 0){
        return;
    }
    auto snapshot = controller_.snapshot();
    const auto& t = snapshot.telemetry;
    
    Json values = Json::array({
        {
            {"value", std::to_string(t.voltage)},
            {"measurand", "Voltage"},
            {"unit","V"}
        },
        {
            {"value", std::to_string(t.current)},
            {"measurand", "Current.Import"},
            {"unit", "A"}
        },
        {
            {"value", std::to_string(t.power)},
            {"measurand", "Power.Active.Import"},
            {"unit", "W"}
        },
        {
            {"value", std::to_string(t.totalEnergyWh)},
            {"measurand", "Energy.Active.Import.Register"},
            {"unit", "Wh"}
        }
    });
    Json payload = {
        {"connectorId", 1},
        {"transactionId", tx.transactionId},
        {"meterValue", Json::array({
            {
                {"timestamp", utcNow()},
                {"sampledValue", values}
            }
        })}
    };

    requestPending_ = true;

    bool accepted = client_.sendCall(
        "MeterValues", payload,
        [this](CallStatus status, const Json&){
            //将响应处理交回业务线程
            boost::asio::post(ioc_, [this, status](){
                requestPending_ = false;
                std::cout << "[OCPP] MeterValues " << (status == CallStatus::Success ? "OK" : "Failed") << std::endl;
            });
        }
    );
    if(!accepted){
        requestPending_ = false;
    }

    nextMeterReport_ =Clock::now() + std::chrono::seconds(5);
}

}