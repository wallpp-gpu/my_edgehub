#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <chrono>

class SerialPort{
public:
    using Deadline = std::chrono::steady_clock::time_point;

    explicit SerialPort(const std::string& path);

    ~SerialPort();

    SerialPort(const SerialPort&) = delete;
    SerialPort& operator=(const SerialPort&) = delete;

    bool writeAll(const uint8_t* data, size_t len, Deadline deadline);

    bool readExact(uint8_t* data, size_t len, Deadline deadline);

    bool flushInput();

private:
    bool waitEvent(short events, Deadline deadline);

    int fd_ = -1;

};