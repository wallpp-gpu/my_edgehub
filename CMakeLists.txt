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
