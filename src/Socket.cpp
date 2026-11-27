#include "Socket.h"
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>

Socket::Socket() : fd_(-1) {}
Socket::Socket(int fd) : fd_(fd) {}
Socket::~Socket(){
    if(fd_ >= 0){
        ::close(fd_);
    }
}

//SOCK_CLOEXE 的意思是close-on-exec，当以后fork，exec启动其他程序，fd可能被新程序继承，设置这个可以默认关闭

bool Socket::create(){
    fd_ = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    return fd_ >= 0;
}

bool Socket::bind(std::uint16_t port){
    if(fd_ < 0){
        return false;
    }

    int reuse = 1;

    if(::setsockopt(fd_, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0){
        return false;
    }

    sockaddr_in addr{};

    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    return ::bind(fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0;
}

bool Socket::listen(int backlog){
    if(fd_ < 0){
        return false;
    }

    return ::listen(fd_, backlog) == 0;
}

Socket Socket::accept() const {
    int clientFd = ::accept4(fd_, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC);
    return Socket(clientFd);
}

bool Socket::valid() const{
    return fd_ >= 0;
}

int Socket::release(){
    int fd = fd_;
    fd_ = -1;
    return fd;
}

Socket::Socket(Socket&& other) noexcept : fd_(other.fd_){
    other.fd_ = -1;
}
Socket& Socket::operator=(Socket&& other) noexcept{
    if(this != &other){
        if(fd_ >= 0){
            ::close(fd_);
        }
        fd_ = other.fd_;
        other.fd_ = -1;
    }
    return *this;
}

int Socket::fd() const{
    return fd_;
}

bool Socket::setNonBlocking(){
    if(fd_  < 0){
        return false;
    }

    int flags = ::fcntl(fd_, F_GETFL, 0);

    if(flags < 0){
        return false;
    }

    return ::fcntl(fd_, F_SETFL, flags | O_NONBLOCK) == 0;
}