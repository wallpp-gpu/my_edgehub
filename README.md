# my_edgehub

一个使用 C/C++ 实现的轻量级边缘计算网关项目，包含网络通信、消息总线、路由、插件管理、数据存储、系统监控和 Web 管理界面等模块。

> 说明：当前项目处于初始开发阶段，接口和功能可能继续调整。

## 功能特性

- 边缘设备接入与消息转发
- 基于消息总线的模块间通信
- 插件化管理与扩展
- HTTP / WebSocket 服务支持
- 路由分发
- 本地数据存储
- 系统运行状态监控
- Web 管理界面
- 使用 CMake 构建

## 技术栈

- C / C++
- CMake
- HTML / CSS / JavaScript
- WebSocket
- Linux 环境推荐

## 目录结构

```text
my_edgehub/
├── CMakeLists.txt          # CMake 构建入口
├── README.md               # 项目说明
├── cmake/                  # CMake 辅助配置
├── include/                # 公共头文件
├── src/                    # 核心源代码
│   ├── main.c              # 程序入口
│   ├── message_bus.c       # 消息总线
│   ├── net_socket.c        # 网络 Socket 封装
│   ├── websocket.c         # WebSocket 相关实现
│   ├── router.c            # 路由模块
│   ├── plugin_manager.c    # 插件管理
│   ├── storage.c           # 数据存储
│   ├── system_monitor.c    # 系统监控
│   └── v3_server_bridge.cpp# 服务桥接模块
├── plugins/                # 插件目录
├── data/                   # 数据目录
├── web/                    # Web 前端页面
│   ├── index.html
│   ├── hello.html
│   ├── app.js
│   └── style.css
└── build/                  # 构建输出目录（不提交到 Git）
