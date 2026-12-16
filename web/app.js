
// ========================================
// 全局变量
// ========================================

const MAX_POINTS = 60;

const powerHistory = [];

let chargerRequestPending = false;

let chargerControlPending = false;

let currentChargeState = null;

const chargeStateNames = {
    Available: "空闲待机",
    Preparing: "准备充电",
    Charging: "正在充电",
    Finishing: "结束充电",
    Faulted: "设备故障"
};

const deviceStateNames = {
    idle: "空闲",
    running: "运行中",
    fault: "故障"
};


// ========================================
// 页面切换
// ========================================

function showPage(id) {

    document.querySelectorAll(".page")
        .forEach(page => {
            page.hidden = true;
        });

    document.getElementById(id).hidden = false;

    if (id === "files") {
        loadFiles();
    }

    if (id === "charger") {
        loadCharger();
        drawPowerChart();
    }
}


// ========================================
// HTTP 请求封装
// ========================================

async function requestJson(url, options) {

    const response = await fetch(url, options);

    if (!response.ok) {

        throw new Error(
            `HTTP Error: ${response.status}`
        );
    }

    return await response.json();
}


// ========================================
// 时间格式转换
// ========================================

function formatDuration(seconds) {

    if (!Number.isFinite(seconds)) {
        return "--";
    }

    seconds = Math.max(0, Math.floor(seconds));

    const hours = Math.floor(seconds / 3600);

    const minutes =
        Math.floor((seconds % 3600) / 60);

    const secs = seconds % 60;

    return `${hours}h ${minutes}m ${secs}s`;
}


// ========================================
// 系统监控
// ========================================

async function loadSystem() {

    const connection =
        document.getElementById("connection");

    try {

        const data = await requestJson(
            "/api/system"
        );

        document.getElementById("cpu")
            .textContent =
                data.cpu_usage >= 0
                    ? `${data.cpu_usage}%`
                    : "不可用";

        document.getElementById("memory")
            .textContent =
                `${data.memory_used_mb} / ` +
                `${data.memory_total_mb} MB`;

        document.getElementById("temperature")
            .textContent =
                data.temperature_c >= 0
                    ? `${data.temperature_c} °C`
                    : "不可用";

        document.getElementById("uptime")
            .textContent =
                formatDuration(Number(data.uptime));

        connection.textContent = "● 服务在线";

        connection.style.color = "#4ade80";

    } catch (error) {

        connection.textContent =
            "● 系统监控连接异常";

        connection.style.color = "#f87171";

        console.error(error);

    } finally {

        setTimeout(loadSystem, 3000);
    }
}


// ========================================
// 文件列表
// ========================================

async function loadFiles() {

    const list =
        document.getElementById("fileList");

    try {

        const data = await requestJson(
            "/api/files"
        );

        list.replaceChildren();

        if (data.files.length === 0) {

            const item =
                document.createElement("li");

            item.textContent = "暂无文件";

            list.appendChild(item);
        }

        for (const filename of data.files) {

            const item =
                document.createElement("li");

            item.textContent = filename;

            list.appendChild(item);
        }

    } catch (error) {

        list.textContent = "文件列表加载失败";

        console.error(error);
    }
}


// ========================================
// 文件上传
// ========================================

async function uploadFile() {

    const input =
        document.getElementById("fileInput");

    const result =
        document.getElementById("uploadResult");

    const button =
        document.getElementById("uploadButton");

    const file = input.files[0];

    if (!file) {

        result.textContent = "请先选择文件";

        return;
    }

    // 兼容目前后端的文件名解析方式
    if (!/^[a-zA-Z0-9._-]+$/.test(file.name)
        || file.name.includes("..")
        || file.name === ".") {

        result.textContent =
            "当前版本仅支持安全的英文文件名";

        return;
    }

    if (file.size > 1024 * 1024 * 1024) {

        result.textContent =
            "文件不能超过 1 GiB";

        return;
    }

    if (!confirm(
        "上传文件？同名文件可能被覆盖。"
    )) {
        return;
    }

    button.disabled = true;

    result.textContent = "正在上传...";

    try {

        await requestJson(

            "/upload?name=" +
                encodeURIComponent(file.name),

            {
                method: "POST",
                body: file
            }
        );

        result.textContent = "上传成功";

        input.value = "";

        await loadFiles();

    } catch (error) {

        result.textContent = "上传失败";

        console.error(error);

    } finally {

        button.disabled = false;
    }
}


// ========================================
// 充电按钮状态管理
// ========================================

function updateChargeButtons() {

    const startButton =
        document.getElementById("startChargeButton");

    const stopButton =
        document.getElementById("stopChargeButton");

    const canStart = [
        "Idle",
        "Completed",
        "Failed"
    ].includes(currentTransactionState);

    const canStop = [
        "Authorizing",
        "Starting",
        "Active"
    ].includes(currentTransactionState);

    startButton.disabled =
        chargerControlPending ||
        !canStart ||
        currentChargeState !== "Available";

    stopButton.disabled =
        chargerControlPending ||
        !canStop;
}


// ========================================
// 充电状态显示
// ========================================

function updateChargeState(state) {

    currentChargeState = state;

    const element =
        document.getElementById("chargeState");

    element.textContent =
        chargeStateNames[state] || state;

    element.className = "state-badge";

    switch (state) {

        case "Available":
            element.classList.add(
                "state-available"
            );
            break;

        case "Preparing":
        case "Finishing":
            element.classList.add(
                "state-waiting"
            );
            break;

        case "Charging":
            element.classList.add(
                "state-charging"
            );
            break;

        case "Faulted":
            element.classList.add(
                "state-faulted"
            );
            break;
    }

    updateChargeButtons();
}


// ========================================
// 获取充电桩状态与计量数据
// ========================================

async function loadCharger() {

    // 防止多个查询请求同时执行
    if (chargerRequestPending) {
        return;
    }

    chargerRequestPending = true;

    try {

        const data = await requestJson(
            "/api/charger/status"
        );

        updateChargeState(data.state);

        document.getElementById("deviceState")
            .textContent =
                deviceStateNames[data.device_state]
                || data.device_state
                || "--";

        document.getElementById("chargeVoltage")
            .textContent =
                `${Number(data.voltage).toFixed(2)} V`;

        document.getElementById("chargeCurrent")
            .textContent =
                `${Number(data.current).toFixed(2)} A`;

        document.getElementById("chargeTemperature")
            .textContent =
                `${Number(data.temperature).toFixed(2)} °C`;

        document.getElementById("chargePower")
            .textContent =
                `${Number(data.power).toFixed(2)} W`;

        // 第四讲：累计充电电量
        document.getElementById("chargeEnergy")
            .textContent =
                Number.isFinite(data.energy_wh)
                    ? `${data.energy_wh.toFixed(3)} Wh`
                    : "--";

        // 第四讲：充电时长
        document.getElementById("chargeDuration")
            .textContent =
                formatDuration(data.duration_seconds);

        // 第四讲：实时功率曲线
        if (Number.isFinite(data.power)) {
            updatePowerChart(data.power);
        }

    } catch (error) {

        currentChargeState = null;

        const element =
            document.getElementById("chargeState");

        element.textContent = "查询失败";

        element.className =
            "state-badge state-faulted";

        // 避免将过期数据误认为实时数据
        const telemetryIds = [
            "deviceState",
            "chargeVoltage",
            "chargeCurrent",
            "chargeTemperature",
            "chargePower",
            "chargeEnergy",
            "chargeDuration"
        ];

        telemetryIds.forEach(id => {
            document.getElementById(id)
                .textContent = "--";
        });

        updateChargeButtons();

        console.error(error);

    } finally {

        chargerRequestPending = false;
    }
}


// ========================================
// 充电桩启停控制
// ========================================

async function controlCharger(action) {

    if (chargerControlPending) {
        return;
    }

    const result =
        document.getElementById("chargeResult");

    let url = "/api/charger/" + action;

    if (action === "start") {

        const idTag =
            document.getElementById("chargeIdTag")
                .value.trim();

        if (!/^[a-zA-Z0-9_-]{1,20}$/.test(idTag)) {

            result.textContent = "卡号格式错误";

            return;
        }

        url += "?idTag=" +
            encodeURIComponent(idTag);
    }

    chargerControlPending = true;

    updateChargeButtons();

    try {

        await requestJson(url, {
            method: "POST"
        });

        result.textContent =
            "请求已提交，等待交易处理";

    } catch (error) {

        result.textContent =
            "操作失败：" + error.message;

    } finally {

        chargerControlPending = false;

        await loadTransaction();

        await loadCharger();
    }
}


// ========================================
// 交易状态查询查询
// ========================================

let currentTransactionState = null;

async function loadTransaction() {

    const names = {
        Idle: "等待交易",
        Authorizing: "正在授权",
        Starting: "正在创建交易",
        Active: "交易进行中",
        Stopping: "正在结束交易",
        Completed: "交易完成",
        Failed: "交易异常"
    };

    try {

        const data = await requestJson(
            "/api/charger/transaction"
        );

        currentTransactionState = data.state;

        document.getElementById("transactionState")
            .textContent =
                names[data.state] || data.state;

        document.getElementById("transactionId")
            .textContent =
                data.transaction_id >= 0
                    ? data.transaction_id
                    : "--";

        document.getElementById("transactionCard")
            .textContent =
                data.id_tag || "--";

        document.getElementById("transactionStart")
            .textContent =
                data.start_time || "--";

        document.getElementById("transactionStop")
            .textContent =
                data.stop_time || "--";

        document.getElementById("transactionError")
            .textContent =
                data.error || "";

    } catch (error) {

        currentTransactionState = null;

        document.getElementById("transactionState")
            .textContent = "查询失败";

        console.error(error);
    }

    updateChargeButtons();
}


// ========================================
// 充电桩周期查询
// ========================================

async function pollCharger() {

    const page =
        document.getElementById("charger");

    if (!page.hidden && !chargerControlPending) {

        await Promise.all([
            loadCharger(),
            loadOcppStatus(),
            loadTransaction()
        ]);
    }

    setTimeout(pollCharger, 1000);
}

async function loadOcppStatus() {

    const connection =
        document.getElementById("ocppStatus");

    const registration =
        document.getElementById("ocppRegistration");

    const interval =
        document.getElementById("heartbeatInterval");

    const registrationNames = {

        Unregistered: "尚未注册",

        Registering: "正在注册",

        Accepted: "注册成功",

        Pending: "等待审核",

        Rejected: "注册被拒绝"
    };

    try {

        const data = await requestJson(
            "/api/ocpp/status"
        );

        connection.textContent =
            data.connected
                ? "WebSocket 已连接"
                : "未连接";

        connection.style.color =
            data.connected
                ? "#4ade80"
                : "#f87171";

        registration.textContent =
            registrationNames[data.registration]
            || data.registration
            || "--";

        registration.style.color =
            data.registration === "Accepted"
                ? "#4ade80"
                : "#fbbf24";

        interval.textContent =
            data.registration !== "Accepted"
                ? "--"
                : data.heartbeat_interval === 0
                    ? "已禁用"
                    : `${data.heartbeat_interval} 秒`;

    } catch (error) {

        connection.textContent = "查询失败";

        connection.style.color = "#f87171";

        registration.textContent = "--";

        interval.textContent = "--";

        console.error(error);
    }
}


// ========================================
// 实时功率历史数据
// ========================================

function updatePowerChart(power) {

    if (!Number.isFinite(power)) {
        return;
    }

    powerHistory.push(power);

    // 限制数组长度
    if (powerHistory.length > MAX_POINTS) {

        powerHistory.shift();
    }

    drawPowerChart();
}


// ========================================
// Canvas 功率曲线绘制
// ========================================

function drawPowerChart() {

    const canvas =
        document.getElementById("powerChart");

    const ctx = canvas.getContext("2d");

    if (!ctx) {
        return;
    }

    const width = canvas.width;
    const height = canvas.height;

    const paddingLeft = 65;
    const paddingRight = 25;
    const paddingTop = 25;
    const paddingBottom = 40;

    const chartWidth =
        width - paddingLeft - paddingRight;

    const chartHeight =
        height - paddingTop - paddingBottom;

    // 默认最大功率为40W
    const maxPower = Math.max(
        40,
        Math.ceil(Math.max(0, ...powerHistory) / 10) * 10
    );

    // 清空上一帧
    ctx.clearRect(0, 0, width, height);

    ctx.font = "13px Arial";

    ctx.lineWidth = 1;


    // -----------------------------
    // 绘制横向网格和功率刻度
    // -----------------------------

    for (let i = 0; i <= 4; i++) {

        const y =
            paddingTop + chartHeight * i / 4;

        ctx.strokeStyle = "#334155";

        ctx.beginPath();

        ctx.moveTo(paddingLeft, y);

        ctx.lineTo(width - paddingRight, y);

        ctx.stroke();

        const value =
            maxPower * (4 - i) / 4;

        ctx.fillStyle = "#94a3b8";

        ctx.textAlign = "right";

        ctx.fillText(
            value.toFixed(0) + " W",
            paddingLeft - 10,
            y + 4
        );
    }


    // -----------------------------
    // 绘制纵向网格和采样点刻度
    // -----------------------------

    for (let i = 0; i <= 5; i++) {

        const x =
            paddingLeft + chartWidth * i / 5;

        ctx.strokeStyle = "#263449";

        ctx.beginPath();

        ctx.moveTo(x, paddingTop);

        ctx.lineTo(x, height - paddingBottom);

        ctx.stroke();

        ctx.fillStyle = "#94a3b8";

        ctx.textAlign = "center";

        ctx.fillText(
            Math.round(i * (MAX_POINTS - 1) / 5)
                .toString(),
            x,
            height - 15
        );
    }


    // -----------------------------
    // 无采样数据
    // -----------------------------

    if (powerHistory.length === 0) {

        ctx.fillStyle = "#94a3b8";

        ctx.textAlign = "center";

        ctx.fillText(
            "等待采集数据...",
            width / 2,
            height / 2
        );

        return;
    }


    // -----------------------------
    // 将采样数据转换为坐标
    // -----------------------------

    const points = powerHistory.map(
        (power, index) => {

            const x =
                paddingLeft +
                index * chartWidth /
                (MAX_POINTS - 1);

            const y =
                height - paddingBottom -
                power / maxPower * chartHeight;

            return { x, y };
        }
    );


    // -----------------------------
    // 绘制曲线下方的渐变填充
    // -----------------------------

    const gradient = ctx.createLinearGradient(
        0,
        paddingTop,
        0,
        height - paddingBottom
    );

    gradient.addColorStop(
        0,
        "rgba(74, 222, 128, 0.30)"
    );

    gradient.addColorStop(
        1,
        "rgba(74, 222, 128, 0.01)"
    );

    ctx.beginPath();

    ctx.moveTo(
        points[0].x,
        height - paddingBottom
    );

    points.forEach(point => {

        ctx.lineTo(point.x, point.y);
    });

    ctx.lineTo(
        points[points.length - 1].x,
        height - paddingBottom
    );

    ctx.closePath();

    ctx.fillStyle = gradient;

    ctx.fill();


    // -----------------------------
    // 绘制实时功率折线
    // -----------------------------

    ctx.beginPath();

    ctx.strokeStyle = "#4ade80";

    ctx.lineWidth = 2.5;

    ctx.lineJoin = "round";

    points.forEach((point, index) => {

        if (index === 0) {

            ctx.moveTo(point.x, point.y);

        } else {

            ctx.lineTo(point.x, point.y);
        }
    });

    ctx.stroke();


    // -----------------------------
    // 标记最新采样点
    // -----------------------------

    const lastPoint =
        points[points.length - 1];

    ctx.beginPath();

    ctx.arc(
        lastPoint.x,
        lastPoint.y,
        4,
        0,
        Math.PI * 2
    );

    ctx.fillStyle = "#4ade80";

    ctx.fill();
}


// ========================================
// 页面初始化
// ========================================

loadSystem();

drawPowerChart();

pollCharger();


async function loadChargeHistory() {

    const list =
        document.getElementById("chargeHistory");

    try {
        const data = await requestJson(
            "/api/charger/history"
        );

        list.textContent = "";

        for (const tx of data) {

            const li = document.createElement("li");

            const energy = tx.state === "Completed"
                ? `${tx.meter_stop - tx.meter_start} Wh`
                : "--";

            li.textContent =
                `订单 ${tx.local_id} | ` +
                `${tx.id_tag} | ` +
                `${energy} | ${tx.state}`;

            list.appendChild(li);
        }

    } catch (error) {

        list.textContent = "查询失败";
    }
}