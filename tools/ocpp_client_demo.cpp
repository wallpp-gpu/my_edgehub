#include "ocpp/OcppClient.h"

#include <iostream>
#include <thread>
#include <chrono>
#include <string>

int main()
{
    ocpp::OcppClient client;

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

            std::cerr << "Connection timeout"
                      << std::endl;

            return 1;
        }

        std::this_thread::sleep_for(
            std::chrono::milliseconds(100)
        );
    }

    std::cout
        << "Connected. Commands: "
        << "boot, heartbeat, timeout, error, quit"
        << std::endl;

    std::string command;

    while (std::getline(std::cin, command)) {

        if (command == "quit") {
            break;
        }

        std::string action;

        ocpp::Json payload =
            ocpp::Json::object();

        if (command == "boot") {

            action = "BootNotification";

            payload = {
                {"chargePointVendor", "EdgeHub"},
                {"chargePointModel", "A7A-STM32"}
            };

        } else if (command == "heartbeat") {

            action = "Heartbeat";

        } else if (command == "timeout") {

            action = "TestTimeout";

        } else if (command == "error") {

            action = "UnknownAction";

        } else {

            std::cout << "Unknown command"
                      << std::endl;

            continue;
        }

        bool accepted = client.sendCall(

            action,

            payload,

            [action](
                ocpp::CallStatus status,
                const ocpp::Json& response)
            {
                std::cout
                    << "[Response] "
                    << action
                    << std::endl;

                switch (status) {

                    case ocpp::CallStatus::Success:

                        std::cout
                            << response.dump(4)
                            << std::endl;

                        break;

                    case ocpp::CallStatus::RemoteError:

                        std::cout
                            << "Remote error: "
                            << response.dump()
                            << std::endl;

                        break;

                    case ocpp::CallStatus::Timeout:

                        std::cout
                            << "Request timeout"
                            << std::endl;

                        break;

                    case ocpp::CallStatus::Disconnected:

                        std::cout
                            << "Disconnected"
                            << std::endl;

                        break;
                }
            }
        );

        if (!accepted) {

            std::cout
                << "Request rejected: busy or offline"
                << std::endl;
        }
    }

    client.stop();

    return 0;
}