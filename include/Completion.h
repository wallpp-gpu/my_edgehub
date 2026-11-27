#ifndef EDGEHUB_COMPLETION_H
#define EDGEHUB_COMPLETION_H

#include <HttpResponse.h>
#include <cstdint>

struct ConnectionToken{
    int fd{-1};
    std::uint64_t generation{0};
};

struct Completion{
    ConnectionToken connection;
    HttpResponse response;
};

#endif