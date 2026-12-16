#pragma once

#include "charger/IChargeDevice.h"

#include <mutex>
#include <thread>
#include <condition_variable>
#include <chrono>

namespace charger {

class SimDevice final : public IChargeDevice {
public:
    explicit SimDevice(double initialEnergy = 0.0);

    ~SimDevice() override;

    bool start() override;

    bool stop() override;

    Telemetry readTelemetry() const override;

private:
    using Clock = std::chrono::steady_clock;

    // 后台采集任务
    void samplingLoop();

    // 更新模拟电压、电流、温度
    void updateTelemetry();

    // 根据实际时间差累计电量
    void integrateEnergy(Clock::time_point now);

private:
    mutable std::mutex mutex_;

    std::condition_variable cv_;

    Telemetry telemetry_;

    bool exitRequested_{false};

    Clock::time_point lastUpdate_{};

    std::thread samplingThread_;

};

}