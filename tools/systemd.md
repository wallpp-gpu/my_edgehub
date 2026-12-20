# systemd服务文件

## 创建文件
`sudo nano /etc/systemd/system/edgehub.service`

## 文件代码如下：
```INI
[Unit]
Description=EdgeHub Embedded Charging Station
After=network-online.target
Wants=network-online.target

[Service]
Type=simple

User=radxa
Group=radxa
SupplementaryGroups=dialout

WorkingDirectory=/opt/edgehub

ExecStart=/opt/edgehub/bin/edgehub_server

Restart=on-failure
RestartSec=5

TimeoutStopSec=10

LimitNOFILE=65536

StandardOutput=journal
StandardError=journal

Environment=LANG=C.UTF-8

[Install]
WantedBy=multi-user.target
```

## 代码讲解：
### unit段
```INI
[Unit]
Description=EdgeHub Embedded Charging Station
After=network-online.target
Wants=network-online.target
```
description是服务描述
after定义启动顺序
wants表示希望同时启动相关依赖

### service段
```INI
Type=simple
```
表示启动的进程是主要服务进程

```INI
User=radxa
Group=radxa
SupplementaryGroups=dialout
```
指定运行身份及串口访问权限

```INI
WorkingDirectory=/opt/edgehub
```
指定进程工作目录，确保数据库，网页，网盘路径正确

```INI
ExecStart=/opt/edgehub/bin/edgehub_server
```
实际运行程序

### 自动重启
```INI
Restart=on-failure
RestartSec=5
```
restart参数：no不自动重启，on-failure异常退出重启，always正常或异常退出都重启，on-abnormal信号中止超时重启，on-watchdog看门狗超时重启。

### 文件描述符限制
```INI
LimitNOFILE=65536
```
设置文件描述符资源上限

### 日志管理
```INI
StandardOutput=journal
StandardError=journal
```
将程序的标准输出和标准错误交给 journald 管理。

## 启动edgehub服务
```BASH
sudo systemd-analyze verify \
    /etc/systemd/system/edgehub.service
```
检查配置文件

```BASH
sudo systemctl daemon-reload
```
重新加载服务配置

```BASH
sudo systemctl start edgehub
systemctl status edgehub
```
启动

```BASH
sudo systemctl enable edgehub
systemctl is-enabled edgehub
```
自启动

## 日志
```BASH
journalctl -u edgehub
journalctl -u edgehub -n 100  //近100条
journalctl -u edgehub -f  //实时查看
```