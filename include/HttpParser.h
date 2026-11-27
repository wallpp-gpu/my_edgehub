#ifndef EDGEHUB_HTTP_PARSER_H
#define EDGEHUB_HTTP_PARSER_H

#include <cstddef>
#include <string>

#include "HttpRequest.h"

//一个状态机

enum class ParseResult{
    Complete,       //得到完整httprequest
    Incomplete,     //数据没收完整
    Error           //http格式错误
};

enum class HeaderParseResult{
    Complete,
    Incomplete,
    Error
};

class HttpParser{
public:
    ParseResult parse(const std::string& buffer, HttpRequest& request, std::size_t& consumed);

    HeaderParseResult parseHeaders(const std::string& buffer, HttpRequest& request, std::size_t& headerBytes);

    private:
    static std::string trim(const std::string& str);
    static std::string toLower(std::string str);
};

#endif

/*Incomplete
→ 数据没收完整
→ 不关闭
→ 等下一次EPOLLIN

Complete
→ 得到完整HttpRequest
→ Router

Error
→ HTTP格式错误
→ 400*/