#ifndef EDGEHUB_EPOLL_H
#define EDGEHUB_EPOLL_H

#include <cstdint>
#include <vector>
#include <sys/epoll.h>

class Epoll{
public:
    explicit Epoll(int maxEvents = 64);
    ~Epoll();

    Epoll(const Epoll&) = delete;
    Epoll& operator=(const Epoll&) = delete;

    bool valid() const;

    bool add(int fd, std::uint32_t events);

    bool modify(int fd, std::uint32_t events);

    bool remove(int fd);

    int wait(int timeout = -1);

    const epoll_event& eventAt(std::size_t index) const;

private:
    int epollFd_;
    std::vector<epoll_event> events_;
};

#endif