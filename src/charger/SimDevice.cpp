#include "charger/SimDevice.h"

#include <cmath>

namespace charger {

SimDevice::SimDevice(double initialEnergy){
    telemetry_.totalEnergyWh = initialEnergy;

    telemetry_.online = true;

    telemetry_.faultCode = 0;

    telemetry_.controlRequest = 0;

    samplingThread_ = std::thread(&SimDevice::samplingLoop, this);
}

SimDevice::~SimDevice(){
    {
        std::lock_guard<std::mutex> lock(mutex_);

        exitRequested_ = true;
    }

    cv_.notify_all();

    if(samplingThread_.joinable()){
        samplingThread_.join();
    }
}

bool SimDevice::start()
{
    std::lock_guard<std::mutex> lock(mutex_);

    if (telemetry_.state != DeviceState::Idle) {
        return false;
    }

    double totalEnergy = telemetry_.totalEnergyWh;

    telemetry_ = Telemetry{};

    telemetry_.totalEnergyWh = totalEnergy;

    telemetry_.controlRequest = 1;

    telemetry_.state = DeviceState::Running;

    lastUpdate_ = Clock::now();

    updateTelemetry();

    return true;
}

bool SimDevice::stop()
{
    std::lock_guard<std::mutex> lock(mutex_);

    if (telemetry_.state != DeviceState::Running) {
        return false;
    }

    // 补上最后一次采样到停止之间的电量
    integrateEnergy(Clock::now());

    telemetry_.state = DeviceState::Idle;

    telemetry_.controlRequest = 0;

    telemetry_.voltage = 0.0;
    telemetry_.current = 0.0;
    telemetry_.power = 0.0;

    return true;
}

//不返回引用，避免外部修改telemetry_，所以返回Telemetry对象
Telemetry SimDevice::readTelemetry() const
{
    std::lock_guard<std::mutex> lock(mutex_);

    return telemetry_;
}

void SimDevice::integrateEnergy(Clock::time_point now){
    double dt = std::chrono::duration<double>(now - lastUpdate_).count();

    if(dt <= 0.0){
        return;
    }

    double energy = telemetry_.power * dt / 3600.0;

    telemetry_.energyWh += energy;

    telemetry_.totalEnergyWh += energy;

    telemetry_.durationSeconds += dt;

    lastUpdate_ = now;
}

void SimDevice::updateTelemetry()
{
    double t = telemetry_.durationSeconds;

    telemetry_.voltage =
        12.0 + 0.15 * std::sin(t * 0.2);

    telemetry_.current =
        2.4 + 0.12 * std::sin(t * 0.5);

    telemetry_.temperature =
        25.0 + 15.0 *
        (1.0 - std::exp(-t / 120.0));

    telemetry_.power =
        telemetry_.voltage *
        telemetry_.current;
}

void SimDevice::samplingLoop(){
    std::unique_lock<std::mutex> lock(mutex_);

    while(!exitRequested_){
        bool shouldExit = cv_.wait_for(lock, std::chrono::seconds(1), [this](){
            return exitRequested_;
        });

        if(shouldExit){
            break;
        }

        if(telemetry_.state != DeviceState::Running){
            continue;
        }

        auto now = Clock::now();

        integrateEnergy(now);

        updateTelemetry();
    }
}

} // namespace charger