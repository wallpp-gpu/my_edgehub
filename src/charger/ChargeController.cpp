#include "charger/ChargeController.h"

#include <utility>
#include <stdexcept>

namespace charger {

ChargeController::ChargeController(std::unique_ptr<IChargeDevice> device) : device_(std::move(device)){
    if(!device_) {
        throw std::invalid_argument("Charge device cannot be null");
    }
}

ChargeResult ChargeController::startCharge(){
    std::lock_guard<std::mutex> lock(mutex_);

    // 检查业务状态
    if(state_ != ChargeState::Available){
        return ChargeResult::InvalidState;
    }

    //进入准备阶段
    state_ = ChargeState::Preparing;

    if(!device_->start()){
        //尝试停止设备
        device_->stop();

        state_ = ChargeState::Faulted;

        return ChargeResult::DeviceFailure;
    }

    state_ = ChargeState::Charging;

    return ChargeResult::Success;
}

ChargeResult ChargeController::stopCharge(){
    std::lock_guard<std::mutex> lock(mutex_);

    if(state_ == ChargeState::Faulted){
        device_->stop();

        auto data = device_->readTelemetry();

        if(data.state == DeviceState::Idle){
            //保留故障状态
            return ChargeResult::Success;
        }

        return ChargeResult::DeviceFailure;
    }

    if(state_ != ChargeState::Charging){
        return ChargeResult::InvalidState;
    }

    state_ = ChargeState::Finishing;

    if(!device_->stop()){
        state_ = ChargeState::Faulted;

        return ChargeResult::DeviceFailure;
    }

    state_ = ChargeState::Available;
    return ChargeResult::Success;
}

ChargeSnapshot ChargeController::snapshot() const{
    std::lock_guard<std::mutex> lock(mutex_);

    return ChargeSnapshot{
        state_,
        device_->readTelemetry()
    };
}

}