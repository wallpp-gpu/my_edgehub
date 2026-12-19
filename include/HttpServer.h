#ifndef EDGEHUB_HTTP_SERVER_H
#define EDGEHUB_HTTP_SERVER_H

#include "Epoll.h"
#include "Socket.h"
#include "ConnectionManager.h"
#include "HttpParser.h"
#include "ThreadPool.h"
#include "CompletionQueue.h"
#include "charger/ChargeController.h"
#include "ocpp/TransactionStore.h"
#include "charger/SimDevice.h"
#include "charger/IChargeDevice.h"
#include "charger/ModbusDevice.h"
#include "ocpp/OcppService.h"

#include <sys/eventfd.h>
#include <memory>
#include <cstdint>

class HttpServer{
public:
    explicit HttpServer(std::uint16_t port);
    ~HttpServer();

    HttpServer(const HttpServer&) = delete;
    HttpServer& operator=(const HttpServer&) = delete;

    bool start();
    void run();
    void closeConnection(int fd);
    void submitRequest(Connection& connection, HttpRequest request);
    void handleCompletion(Completion completion);
    void handleCompletions();

    std::string buildHttpResponse(const HttpResponse& response);

    void handleClientWrite(int fd);

    void processBufferedRequest(Connection& connection);

    std::string buileFileResponseHeader(std::size_t fileSize, bool close);

    void startUploadRequest(Connection& connection, const HttpRequest& request, std::size_t headerBytes);

    bool processUploadBuffer(Connection& connection);
    void completeUpload(Connection& connection);
    void handleUploadData(Connection& connection);

    //router路由
    HttpResponse processRequest(const HttpRequest& request);

private:
    void acceptClient();
    void handleClientEvent(int clientFd, std::uint32_t events);
    void notifyCompletion();

private:
    std::uint16_t port_;
    Socket listenSocket_;
    Epoll epoll_;

    int completionEventFd_{-1};

    ConnectionManager connections_;
    HttpParser parser_;
    ThreadPool threadPool_;

    CompletionQueue completionQueue_;

    std::unique_ptr<ocpp::TransactionStore> transactionStore_;

    std::unique_ptr<charger::ChargeController> chargeController_;
    
    std::unique_ptr<ocpp::OcppService> ocppService_;
};

#endif