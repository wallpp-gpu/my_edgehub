#pragma once

#include "charger/IChargeDevice.h"
#include "communication/ModbusMaster.h"

#include <atomic>
#include <thread>
#include <mutex>

namespace charger
{

class ModbusDevice : public IChargeDevice
{
public:
    explicit ModbusDevice(const std::string& path, double initialEnergyWh = 0.0);

    ~ModbusDevice() override;

    bool start() override;

    bool stop() override;

    Telemetry readTelemetry() const override;

private:
    void pollingLoop();

    bool waitState(DeviceState expected);

    ModbusMaster master_;

    mutable std::mutex telemetryMutex_;

    std::mutex commandMutex_;

    Telemetry telemetry_{};

    std::atomic<bool> running_{true};

    //持续读取 STM32 的最新状态
    std::thread pollingThread_;
};

}