#pragma once

namespace charger {

enum class DeviceState {
    Idle, 
    Running,
    Fault
};

struct Telemetry {
    double voltage{0.0};
    double current{0.0};
    double temperature{25.0};

    double power{0.0};       //实时功率

    double energyWh{0.0};    //本次充电累计电量

    double totalEnergyWh{0.0}; //累计电表充电量

    double durationSeconds{0.0};   //本次充电时长

    DeviceState state{DeviceState::Idle};
};

class IChargeDevice {
public:
    virtual ~IChargeDevice() = default;

    virtual bool start() = 0;
    virtual bool stop() = 0;

    virtual Telemetry readTelemetry() const = 0;
};

}