#include "ocpp/WebSocketClient.h"

#include <chrono>
#include <iostream>
#include <utility>

namespace ocpp{

//resolver 和 WebSocket stream 都绑定到同一个 io_context
WebSocketClient::WebSocketClient() : resolver_(ioc_), ws_(ioc_){

}

WebSocketClient::~WebSocketClient(){
    stop();
}

//注册消息处理函数
void WebSocketClient::setMessageHandler(MessageHandler handler){
    messageHandler_ = std::move(handler);
}

//启动WebSocket客户端
void WebSocketClient::start(const std::string& host, const std::string& port, const std::string& target){
    //防止一个对象重复启动,原子地将变量设置为 true，并返回修改之前的值
    if(started_.exchange(true)){
        return;
    }

    host_ = host;
    port_ = port;
    target_ = target;

    doConnect();

    ioThread_ = std::thread([this](){
        try{
            ioc_.run();
        }catch(const std::exception& e){
            std::cerr
                << "[WebSocket]"
                << e.what()
                << std::endl;
        }

        connected_.store(false);
    });
}

void WebSocketClient::doConnect(){
    resolver_.async_resolve(
        host_,
        port_,
        [this](beast::error_code ec, tcp::resolver::results_type results){
                if(ec){
                    fail(ec, "resolve");
                    return;
                }
                beast::get_lowest_layer(ws_).expires_after(std::chrono::seconds(10));
                beast::get_lowest_layer(ws_).async_connect(results, [this](beast::error_code ec, const tcp::endpoint&){
                    if(ec){
                        fail(ec, "connect");
                        return;
                    }

                    doHandshake();
                });
        
    });
}

//建立websocket握手
void WebSocketClient::doHandshake(){
    beast::get_lowest_layer(ws_).expires_never();

    ws_.set_option(websocket::stream_base::timeout::suggested(beast::role_type::client));

    //decorator用于在 WebSocket 握手时修改 HTTP 请求头
    ws_.set_option(websocket::stream_base::decorator(
        [](websocket::request_type& request){
            request.set(
                beast::http::field::user_agent,
                "EdgeHub_OCPP-Client"
            );

            request.set(
                beast::http::field::sec_websocket_protocol, "ocpp1.6"
            );
        }
    ));

    //限制单条接收消息的最大大小为 1 MiB，避免接收无限大的消息消耗开发板内存
    ws_.read_message_max(1024 * 1024);

    ws_.async_handshake(
        host_ + ":" + port_,
        target_,

        [this](beast::error_code ec){
            if(ec){
                fail(ec, "handshake");
                return;
            }

            //设置之后发送的 WebSocket 消息使用文本帧
            ws_.text(true);

            connected_.store(true);

            std::cout << "[WebSocket] Connected" << std::endl;

            doRead();
        }
    );
}

//异步消息读取
void WebSocketClient::doRead(){
    ws_.async_read(
        readBuffer_,

        [this](beast::error_code ec, std::size_t bytesTransferred){
            if(ec){
                fail(ec, "read");
                return;
            }

            (void)bytesTransferred;

            std::string message = beast::buffers_to_string(readBuffer_.data());

            readBuffer_.consume(readBuffer_.size());

            if(messageHandler_){
                try{
                    messageHandler_(message);

                }catch(const std::exception& e){
                    std::cerr << "[MessageHandler]" << e.what() << std::endl;
                }
            }

            doRead();
        }
    );
}


//还没有学习清楚
void WebSocketClient::send(
    std::string message)
{
    net::post(

        ioc_,

        [this, message = std::move(message)]() mutable
        {
            if (!connected_.load()) {

                std::cerr
                    << "[WebSocket] Not connected"
                    << std::endl;

                return;
            }

            // 限制发送队列长度
            if (writeQueue_.size() >= 256) {

                std::cerr
                    << "[WebSocket] Queue full"
                    << std::endl;

                return;
            }

            bool writing =
                !writeQueue_.empty();

            writeQueue_.push_back(
                std::move(message)
            );

            if (!writing) {
                doWrite();
            }
        }
    );
}

void WebSocketClient::doWrite()
{
    ws_.async_write(

        net::buffer(
            writeQueue_.front()
        ),

        [this](
            beast::error_code ec,
            std::size_t bytesTransferred)
        {
            if (ec) {
                fail(ec, "write");
                return;
            }

            (void)bytesTransferred;

            writeQueue_.pop_front();

            if (connected_.load() &&
                !writeQueue_.empty()) {

                doWrite();
            }
        }
    );
}

void WebSocketClient::fail(
    beast::error_code ec,
    const char* operation)
{
    connected_.store(false);

    std::cerr
        << "[WebSocket] "
        << operation
        << ": "
        << ec.message()
        << std::endl;

    resolver_.cancel();

    beast::error_code ignored;

    beast::get_lowest_layer(ws_)
        .socket()
        .close(ignored);
}

void WebSocketClient::stop()
{
    connected_.store(false);

    ioc_.stop();

    if (ioThread_.joinable()) {
        ioThread_.join();
    }

    resolver_.cancel();

    beast::error_code ec;

    beast::get_lowest_layer(ws_)
        .socket()
        .close(ec);
}

bool WebSocketClient::isConnected() const noexcept
{
    return connected_.load();
}

} // namespace ocpp
