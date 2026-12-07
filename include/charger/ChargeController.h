#pragma once

#include "charger/IChargeDevice.h"
#include "charger/ChargeState.h"

#include <memory>
#include <mutex>

namespace charger {

//业务层需要区分操作失败原因
enum class ChargeResult {
    Success,    //充电成功
    InvalidState,   //设备在充电
    DeviceFailure   //充电器设备故障
};

//充电快照，包含充电器状态和设备遥测数据
struct ChargeSnapshot {
    ChargeState state;
    Telemetry telemetry;
};

class ChargeController{
public:

    //依赖注入，ChargeController拥有device的所有权，不需要sindevice
    explicit ChargeController(std::unique_ptr<IChargeDevice> device);

    ChargeResult startCharge();

    ChargeResult stopCharge();

    ChargeSnapshot snapshot() const;

private:
    std::unique_ptr<IChargeDevice> device_;

    mutable std::mutex mutex_;

    ChargeState state_{ChargeState::Available};
};

}