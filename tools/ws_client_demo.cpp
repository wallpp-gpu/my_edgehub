#include "ocpp/WebSocketClient.h"

#include <chrono>
#include <iostream>
#include <thread>
#include <string>

int main()
{
    ocpp::WebSocketClient client;

    client.setMessageHandler(

        [](const std::string& message)
        {
            std::cout
                << "[RX] "
                << message
                << std::endl;
        }
    );

    client.start(
        "127.0.0.1",
        "9000",
        "/CP-001"
    );

    auto deadline =
        std::chrono::steady_clock::now()
        + std::chrono::seconds(12);

    while (!client.isConnected()) {

        if (std::chrono::steady_clock::now()
            >= deadline) {

            std::cerr
                << "Connection timeout"
                << std::endl;

            client.stop();

            return 1;
        }

        std::this_thread::sleep_for(
            std::chrono::milliseconds(100)
        );
    }

    std::cout
        << "Enter message, or quit:"
        << std::endl;

    std::string message;

    while (std::getline(std::cin, message)) {

        if (message == "quit") {
            break;
        }

        if (!client.isConnected()) {

            std::cerr
                << "Connection lost"
                << std::endl;

            break;
        }

        client.send(message);
    }

    client.stop();

    return 0;
}