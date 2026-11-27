#include "HttpParser.h"

#include <algorithm>
#include <cctype>
#include <sstream>

std::string HttpParser::trim(
    const std::string& str)
{
    std::size_t start = 0;

    while(start < str.size() &&
          std::isspace(
              static_cast<unsigned char>(
                  str[start]
              )))
    {
        ++start;
    }

    std::size_t end = str.size();

    while(end > start &&
          std::isspace(
              static_cast<unsigned char>(
                  str[end - 1]
              )))
    {
        --end;
    }

    return str.substr(
        start,
        end - start
    );
}


std::string HttpParser::toLower(
    std::string str)
{
    std::transform(
        str.begin(),
        str.end(),
        str.begin(),
        [](unsigned char c)
        {
            return static_cast<char>(
                std::tolower(c)
            );
        }
    );

    return str;
}


ParseResult HttpParser::parse(
    const std::string& buffer,
    HttpRequest& request,
    std::size_t& consumed)
{
    consumed = 0;

    /*
     * 1. 找 Header 结束位置
     *
     * HTTP Header:
     *
     * GET / HTTP/1.1\r\n
     * Host: xxx\r\n
     * Content-Length: 10\r\n
     * \r\n
     */
    std::size_t headerEnd =
        buffer.find("\r\n\r\n");

    if(headerEnd == std::string::npos)
    {
        return ParseResult::Incomplete;
    }


    /*
     * 2. 找 Request Line
     */
    std::size_t requestLineEnd =
        buffer.find("\r\n");

    if(requestLineEnd ==
       std::string::npos)
    {
        return ParseResult::Incomplete;
    }

    if(requestLineEnd > headerEnd)
    {
        return ParseResult::Error;
    }


    /*
     * 3. 解析：
     *
     * GET /api/status HTTP/1.1
     */
    std::string requestLine =
        buffer.substr(
            0,
            requestLineEnd
        );

    {
        std::istringstream stream(
            requestLine
        );

        if(!(stream
             >> request.method
             >> request.path
             >> request.version))
        {
            return ParseResult::Error;
        }

        /*
         * 防止：
         *
         * GET / HTTP/1.1 xxx
         */
        std::string extra;

        if(stream >> extra)
        {
            return ParseResult::Error;
        }
    }


    /*
     * 4. 简单验证HTTP版本
     */
    if(request.version != "HTTP/1.1" &&
       request.version != "HTTP/1.0")
    {
        return ParseResult::Error;
    }


    /*
     * 5. 解析 Headers
     */
    request.headers.clear();

    std::size_t position =
        requestLineEnd + 2;

    while(position < headerEnd)
    {
        std::size_t lineEnd =
            buffer.find(
                "\r\n",
                position
            );

        if(lineEnd ==
           std::string::npos ||
           lineEnd > headerEnd)
        {
            return ParseResult::Error;
        }

        std::string line =
            buffer.substr(
                position,
                lineEnd - position
            );

        std::size_t colon =
            line.find(':');

        if(colon ==
           std::string::npos)
        {
            return ParseResult::Error;
        }

        std::string key =
            trim(
                line.substr(
                    0,
                    colon
                )
            );

        std::string value =
            trim(
                line.substr(
                    colon + 1
                )
            );

        if(key.empty())
        {
            return ParseResult::Error;
        }

        /*
         * Header名称统一转小写
         */
        key = toLower(
            std::move(key)
        );

        request.headers[
            std::move(key)
        ] = std::move(value);

        position =
            lineEnd + 2;
    }


    /*
     * 6. 获取 Content-Length
     */
    std::size_t contentLength = 0;

    auto contentLengthIt =
        request.headers.find(
            "content-length"
        );

    if(contentLengthIt !=
       request.headers.end())
    {
        try
        {
            std::size_t parsed = 0;

            unsigned long long value =
                std::stoull(
                    contentLengthIt->second,
                    &parsed
                );

            /*
             * 防止：
             *
             * Content-Length: 100abc
             */
            if(parsed !=
               contentLengthIt->second.size())
            {
                return ParseResult::Error;
            }

            contentLength =
                static_cast<std::size_t>(
                    value
                );
        }
        catch(...)
        {
            return ParseResult::Error;
        }
    }


    /*
     * 7. Body开始位置
     *
     * \r\n\r\n
     *       ↑
     *       headerEnd
     *
     * 所以 +4
     */
    std::size_t bodyStart =
        headerEnd + 4;


    /*
     * 8. 判断Body完整性
     */
    if(contentLength >
       buffer.size() - bodyStart)
    {
        return ParseResult::Incomplete;
    }


    /*
     * 9. 提取Body
     */
    request.body =
        buffer.substr(
            bodyStart,
            contentLength
        );


    /*
     * 10. Keep-Alive
     */
    if(request.version == "HTTP/1.1")
    {
        /*
         * HTTP/1.1 默认 Keep-Alive
         */
        request.keepAlive = true;
    }
    else
    {
        /*
         * HTTP/1.0 默认关闭
         */
        request.keepAlive = false;
    }

    auto connectionIt =
        request.headers.find(
            "connection"
        );

    if(connectionIt !=
       request.headers.end())
    {
        std::string value =
            toLower(
                trim(
                    connectionIt->second
                )
            );

        if(value == "close")
        {
            request.keepAlive = false;
        }
        else if(value ==
                "keep-alive")
        {
            request.keepAlive = true;
        }
    }


    /*
     * 11. 告诉Connection：
     *
     * 这个HTTP请求占用了buffer多少字节
     */
    consumed =
        bodyStart +
        contentLength;

    return ParseResult::Complete;
}

HeaderParseResult HttpParser::parseHeaders(const std::string& buffer, HttpRequest& request, std::size_t& headerBytes){
    headerBytes = 0;
    auto headerEnd = buffer.find("\r\n\r\n");

    if(headerEnd == std::string::npos){
        return HeaderParseResult::Incomplete;
    }

    auto requestLineEnd = buffer.find("\r\n");

    if(requestLineEnd == std::string::npos || requestLineEnd > headerEnd){
        return HeaderParseResult::Error;
    }

    std::string requestLine = buffer.substr(0, requestLineEnd);
    {
        std::istringstream stream(requestLine);
        if(!(stream >> request.method >> request.path >> request.version)){
            return HeaderParseResult::Error;
        }
    }

    request.headers.clear();
    std::size_t position = requestLineEnd + 2;

    while(position < headerEnd){
        auto lineEnd = buffer.find("\r\n", position);

        if(lineEnd == std::string::npos || lineEnd > headerEnd){
            return HeaderParseResult::Error;
        }

        std::string line = buffer.substr(position, lineEnd - position);
        auto colon = line.find(':');
        if(colon == std::string::npos){
            return HeaderParseResult::Error;
        }
        std::string key = toLower(trim(line.substr(0, colon)));
        std::string value = trim(line.substr(colon + 1));
        request.headers[std::move(key)] = std::move(value);

        position = lineEnd + 2;
    }
    headerBytes = headerEnd + 4;
    return HeaderParseResult::Complete;
}