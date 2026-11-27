#ifndef EDGEHUB_HTTP_REQUEST_H
#define EDGEHUB_HTTP_REQUEST_H

#include <string>
#include <unordered_map>

struct HttpRequest{
    std::string method;
    std::string path;
    std::string version;
    std::unordered_map<std::string, std::string> headers;
    std::string body;
    bool keepAlive{false};
};

#endif