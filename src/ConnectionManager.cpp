#include "ConnectionManager.h"

#include <unordered_map>
#include <sys/socket.h>

Connection* ConnectionManager::add(Socket socket){
    int fd = socket.fd();

    auto connection = std::make_unique<Connection>(std::move(socket), nextGeneration_++);

    Connection* ptr = connection.get();

    connections_.emplace(fd, std::move(connection));

    return ptr;
}

Connection* ConnectionManager::get(int fd){
    auto it = connections_.find(fd);

    if(it == connections_.end()){
        return nullptr;
    }

    return it->second.get();
}

void ConnectionManager::remove(int fd){
    connections_.erase(fd);
}

std::size_t ConnectionManager::size() const {
    return connections_.size();
}