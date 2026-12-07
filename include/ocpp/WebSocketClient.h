#pragma once

#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <boost/beast/websocket.hpp>

#include <atomic>
#include <deque>
#include <functional>
#include <string>
#include <thread>

namespace ocpp{

namespace net = boost::asio;
namespace beast = boost::beast;
namespace websocket = beast::websocket;

using tcp = net::ip::tcp;

class WebSocketClient  final {
public:
    using MessageHandler = std::function<void(const std::string&)>;

    WebSocketClient();

    ~WebSocketClient();

    WebSocketClient(const WebSocketClient&) = delete;

    WebSocketClient& operator=(const WebSocketClient&) = delete;

    //启动连接
    void start(
        const std::string& host,
        const std::string& port,
        const std::string& target
    );

    //停止通信线程
    void stop();

    //异步发送消息
    void send(std::string message);

    //查询连接状态
    bool isConnected() const noexcept;

    //注册消息接收回调
    void setMessageHandler(MessageHandler handler);

private:
    void doConnect();

    void doHandshake();

    void doRead();

    void doWrite();

    void fail(
        beast::error_code ec,
        const char* operation
    );

private:

    //核心事件调度对象,可调用ioc_.run();
    net::io_context ioc_;

    //用于将主机名和端口转换成可以建立 TCP 连接的网络端点
    tcp::resolver resolver_;

    //在 beast::tcp_stream 提供的 TCP 字节流上实现 WebSocket 协议
    websocket::stream<beast::tcp_stream> ws_;

    //保存接收到的数据,要换成字符串
    beast::flat_buffer readBuffer_;

    std::deque<std::string> writeQueue_;

    std::string host_;
    std::string port_;
    std::string target_;

    //回调函数
    MessageHandler messageHandler_;

    std::atomic<bool> connected_{false};

    std::atomic<bool> started_{false};

    std::thread ioThread_;

};

}