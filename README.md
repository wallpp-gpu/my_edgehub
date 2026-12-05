# EdgeHub

运行在 Linux 上的 C/C++ 设备监控与文件服务。当前入口是 C++17 HTTP 服务；
C 模块负责系统信息、模拟设备、消息总线、SQLite 与插件加载。

## 在 Radxa Cubie A7A 上构建和运行

以下命令在 A7A 的 Debian/Ubuntu 终端执行。从仓库根目录构建，
再切到 `build` 启动，让运行数据与源码分开。不要用 root 启动服务。

```bash
sudo apt update
sudo apt install -y git build-essential cmake libsqlite3-dev curl

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2

(cd build && ./edgehub_server)
```

运行时目录会自动生成：`build/data/edgehub.db` 保存事件，
`build/storage/` 保存上传文件。CMake 把示例插件编译到
`build/plugins/motor.so`。从项目根目录直接运行 `./build/edgehub_server`
会使用根目录下的相对路径，不是上述部署方式。

另开一个终端验证：

```bash
curl -fsS http://127.0.0.1:8080/api/test
curl -fsS http://127.0.0.1:8080/api/status
curl -fsS http://127.0.0.1:8080/api/system
curl -fsS http://127.0.0.1:8080/api/files
```

如果不希望重编时影响运行目录，可以把程序安装到单独目录：

```bash
cmake --install build --prefix "$PWD/edgehub-run"
(cd edgehub-run && ./edgehub_server)
```

## 当前功能

- 使用 epoll、非阻塞 Socket、线程池及 eventfd 处理 HTTP 请求。
- 系统状态与板端监控，以及模拟设备的状态查询与启停。
- 文件流式上传（`POST /upload?name=...`），以及文件列表（`GET /api/files`）。
  当前上传不支持断点续传。
- 设备启动事件经消息总线写入 SQLite。可加载 `motor.so` 示例插件；
  当前 HTTP 启停操作的是模拟状态，未接到插件或实际电机。

当前没有可用的主页、下载路由或 WebSocket；旧 C 版和演示页面保存在
[`legacy/`](legacy/)。CPU 和温度可以查询，后台自动告警链路还未接通。
当前服务没有生产环境认证，请只在可信的开发网络使用，不开放公网端口。
