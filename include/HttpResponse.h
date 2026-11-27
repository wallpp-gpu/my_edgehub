#ifndef EDGEHUB_HTTP_RESPONSE_H
#define EDGEHUB_HTTP_RESPONSE_H

#include <string>
#include <unordered_map>

struct HttpResponse{
    int statusCode{200};

    std::string contentType{
        "application/json"
    };

    std::unordered_map<std::string, std::string> headers;

    std::string body;

    bool fileResponse{false};

    std::string filePath;

    bool close{false};
};

#endif