#include "media/V4L2Camera.h"

#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <poll.h>

#include <cerrno>
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace{

int xioctl(int fd, unsigned long request, void* arg){
    int result;

    do{
        result = ioctl(fd, request, arg);
    }while(result == -1 && errno == EINTR);

    return result;
}

void checkIoctl(int fd, unsigned long request, void* arg, const char* name){

    if(xioctl(fd, request, arg) == -1){
        throw std::runtime_error(std::string(name) + ": " + std::strerror(errno));
    }
}
}

V4L2Camera::V4L2Camera(const std::string& device, uint32_t width, uint32_t height, uint32_t fps){
    fd_ = open(device.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);

    if(fd_ < 0){
        throw std::runtime_error(std::string("Open camera failed: ") + std::strerror(errno));
    }

    try{
        configure(width, height ,fps);

        initBuffer();

        startStreaming();
    }catch(...){
        cleanup();
        throw;
    }
}

void V4L2Camera::configure(uint32_t width, uint32_t height, uint32_t fps){
    //指代能力
    v4l2_capability cap{};

    checkIoctl(fd_, VIDIOC_QUERYCAP, &cap, "VIDIOC_QUERYCAP");

    uint32_t caps = (cap.capabilities & V4L2_CAP_DEVICE_CAPS) ? cap.device_caps : cap.capabilities;

    if(!(caps & V4L2_CAP_VIDEO_CAPTURE) || !(caps & V4L2_CAP_STREAMING)){
        throw std::runtime_error("Unsupported camera capsbilities");
    }

    std::cout << "Camera: " << cap.card << '\n';

    //配置格式
    v4l2_format fmt{};

    fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

    fmt.fmt.pix.width = width;
    fmt.fmt.pix.height = height;

    fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_MJPEG;

    fmt.fmt.pix.field = V4L2_FIELD_ANY;

    checkIoctl(fd_, VIDIOC_S_FMT, &fmt, "VIOIOC_S_ FMT");

    if(fmt.fmt.pix.pixelformat != V4L2_PIX_FMT_MJPEG){
        throw std::runtime_error("Camera did not accept MJPEG");
    }

    std::cout << "Resolution: " << fmt.fmt.pix.width << "x" << fmt.fmt.pix.height << "\n";

    //配置频率fps
    v4l2_streamparm parm{};

    parm.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

    if(xioctl(fd_, VIDIOC_G_PARM, &parm) == 0 && (parm.parm.capture.capability & V4L2_CAP_TIMEPERFRAME)){
        parm.parm.capture.timeperframe.numerator = 1;

        parm.parm.capture.timeperframe.denominator = fps;

        checkIoctl(fd_, VIDIOC_S_PARM, &parm, "VIDIOC_S_PARM");

        std::cout << "Frame interval: " << parm.parm.capture.timeperframe.numerator << "/" << parm.parm.capture.timeperframe.denominator << " s\n";

    }
}

void V4L2Camera::initBuffer(){
    v4l2_requestbuffers req{};

    req.count = 4;
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

    req.memory = V4L2_MEMORY_MMAP;

    checkIoctl(fd_, VIDIOC_REQBUFS, &req, "VIDIOC_REQBUFS");

    if(req.count < 2){
        throw std::runtime_error("Insufficient camera buffers");
    }

    buffers_.reserve(req.count);

    for(uint32_t i = 0; i < req.count; ++i){
        //指的是用户空间的映射缓冲区
        v4l2_buffer buf{};

        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

        buf.memory = V4L2_MEMORY_MMAP;

        buf.index = i;

        checkIoctl(
            fd_,
            VIDIOC_QUERYBUF,
            &buf,
            "VIDIOC_QUERYBUF"
        );

        //设置映射
        void* ptr = mmap(nullptr, buf.length, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, buf.m.offset);

        if(ptr == MAP_FAILED){
            throw std::runtime_error("Camera mmap failed");
        }

        buffers_.push_back({ptr, buf.length});

        checkIoctl(fd_, VIDIOC_QBUF, &buf, "VIDIOC_QBUF");
    }

    std::cout << "Buffers: " << buffers_.size() << '\n';
}

void V4L2Camera::startStreaming(){

    v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

    checkIoctl(fd_, VIDIOC_STREAMON, &type, "VIDIOC_STREAMON");

    streaming_  = true;

}

bool V4L2Camera::captureFrame(std::vector<uint8_t>& frame){
    pollfd pfd{};

    pfd.fd = fd_;

    pfd.events = POLLIN;

    int result = poll(&pfd, 1, 2000);

    if(result == 0){
        return false;
    }

    if(result < 0){
        if(errno == EINTR){
            return false;
        }

        throw std::runtime_error("Camera poll failed");
    }

    if(pfd.revents & (POLLERR | POLLHUP | POLLNVAL)){
        throw std::runtime_error("Camera device error");
    }

    if(!(pfd.revents & POLLIN)){
        return false;
    }

    v4l2_buffer buf{};

    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

    buf.memory = V4L2_MEMORY_MMAP;

    if(xioctl(fd_, VIDIOC_DQBUF, &buf) == -1){
        if(errno == EAGAIN){
            return false;
        }

        throw std::runtime_error("VIDIOC_DQBUF failed");
    }

    if (buf.index >= buffers_.size())
    {
        throw std::runtime_error(
            "Invalid buffer index"
        );
    }

    const auto& buffer = buffers_[buf.index];

    //避免使用的帧过大
    if(buf.bytesused > buffer.length){
        throw std::runtime_error("Invalid frame size");
    }

    bool valid = !(buf.flags & V4L2_BUF_FLAG_ERROR) && buf.bytesused > 0;

    if(valid){
        const auto* data = static_cast<const uint8_t*>(buffer.start);

        //复制图像数据
        frame.assign(data, data + buf.bytesused);
    }

    //归还缓冲区
    checkIoctl(fd_, VIDIOC_QBUF, &buf, "VIDIOC_QBUF");

    return valid;
}

void V4L2Camera::cleanup() noexcept{
    if(streaming_){
        v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

        xioctl(fd_, VIDIOC_STREAMOFF, &type);

        streaming_ = false;
    }
    for(const auto& buffer : buffers_){
        munmap(buffer.start, buffer.length);
    }

    buffers_.clear();

    if(fd_ >= 0){
        close(fd_);

        fd_ = -1;
    }
}

V4L2Camera::~V4L2Camera(){
    cleanup();
}