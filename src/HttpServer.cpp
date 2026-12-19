#include "HttpServer.h"
#include "Epoll.h"
#include "Connection.h"
#include "ConnectionManager.h"
#include "LegacyApi.h"

#include <iostream>
#include <iomanip>
#include <locale>
#include <utility>
#include <errno.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/sendfile.h>

#include <fstream>
#include <sstream>

static constexpr std::size_t MAX_UPLOAD_SIZE = 1024ULL * 1024ULL * 1024ULL;

static HttpResponse serveStaticFile(const std::string& path, const std::string& contentType){
    HttpResponse response;
    
    std::ifstream file(path, std::ios::binary);

    if(!file.is_open()){
        response.statusCode = 404;
        response.contentType = "text/plain";
        response.body = "File Not Found";
        return response;
    }

    std::ostringstream buffer;
    buffer << file.rdbuf();

    if(file.bad() || buffer.bad()){
        response.statusCode = 500;
        response.contentType = "text/plain";
        response.body = "File Read Error";
        return response;
    }

    response.statusCode = 200;
    response.contentType = contentType;
    response.body = buffer.str();

    return response;
}

//辅助函数，将DeviceState转换为字符串
static const char* deviceStateName(
    charger::DeviceState state)
{
    switch (state) {
        case charger::DeviceState::Idle:
            return "idle";

        case charger::DeviceState::Running:
            return "running";

        case charger::DeviceState::Fault:
            return "fault";
    }

    return "unknown";
}


//辅助函数 转为json
static std::string snapshotToJson(
    const charger::ChargeSnapshot& snapshot)
{
    const auto& data = snapshot.telemetry;

    std::ostringstream json;

    json.imbue(std::locale::classic());

    json << std::fixed << std::setprecision(3);

    json << "{"

         << "\"state\":\""
         << charger::chargeStateName(snapshot.state)
         << "\","

         << "\"device_state\":\""
         << deviceStateName(data.state)
         << "\","

         << "\"voltage\":"
         << data.voltage << ","

         << "\"current\":"
         << data.current << ","

         << "\"temperature\":"
         << data.temperature << ","

         << "\"power\":"
         << data.power << ","

         << "\"energy_wh\":"
         << data.energyWh << ","

         << "\"duration_seconds\":"
         << data.durationSeconds

         << "\"online\":"
         << (data.online ? "true" : "false")
         << ","

         << "\"fault_code\":"
         << data.faultCode << ","

         << "\"control_request\":"
         << data.controlRequest

         << "}";

    return json.str();
}


//将业务结果转换为http响应
static HttpResponse chargeResultToResponse(charger::ChargeResult result){
    HttpResponse response;

    response.contentType = "application/json";

    switch(result) {
        case charger::ChargeResult::Success:

            response.statusCode = 200;
            response.body =
                R"({"result":"ok"})";
            break;

        case charger::ChargeResult::InvalidState:

            response.statusCode = 409;
            response.body =
                R"({"error":"invalid charge state"})";
            break;

        case charger::ChargeResult::DeviceFailure:

            response.statusCode = 500;
            response.body =
                R"({"error":"device failure"})";
            break;
    }

    return response;
}


//辅助函数判断是否有上传请求
bool isUploadRequest(const HttpRequest& request){
    return request.method == "POST" && request.path.rfind("/upload?name=", 0) == 0;
}
//提取文件名
std::string getUploadFilename(const HttpRequest& request){
    return request.path.substr(std::string("/upload?name=").size());
}
//防止路径穿越
bool isSafeFilename(const std::string& filename){
    if(filename.empty()){
        return false;
    }
    if(filename.find("..") != std::string::npos){
        return false;
    }
    if(filename.find('/') != std::string::npos){
        return false;
    }
    if(filename.find('\\') != std::string::npos){
        return false;
    }
    return true;
}

//获得content-length
bool getContentLength(const HttpRequest& request, std::size_t& length){
    auto it = request.headers.find("content-length");

    if(it == request.headers.end()){
        return false;
    }
    try{
        std::size_t parsed = 0;
        //stoull 是 "string to unsigned long long" 的缩写,parsed是解析了多少个函数
        unsigned long long value = std::stoull(it->second, &parsed);
        if(parsed != it->second.size()){
            return false;
        }
        length = static_cast<std::size_t>(value);
        return true;
    }catch(...){
        return false;
    }
}

void HttpServer::closeConnection(int fd){
    epoll_.remove(fd);
    connections_.remove(fd);
}

//通过worker线程池，处理请求request，
void HttpServer::submitRequest(Connection& connection, HttpRequest request){
    ConnectionToken token{
        connection.fd(), connection.generation()
    };
    bool submitted = threadPool_.submit([this, token, request = std::move(request)]() mutable{
        HttpResponse response = processRequest(request);
        response.close = !request.keepAlive;

        Completion completion{token, std::move(response)};
        completionQueue_.push(std::move(completion));
        notifyCompletion();
    });
    if(!submitted){
        // 后面再做503
        HttpResponse response;

        response.statusCode = 503;
        response.body = R"({"error":"service unavailable"})";
        Completion completion{
            token, std::move(response)
        };
        completionQueue_.push(std::move(completion));
        notifyCompletion();
    }
}

HttpServer::~HttpServer(){
    if(completionEventFd_ >= 0){
        ::close(completionEventFd_);
        completionEventFd_ = -1;
    }
    if (ocppService_) {
    ocppService_->stop();
}
}

//将HttpResponse转换为HTTP响应字符串
std::string HttpServer::buildHttpResponse(const HttpResponse& response){
    std::string statusText;

    switch(response.statusCode){
        case 200:
            statusText = "OK";
            break;
        case 400:
            statusText = "Bad Request";
            break;

        case 404:
            statusText = "Not Found";
            break;

        case 409:
            statusText = "Conflict";
            break;

        case 500:
            statusText =
                "Internal Server Error";
            break;

        case 503:
            statusText =
                "Service Unavailable";
            break;

        default:
            statusText = "Unknown";
            break;
    }
    std::string result;
    result += "HTTP/1.1 " + std::to_string(response.statusCode) + " " + statusText + "\r\n";
    result += "Content-Type: " + response.contentType + "\r\n";
    result += "Content-Length: " + std::to_string(response.body.size()) + "\r\n";

    if(response.close){
        result += "Connection: close\r\n";
    }else{
        result += "Connection: keep-alive\r\n";
    }

    for(const auto& [key, value] : response.headers){
        result += key + ": " + value + "\r\n";
    }

    result += "\r\n";

    result += response.body;

    return result;
}

void HttpServer::handleCompletion(Completion completion){
    int fd = completion.connection.fd;
    Connection* connection = connections_.get(fd);
    if(connection == nullptr){
        return;
    }
    if(connection->generation() != completion.connection.generation){
        return;
    }

    if(!completion.response.fileResponse){
        std::string data = buildHttpResponse(completion.response);
        connection->appendSendData(std::move(data)); 
    }
    else{
        if(!connection->startFileSend(completion.response.filePath)){
            HttpResponse error;

            error.statusCode = 404;
            error.contentType = "text/plain";
            error.body = "File Not Found";

            std::string data = buildHttpResponse(error);
            connection->appendSendData(std::move(data));
        }
        else{
            connection->appendSendData(buileFileResponseHeader(connection->pendingFileSize(), completion.response.close));
        }
    }
    connection->setCloseAfterWrite(completion.response.close);

    epoll_.modify(fd, EPOLLOUT | EPOLLRDHUP | EPOLLONESHOT);
}

void HttpServer::handleCompletions(){
    std::uint64_t value;
    while(true){
        ssize_t n = ::read(completionEventFd_, &value, sizeof(value));
        if(n == sizeof(value)){
            break;
        }
        if(n < 0 && errno == EINTR){
            continue;
        }
        if(n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)){
            break;
        }
        break;
    }
    Completion completion;

    while(completionQueue_.tryPop(completion)){
        handleCompletion(std::move(completion));
    }
}

//处理文本，发送send
void HttpServer::handleClientWrite(int fd){
    Connection* connection = connections_.get(fd);
    if(connection == nullptr){
        return;
    }

    while(connection->hasPendingData()){
        ssize_t n = ::send(fd, connection->pendingData(), connection->pendingSize(), MSG_NOSIGNAL);

        if(n > 0){
            connection->consumeSent(static_cast<std::size_t>(n));
            continue;
        }
        if(n < 0 && errno == EINTR){
            continue;
        }
        //等下一次epollout
        if(n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)){
            epoll_.modify(fd, EPOLLOUT | EPOLLRDHUP | EPOLLONESHOT);
            return;
        }

        closeConnection(fd);
        return;
    }

    while (connection->hasPendingFile()){
        FileSendState& file = connection->fileSendState();

        ssize_t n = ::sendfile(fd, file.fd, &file.offset, file.remaining);

        if(n > 0){
            file.remaining -= static_cast<std::size_t>(n);
            continue;
        }
        if(n < 0 && errno ==EINTR){
            continue;
        }
        if(n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)){
            epoll_.modify(fd, EPOLLOUT | EPOLLRDHUP | EPOLLONESHOT);
            return;
        }

        connection->finishFileSend();
        closeConnection(fd);
        return;
    }
    
    if(!connection->hasPendingFile()){
        connection->finishFileSend();
    }

    if(connection->closeAfterWrite()){
        closeConnection(fd);
        return;
    }

    /*
    * 上一次recv可能已经把下一个HTTP请求
    * 收进用户空间了。
    */
    if(!connection->recvBuffer().empty()){
        processBufferedRequest(*connection);
        return;
    }

    //keepalive
    epoll_.modify(fd, EPOLLIN | EPOLLRDHUP | EPOLLONESHOT);
}

void HttpServer::processBufferedRequest(Connection& connection){
    HttpRequest headerRequest;
    std::size_t headerBytes = 0;

    HeaderParseResult headerResult = parser_.parseHeaders(connection.recvBuffer(), headerRequest, headerBytes);
    if(headerResult == HeaderParseResult::Incomplete){
        epoll_.modify(connection.fd(), EPOLLIN | EPOLLRDHUP | EPOLLONESHOT);
        return;
    }
    if(headerResult == HeaderParseResult::Error){
        closeConnection(connection.fd());
        return;
    }
    if(isUploadRequest(headerRequest)){
        startUploadRequest(connection, headerRequest, headerBytes);
        return;
    }

    HttpRequest request;
    std::size_t consumed = 0;

    ParseResult result = parser_.parse(connection.recvBuffer(), request, consumed);

    if(result == ParseResult::Incomplete){
        epoll_.modify(connection.fd(), EPOLLIN | EPOLLRDHUP | EPOLLONESHOT);
        return;
    }
    if(result == ParseResult::Error){
        closeConnection(connection.fd());
        return;
    }

    connection.consume(consumed);

    submitRequest(
        connection,
        std::move(request)
    );
}

std::string HttpServer::buileFileResponseHeader(std::size_t fileSize, bool close){
    std::string result;

    result += "HTTP/1.1 200 OK\r\n";
    result += "Content-Type: ""application/octet-stream\r\n";
    result += "Content-Length: " + std::to_string(fileSize) + "\r\n";

    if(close){
        result += "Connection: close\r\n";
    }else{
        result += "Connection: keep-alive\r\n";
    }

    result += "\r\n";
    return result;
}

HttpServer::HttpServer(std::uint16_t port):port_(port),listenSocket_(), epoll_(64), threadPool_(4){
    //unique_ptr表示httpserver拥有chargeDevice_的所有权

    transactionStore_ = std::make_unique<ocpp::TransactionStore>("data/charging.db");

    auto device = std::make_unique<charger::ModbusDevice>("/dev/ttyACM0", transactionStore_->loadEnergy());

    chargeController_ = std::make_unique<charger::ChargeController>(std::move(device));

    ocppService_ =
    std::make_unique<ocpp::OcppService>(
        *chargeController_,
        *transactionStore_
    );
}

bool HttpServer::start(){
    if(!listenSocket_.create()){
        return false;
    }
    if(!listenSocket_.bind(port_)){
        return false;
    }
    if(!listenSocket_.listen(128)){
        return false;
    }
    if(!epoll_.add(listenSocket_.fd(),EPOLLIN)){
        return false;
    }
    completionEventFd_ = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if(completionEventFd_ < 0){
        return false;
    }
    if(!epoll_.add(completionEventFd_, EPOLLIN)){
        return false;
    }
    threadPool_.start();

    try {
        ocppService_->start(
            "127.0.0.1",
            "9000",
            "/CP-001"
        );

    } catch (const std::exception& e) {

        std::cerr
            << "[OCPP] Start failed: "
            << e.what()
            << std::endl;
    }

    return true;
}

void HttpServer::run(){
    while(true){
        int ready = epoll_.wait(-1);

        if(ready < 0){
            if(errno == EINTR){
                continue;
            }
            break;
        }
        for(std::size_t i = 0; i < ready; ++i){
            const auto event = epoll_.eventAt(i);
            int fd = event.data.fd;
            if(fd == listenSocket_.fd()){
                acceptClient();
            }else if(fd == completionEventFd_){
                handleCompletions();
            }else{
                handleClientEvent(fd, event.events);
            }
        }
    }
}

void HttpServer::acceptClient(){
    while(true){
        Socket client = listenSocket_.accept();
        if(!client.valid()){
            if(errno == EINTR){
                continue;
            }
            if(errno == EAGAIN || errno == EWOULDBLOCK){
                break;
            }
            break;
        }

        int fd = client.fd();

        if(!epoll_.add(fd, EPOLLIN | EPOLLRDHUP | EPOLLONESHOT)){
            continue;
        }
        connections_.add(std::move(client));
    }
}

//事件处理
void HttpServer::handleClientEvent(int clientFd, std::uint32_t events){
    Connection* connection = connections_.get(clientFd);
    if(connection == nullptr){
        return;
    }

    if(events & (EPOLLERR | EPOLLHUP)){
        closeConnection(clientFd);
        return;
    }

    if(events & EPOLLIN){
        if(!connection->readData()){
            closeConnection(clientFd);
            return;
        }

        if(connection->state() == ConnectionState::Uploading){
            handleUploadData(*connection);
            return;
        }

        processBufferedRequest(*connection);
        return;
    }
    /*HttpParser*/
    if(events & EPOLLOUT){
        handleClientWrite(clientFd);
        return;
    }
}

//通过write写eventfd，唤醒epoll，触发事件
void HttpServer::notifyCompletion()
{
    std::uint64_t value = 1;

    ssize_t n =
        ::write(
            completionEventFd_,
            &value,
            sizeof(value)
        );

    if(n < 0 &&
       errno != EAGAIN)
    {
        // log
    }
}

void HttpServer::startUploadRequest(Connection& connection, const HttpRequest& request, std::size_t headerBytes){
    std::size_t contentLength = 0;
    if(!getContentLength(request, contentLength)){
        closeConnection(connection.fd());
        return;
    }
    if(contentLength > MAX_UPLOAD_SIZE){
        closeConnection(connection.fd());
        return;
    }
    std::string filename = getUploadFilename(request);

    if(!isSafeFilename(filename)){
        closeConnection(connection.fd());
        return;
    }

    std::string path = "storage/" + filename;

    connection.consume(headerBytes);
    if(!connection.startUpload(path, contentLength)){
        closeConnection(connection.fd());
        return;
    }

    /*
     * recvBuffer里面可能已经存在
     * Header后面跟着的一部分Body。
     */
    handleUploadData(connection);
}

//知道上传成功
void HttpServer::completeUpload(
    Connection& connection)
{
    HttpResponse response;

    response.contentType =
        "application/json";

    if(connection.finishUpload())
    {
        response.statusCode = 200;
        response.body =
            R"({"message":"upload complete"})";
    }
    else
    {
        response.statusCode = 500;
        response.body =
            R"({"error":"upload finalize failed"})";
    }

    response.close =
        connection.closeAfterWrite();

    connection.appendSendData(
        buildHttpResponse(response)
    );

    connection.setState(
        ConnectionState::Writing
    );

    epoll_.modify(
        connection.fd(),
        EPOLLOUT |
        EPOLLRDHUP |
        EPOLLONESHOT
    );
}

//将recv写入文件
bool HttpServer::processUploadBuffer(Connection& connection){
    UploadState& upload = connection.uploadState();
    const std::string& buffer = connection.recvBuffer();

    if(buffer.empty()){
        return true;
    }
    std::size_t remainng = upload.expectedBytes - upload.receivedBytes;

    std::size_t bytesToWrite = std::min(remainng, buffer.size());

    std::size_t offset = 0;

    while(offset < bytesToWrite){
        ssize_t n = ::write(upload.fileFd, buffer.data() + offset, bytesToWrite - offset);
        if(n > 0){
            offset += static_cast<std::size_t>(n);

            continue;
        }
        if(n < 0 && errno == EINTR){
            continue;
        }
        return false;
    }

    upload.receivedBytes += bytesToWrite;

    connection.consume(bytesToWrite);

    return true;
}

void HttpServer::handleUploadData(Connection& connection){
    if(!processUploadBuffer(connection)){
        connection.abortUpload();
        closeConnection(connection.fd());
        return;
    }

    UploadState& upload = connection.uploadState();

    if(upload.receivedBytes == upload.expectedBytes){
        completeUpload(connection);
        return;
    }

    epoll_.modify(connection.fd(), EPOLLIN | EPOLLRDHUP | EPOLLONESHOT);
}

HttpResponse HttpServer::processRequest(
    const HttpRequest& request)
{
    //新增静态资源路由
    if(request.method == "GET"){
        if(request.path == "/"){
            return serveStaticFile("web/index.html", "text/html; charset=utf-8");
        }

        if (request.path == "/style.css") {
            return serveStaticFile(
                "web/style.css",
                "text/css; charset=utf-8"
            );
        }

        if(request.path == "/app.js"){
            return serveStaticFile("web/app.js", "application/javascript; charset=utf-8");
        }
    }

    HttpResponse response;
    response.contentType =
        "application/json";

    if(request.method == "GET" &&
       request.path == "/api/test")
    {
        response.statusCode = 200;
        response.body =
            R"({"message":"V3 worker ok"})";

        return response;
    }

    if(request.method == "GET" &&
       request.path == "/api/status")
    {
        char json[512];

        if(get_system_status(
            json,
            sizeof(json)) == 0)
        {
            response.statusCode = 200;
            response.body = json;
        }
        else
        {
            response.statusCode = 500;
            response.body =
                R"({"error":"status failed"})";
        }

        return response;
    }
    if(request.method == "GET" &&
       request.path == "/api/system")
    {
        char json[512];

        if(get_system_json(
            json,
            sizeof(json)) == 0)
        {
            response.statusCode = 200;
            response.body = json;
        }
        else
        {
            response.statusCode = 500;
            response.body =
                R"({"error":"monitor failed"})";
        }

        return response;
    }
    if(request.method == "GET" &&
       request.path ==
       "/api/device/status")
    {
        char json[512];

        device_get_status_json(
            json,
            sizeof(json)
        );

        response.statusCode = 200;
        response.body = json;

        return response;
    }
    if(request.method == "POST" &&
       request.path ==
       "/api/device/start")
    {
        int ret = device_start();

        response.statusCode =
            ret == 0 ? 200 : 500;

        response.body =
            ret == 0
            ? R"({"result":"ok"})"
            : R"({"error":"start failed"})";

        return response;
    }
    if(request.method == "POST" &&
       request.path ==
       "/api/device/stop")
    {
        int ret = device_stop();

        response.statusCode =
            ret == 0 ? 200 : 500;

        response.body =
            ret == 0
            ? R"({"result":"ok"})"
            : R"({"error":"stop failed"})";

        return response;
    }
    if(request.method == "GET" &&
       request.path == "/api/files")
    {
        char json[4096];

        if(storage_get_file_list_json(
            json,
            sizeof(json)) == 0)
        {
            response.statusCode = 200;
            response.body = json;
        }
        else
        {
            response.statusCode = 500;
            response.body =
                R"({"error":"list failed"})";
        }

        return response;
    }
    
    if (request.method == "GET" &&
        request.path == "/api/charger/status")
    {
        response.statusCode = 200;

        response.contentType = "application/json";

        response.body = snapshotToJson(
            chargeController_->snapshot()
        );

        return response;
    }

    const std::string startPrefix =
        "/api/charger/start?idTag=";

    if (request.method == "POST" &&
        request.path.rfind(startPrefix, 0) == 0)
    {
        std::string idTag =
            request.path.substr(startPrefix.size());

        bool valid =
            !idTag.empty() &&
            idTag.size() <= 20 &&
            idTag.find_first_not_of(
                "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                "abcdefghijklmnopqrstuvwxyz"
                "0123456789_-"
            ) == std::string::npos;

        bool accepted =
            valid && ocppService_->requestStart(idTag);

        response.statusCode = !valid
            ? 400
            : accepted ? 202 : 409;

        response.contentType = "application/json";

        response.body = ocpp::Json({
            {"accepted", accepted}
        }).dump();

        return response;
    }

    if (request.method == "POST" &&
        request.path == "/api/charger/stop")
    {
        bool accepted =
            ocppService_->requestStop();

        response.statusCode =
            accepted ? 202 : 409;

        response.contentType =
            "application/json";

        response.body = ocpp::Json({
            {"accepted", accepted}
        }).dump();

        return response;
    }

    if (request.method == "GET" &&
        request.path == "/api/ocpp/status")
    {
        ocpp::Json data = {

            {"connected",
                ocppService_->isConnected()},

            {"registration",
                ocpp::registrationStateName(
                    ocppService_->registrationState()
                )},

            {"heartbeat_interval",
                ocppService_->heartbeatInterval()},

            {"protocol", "ocpp1.6"},

            {"charge_point_id", "CP-001"}
        };

        response.statusCode = 200;

        response.contentType = "application/json";

        response.body = data.dump();

        return response;
    }

    if (request.method == "GET" &&
        request.path == "/api/charger/transaction"){
        response.statusCode = 200;

        response.contentType = "application/json";

        response.body =
            ocppService_->transactionStatus().dump();

        return response;
    }
    if (request.method == "GET" && request.path == "/api/charger/history"){
        try {
            response.statusCode = 200;
            response.body =
                transactionStore_->history().dump();
        } catch (const std::exception&) {
            response.statusCode = 500;
            response.body =
                R"({"error":"History query failed"})";
        }

        return response;
    }

    response.statusCode = 404;
    response.contentType = "application/json";
    response.body =
        R"({"error":"not found"})";

    return response;
}