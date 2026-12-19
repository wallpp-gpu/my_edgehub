#include "charger/ModbusDevice.h"

#include <chrono>

namespace charger{

ModbusDevice::ModbusDevice(const std::string& path, double initialEnergyWh) : master_(path, 1){
    telemetry_.state = DeviceState::Fault;
    telemetry_.totalEnergyWh = initialEnergyWh;

    pollingThread_ = std::thread(&ModbusDevice::pollingLoop, this);
}

ModbusDevice::~ModbusDevice(){
    running_ = false;

    if(pollingThread_.joinable()){
        pollingThread_.join();
    }
}

Telemetry ModbusDevice::readTelemetry() const{
    std::lock_guard<std::mutex> lock(telemetryMutex_);

    return telemetry_;
}

//实现后台轮询
void ModbusDevice::pollingLoop(){
    using namespace std::chrono;

    auto lastTime = steady_clock::now();

    bool previousRunning = false;

    while(running_){
        std::vector<uint16_t> regs;

        bool ok = master_.readHoldingRegisters(0x0000, 6, regs);

        auto now = steady_clock::now();

        double dt = duration<double>(now - lastTime).count();

        lastTime = now;

        {
            std::lock_guard<std::mutex> lock(telemetryMutex_);

            if(ok){
                telemetry_.voltage = regs[0] / 100.0;

                telemetry_.current = regs[1] / 100.0;

                telemetry_.temperature = static_cast<int16_t>(regs[2]) / 10.0;

                telemetry_.power = telemetry_.voltage * telemetry_.current;

                telemetry_.online = true;

                telemetry_.faultCode = regs[4];

                telemetry_.controlRequest = regs[5];
                //3和4是什么
                if(regs[4] != 0){
                    telemetry_.state = DeviceState::Fault;
                }else{
                    switch(regs[3]){
                        case 0:
                            telemetry_.state =
                                DeviceState::Idle;
                            break;

                        case 1:
                            telemetry_.state =
                                DeviceState::Running;
                            break;

                        default:
                            telemetry_.state =
                                DeviceState::Fault;
                            break;
                    }
                }

                bool currentRunning = telemetry_.state == DeviceState::Running;

                if(currentRunning && !previousRunning){
                    telemetry_.energyWh = 0;
                    telemetry_.durationSeconds = 0;
                }
                if (currentRunning && previousRunning){
                    double energy = telemetry_.power * dt / 3600.0;

                    telemetry_.energyWh += energy;

                    telemetry_.totalEnergyWh += energy;

                    telemetry_.durationSeconds += dt;
                }
                previousRunning = currentRunning;
            }else{
                telemetry_.state = DeviceState::Fault;

                previousRunning = false;

                telemetry_.online = false;
            }
        }

        std::this_thread::sleep_for(milliseconds(500));

    }
}

bool ModbusDevice::waitState(DeviceState expected){
    using namespace std::chrono;

    auto deadline = steady_clock::now() + seconds(1);

    while(steady_clock::now() < deadline){
        std::vector<uint16_t> regs;

        if(!master_.readHoldingRegisters(0x0000, 6, regs)){
            return false;
        }

        if(expected == DeviceState::Running){
            if(regs[4] != 0 ||regs[3] == 2){
                return false;
            }
            if(regs[3] == 1){
                return true;
            }
        }

        if(expected == DeviceState::Idle && regs[3] == 0){
            return true;
        }

        std::this_thread::sleep_for(milliseconds(50));

    }

    return false;
}

bool ModbusDevice::start(){
    std::lock_guard<std::mutex> lock(commandMutex_);

    if(!master_.writeSingleRegister(0x0005, 1)){
        master_.writeSingleRegister(0x0005, 0);
        return false;
    }

    if (!waitState(DeviceState::Running)){
        master_.writeSingleRegister(0x0005, 0);

        return false;
    }

    return true;
}

bool ModbusDevice::stop(){
    std::lock_guard<std::mutex> lock(commandMutex_);

    if (!master_.writeSingleRegister(0x0005, 0)){
        return false;
    }

    return waitState(DeviceState::Idle);
}

}