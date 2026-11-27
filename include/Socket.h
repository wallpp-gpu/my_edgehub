#ifndef EDGEHUB_SOCKET_H
#define EDGEHUB_SOCKET_H

#include <cstdint>

class Socket{
public:
    Socket();

    explicit Socket(int fd);

    ~Socket();

    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;

    Socket(Socket&& other) noexcept;
    Socket& operator=(Socket&& other) noexcept;

    bool create();

    bool bind(std::uint16_t port);

    bool listen(int backing = 128);

    Socket accept() const;

    bool setNonBlocking();

    int fd() const;

    int release();

    bool valid() const;

private:
    int fd_;

};

#endif