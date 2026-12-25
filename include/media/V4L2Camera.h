#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

#include <linux/videodev2.h>

class V4L2Camera{
public:
    V4L2Camera(const std::string& device, uint32_t width, uint32_t height, uint32_t fps);
    ~V4L2Camera();

    V4L2Camera(const V4L2Camera&) = delete;
    V4L2Camera& operator=(const V4L2Camera&) = delete;

    bool captureFrame(std::vector<uint8_t>& frame);

private:
    struct Buffer{
        void* start;
        size_t length;
    };

    void configure(uint32_t width, uint32_t height, uint32_t fps);

    void initBuffer();                  //申请并映射缓冲区

    void startStreaming();              //启动视频采集

    void cleanup() noexcept;            //统一释放资源

    int fd_ = -1;

    bool streaming_ = false;             //是否正在采集

    std::vector<Buffer> buffers_;       //所有mmap映射缓冲区


};