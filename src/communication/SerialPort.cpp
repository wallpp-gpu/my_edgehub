#include "communication/SerialPort.h"

#include <fcntl.h>
#include <unistd.h>
#include <termios.h>
#include <poll.h>
#include <cerrno>
#include <stdexcept>

SerialPort::SerialPort(const std::string& path){
    fd_ = open(path.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if(fd_ < 0){
        throw std::runtime_error("cannot open serial port: " + path);
    }

    termios tty{};

    //获取当前串口属性
    if(tcgetattr(fd_, &tty) != 0){
        close(fd_);
        throw std::runtime_error("tcgetattr failed");
    }

    cfmakeraw(&tty);     //设置原始数据模式

    cfsetispeed(&tty, B115200);     //设置输入波特率
    cfsetospeed(&tty, B115200);     //设置输出波特率

    // 8位数据位
    tty.c_cflag &= ~CSIZE;
    tty.c_cflag |= CS8;

    // 无校验
    tty.c_cflag &= ~PARENB;

    // 2位停止位
    tty.c_cflag |= CSTOPB;

    // 禁止硬件流控
    tty.c_cflag &= ~CRTSCTS;

    // 启用接收，忽略调制解调器控制线
    tty.c_cflag |= CLOCAL | CREAD;

    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 0;

    //将配置应用到串口
    if (tcsetattr(fd_, TCSANOW, &tty) != 0){
        close(fd_);

        throw std::runtime_error(
            "tcsetattr failed");
    }

    tcflush(fd_, TCIOFLUSH);       //清除指定的串口缓冲区
}

SerialPort::~SerialPort()
{
    if (fd_ >= 0)
    {
        close(fd_);
    }
}

//poll等待函数
bool SerialPort::waitEvent(short events, Deadline deadline){
    using namespace std::chrono;

    while(true){
        auto remaining = duration_cast<milliseconds>(deadline - steady_clock::now()).count();

        if(remaining <= 0){
            return false;
        }

        pollfd pfd{};

        //events关心什么
        pfd.fd = fd_;
        pfd.events = events;

        //poll区别
        int ret = poll(&pfd, 1, static_cast<int>(remaining));

        //一次 poll() 调用就完成“监控 + 等待 + 返回结果
        if(ret > 0){
            if(pfd.revents & (POLLERR | POLLHUP | POLLNVAL)){
                return false;
            }

            return (pfd.revents & events) != 0;
        }

        if(ret == 0){
            return false;
        }

        if(errno != EINTR){
            return false;
        }
    }
}

//完整发送
bool SerialPort::writeAll(const uint8_t* data, size_t len, Deadline deadline){
    size_t sent = 0;

    while(sent < len){
        if(!waitEvent(POLLOUT, deadline)){
            return false;
        }

        ssize_t n = write(fd_, data + sent, len - sent);

        if(n > 0){
            sent += static_cast<size_t>(n);
        }else if(n < 0 && errno != EAGAIN && errno != EINTR){
            return false;
        }
    }

    return true;
}

//指定长度读取
bool SerialPort::readExact(uint8_t* data, size_t len, Deadline deadline){
    size_t received = 0;

    while(received < len){
        if(!waitEvent(POLLIN, deadline)){
            return false;
        }

        ssize_t n = read(fd_, data + received, len - received);

        if(n > 0){
            received += static_cast<size_t>(n);
        }else if(n < 0 && errno != EAGAIN && errno != EINTR){
            return false;
        }
    }

    return true;
}

bool SerialPort::flushInput()
{
    return tcflush(fd_, TCIFLUSH) == 0;
}