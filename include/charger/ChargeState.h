//定义充电业务状态
#pragma once

namespace charger {

enum class ChargeState {
    Available, //充电器空闲
    Preparing, //充电器准备中
    Charging,  //充电器正在充电
    Finishing,  //充电器正在结束充电
    Faulted,    //充电器故障
};

inline const char* chargeStateName(ChargeState state) noexcept{
    switch (state) {
        case ChargeState::Available:
            return "Available";
        
        case ChargeState::Preparing:
            return "Preparing";

        case ChargeState::Charging:
            return "Charging";

        case ChargeState::Finishing:
            return "Finishing";

        case ChargeState::Faulted:
            return "Faulted";

    }
    return "Unknown";
}

}