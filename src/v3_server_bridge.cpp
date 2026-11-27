#include "v3_server_bridge.h"
#include "HttpServer.h"

extern "C"
int v3_server_start(int port)
{
    HttpServer server(
        static_cast<std::uint16_t>(port)
    );

    if(!server.start())
    {
        return -1;
    }

    server.run();

    return 0;
}