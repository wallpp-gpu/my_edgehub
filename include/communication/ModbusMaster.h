#pragma once

#include "communication/SerialPort.h"

#include <vector>
#include <mutex>

class ModbusMaster{
public:
    explicit ModbusMaster(const std::string& path, uint8_t slaveId = 1);

    bool readHoldingRegisters(uint16_t address, uint16_t count, std::vector<uint16_t>& values);

    bool writeSingleRegister(uint16_t address, uint16_t value);

private:
    static uint16_t crc16(const uint8_t* data, size_t len);

    static void appendCRC(std::vector<uint8_t>&frame);

    static bool checkCRC(const std::vector<uint8_t>& frame);

    bool transact(const std::vector<uint8_t>&request, std::vector<uint8_t>& response);

    SerialPort serial_;

    uint8_t slaveId_;

    std::mutex mutex_;

};