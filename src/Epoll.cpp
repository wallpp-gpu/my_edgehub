#include <sys/epoll.h>
#include "Epoll.h"
#include <unistd.h>

Epoll::Epoll(int maxEvents) : epollFd_(::epoll_create1(EPOLL_CLOEXEC)), events_(maxEvents){}

Epoll :: ~Epoll(){
    if(epollFd_ >= 0){
        ::close(epollFd_);
    }
}

bool Epoll::add(int fd, std::uint32_t events){
    epoll_event event{};

    event.events = events;
    event.data.fd = fd;
    
    return ::epoll_ctl(epollFd_, EPOLL_CTL_ADD, fd, &event) == 0;
}

bool Epoll::modify(int fd, std::uint32_t events){
    epoll_event event{};

    event.events = events;
    event.data.fd = fd;
    
    return ::epoll_ctl(epollFd_, EPOLL_CTL_MOD, fd, &event) == 0;
}

bool Epoll::remove(int fd){
    return ::epoll_ctl(epollFd_, EPOLL_CTL_DEL, fd, nullptr) == 0;
}

int Epoll::wait(int timeout){
    return :: epoll_wait(epollFd_,events_.data(), static_cast<int>(events_.size()), timeout);

}

//获取事件
const epoll_event& Epoll::eventAt(std::size_t index) const{
    return events_[index];
}

bool Epoll::valid() const{
    return epollFd_ >= 0;
}