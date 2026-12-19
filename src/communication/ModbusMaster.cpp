#include "communication/ModbusMaster.h"

#include <chrono>
#include <thread>

ModbusMaster::ModbusMaster(const std::string& path, uint8_t slaveId) : serial_(path), slaveId_(slaveId){

}

uint16_t ModbusMaster::crc16(const uint8_t* data, size_t len){

    uint16_t crc = 0xFFFF;

    for (size_t i = 0; i < len; ++i){
        crc ^= data[i];

        for (int j = 0; j < 8; ++j){
            if (crc & 0x0001){
                crc = (crc >> 1) ^ 0xA001;
            }else{
                crc >>= 1;
            }
        }
    }

    return crc;

}

void ModbusMaster::appendCRC(std::vector<uint8_t>&frame){
    uint16_t crc = crc16(frame.data(), frame.size());

    frame.push_back(crc & 0xFF);
    frame.push_back(crc >> 8);
}

bool ModbusMaster::checkCRC(const std::vector<uint8_t>& frame){
    if(frame.size() < 4){
        return false;
    }

    size_t n = frame.size();

    uint16_t received = frame[n -2] | (static_cast<uint16_t>(frame[n - 1]) << 8);

    return received == crc16(frame.data(), n - 2);
}

//通用事务函数
bool ModbusMaster::transact(const std::vector<uint8_t>& request, std::vector<uint8_t>& response){
    using namespace std::chrono;

    std::lock_guard<std::mutex> lock(mutex_);

    std::this_thread::sleep_for(milliseconds(2));

    if(!serial_.flushInput()){
        return false;
    }

    auto deadline = steady_clock::now() + milliseconds(300);

    auto fail = [&](){
        // 简单的异常后等待与缓冲区清理
        std::this_thread::sleep_for(milliseconds(300));

        serial_.flushInput();

        return false;
    };

    if(!serial_.writeAll(request.data(), request.size(), deadline)){
        return fail();
    }

    response.resize(2);

    if(!serial_.readExact(response.data(), response.size(), deadline)){
        return fail();
    }

    if(response[0] != slaveId_){
        return fail();
    }

    uint8_t function = response[1];
    size_t totalLength = 0;

    if(function == (request[1] | 0x80)){
        totalLength = 5;
    }else if(function == 0x03 && request[1] == 0x03){
        response.resize(3);

        if(!serial_.readExact(response.data() + 2, 1, deadline)){
            return fail();
        }

        uint8_t byteCount = response[2];

        if(byteCount == 0 || byteCount >250 || byteCount % 2 != 0){
            return fail();
        }

        totalLength = 5 + byteCount;
    }else if(function == 0x06 && request[1] == 0x06){
        totalLength = 8;
    }else{
        return fail();
    }

    size_t received = response.size();

    response.resize(totalLength);

    if(!serial_.readExact(response.data() + received, totalLength - received, deadline)){
        return fail();
    }

    if(!checkCRC(response)){
        return fail();
    }

    // 合法异常响应也表示业务请求失败
    if(function & 0x80){
        return false;
    }

    return true;

}

//实现03读取寄存器
bool ModbusMaster::readHoldingRegisters(uint16_t address, uint16_t count, std::vector<uint16_t>& values){
    if(count == 0 || count > 125){
        return false;
    }
    std::vector<uint8_t> request{
        slaveId_,
        0x03,
        static_cast<uint8_t>(address >> 8),
        static_cast<uint8_t>(address & 0xFF),
        static_cast<uint8_t>(count >>8),
        static_cast<uint8_t>(count & 0xFF) 
    };

    appendCRC(request);

    std::vector<uint8_t> response;

    if(!transact(request, response)){
        return false;
    }

    if(response.size() != static_cast<size_t>(5 + count * 2) || response[2] != count * 2){
        return false;
    }

    values.resize(count);

    for(size_t i = 0; i < count; ++i){
        values[i] = (static_cast<uint16_t>(response[3 + i * 2]) << 8) | response[4 + i * 2];
    }

    return true;

}

//实现06写入寄存器
bool ModbusMaster::writeSingleRegister(uint16_t address, uint16_t value){
    std::vector<uint8_t> request{
        slaveId_,
        0x06, 

        static_cast<uint8_t>(address >> 8),
        static_cast<uint8_t>(address & 0xFF),

        static_cast<uint8_t>(value >> 8),
        static_cast<uint8_t>(value & 0xFF),
    };

    appendCRC(request);

    std::vector<uint8_t> response;

    if(!transact(request, response)){
        return false;
    }

    return response == request;
}