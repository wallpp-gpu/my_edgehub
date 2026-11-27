#ifndef EDGEHUB_CONNECTION_MANAGER_H
#define EDGEHUB_CONNECTION_MANAGER_H

#include <memory>
#include <unordered_map>
#include "Connection.h"

class ConnectionManager{
public:
    Connection* add(Socket socket);
    Connection* get(int fd);

    std::size_t size() const;
    void remove(int fd);
private:
    std::unordered_map<int, std::unique_ptr<Connection>> connections_;
    std::uint64_t nextGeneration_{1};
};

#endif