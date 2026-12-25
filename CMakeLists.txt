cmake_minimum_required(VERSION 3.14)

project(edgehub LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)
find_package(SQLite3 REQUIRED)

add_library(
    motor_plugin
    SHARED
    plugins/motor_plugin.c
)

target_include_directories(motor_plugin PRIVATE include)
set_target_properties(motor_plugin PROPERTIES
    PREFIX ""
    OUTPUT_NAME "motor"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/plugins"
)

add_executable(edgehub_server
    src/main.c
    src/device.c
    src/system_monitor.c
    src/storage.c
    src/message_bus.c
    src/event_center.c
    src/event_worker.c
    src/database.c
    src/plugin_manager.c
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
    src/charger/SimDevice.cpp
    src/charger/ChargeController.cpp
    src/communication/SerialPort.cpp
    src/communication/ModbusMaster.cpp
    src/charger/ModbusDevice.cpp
)

target_include_directories(edgehub_server PRIVATE include)
if(TARGET SQLite3::SQLite3)
    set(EDGEHUB_SQLITE_TARGET SQLite3::SQLite3)
else()
    set(EDGEHUB_SQLITE_TARGET SQLite::SQLite3)
endif()
target_link_libraries(edgehub_server PRIVATE Threads::Threads ${EDGEHUB_SQLITE_TARGET} ${CMAKE_DL_LIBS})
add_dependencies(edgehub_server motor_plugin)

install(TARGETS edgehub_server RUNTIME DESTINATION .)
install(TARGETS motor_plugin LIBRARY DESTINATION plugins)



# web 静态资源
# COMMAND 指定要执行的命令
# -E copy_directory cmake 内置命令，复制目录
# ${CMAKE_COMMAND} 当前cmake程序路径
add_custom_target(web_assets ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/web
        ${CMAKE_CURRENT_BINARY_DIR}/web

    COMMENT "Copying EdgeHub web assets"
    VERBATIM
)

# 指定构建目标之间的依赖
add_dependencies(edgehub_server web_assets)

# 安装网页资源
install(
    DIRECTORY web/
    DESTINATION web
)




# ====================================
# OCPP WebSocket Transport
# ====================================

find_package(Boost REQUIRED COMPONENTS system)

# 创建静态库
add_library(edgehub_websocket STATIC

    src/ocpp/WebSocketClient.cpp
)

target_include_directories(
    edgehub_websocket
    PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(
    edgehub_websocket
    PUBLIC
    Boost::system
    Threads::Threads
)

# WebSocket 独立测试程序

add_executable(ws_client_demo

    tools/ws_client_demo.cpp
)

target_link_libraries(
    ws_client_demo
    PRIVATE
    edgehub_websocket
)

# ====================================
# OCPP Protocol
# ====================================

find_package(nlohmann_json REQUIRED)

add_library(edgehub_ocpp STATIC
    src/ocpp/OcppMessage.cpp
    src/ocpp/OcppClient.cpp
    src/ocpp/OcppService.cpp
    src/ocpp/TransactionManager.cpp
    src/ocpp/TransactionStore.cpp
)

target_include_directories(
    edgehub_ocpp
    PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(
    edgehub_ocpp
    PUBLIC
    edgehub_websocket
    nlohmann_json::nlohmann_json
    Threads::Threads
    ${EDGEHUB_SQLITE_TARGET}
)

# OCPP independent demo

add_executable(ocpp_client_demo

    tools/ocpp_client_demo.cpp
)

target_link_libraries(
    ocpp_client_demo
    PRIVATE
    edgehub_ocpp
)

target_link_libraries(
    edgehub_server
    PRIVATE
    edgehub_ocpp
)

#camera_demo
add_executable(camera_demo
    src/media/V4L2Camera.cpp
    examples/camera_demo.cpp
)

target_include_directories(camera_demo
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)