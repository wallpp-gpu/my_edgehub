cmake_minimum_required(VERSION 3.10)

project(edgehub LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

include_directories(include)

add_library(
    motor_plugin
    SHARED
    plugins/motor_plugin.c
)

set_target_properties(motor_plugin PROPERTIES PREFIX "" OUTPUT_NAME "motor")

add_executable(edgehub_server
    src/main.c
    src/device.c
    src/system_monitor.c
    src/storage.c
    src/message_bus.c
    src/event_center.c
    src/event.c
    src/event_worker.c
    src/database.c
    src/plugin_manager.c
    src/device_plugin.c
    src/alert.c
    src/Socket.cpp
    src/Epoll.cpp
    src/Connection.cpp
    src/ConnectionManager.cpp
    src/HttpServer.cpp
    src/HttpParser.cpp
    src/ThreadPool.cpp
    src/CompletionQueue.cpp
    src/v3_server_bridge.cpp
)

target_link_libraries(edgehub_server pthread dl sqlite3)