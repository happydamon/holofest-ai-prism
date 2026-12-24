# HoloFest「浮光节令」嵌入式开发铁律

本项目是面向 **Waveshare ESP32-S3-Touch-AMOLED-2.16 (480×480 AMOLED)** 的 40×40×40mm (约 160g) 50:50 正方体玻璃分光棱镜全息桌面摆件固件。

## 1. 硬件平台与外设复用红线
- 目标硬件：ESP32-S3R8（512KB 内部 SRAM + 8MB Octal PSRAM + 16MB Flash）、CO5300 QSPI AMOLED（480×480，圆角内缩 48px）、CST9217/CST9220 电容触摸、QMI8658 六轴 IMU、PCF85063 RTC、AXP2101 PMIC、ES8311/ES7210 双麦克风音频链路、板载 BOOT（GPIO0）物理按键。
- **严禁重复初始化 I2C 总线或 I2S 音频驱动**：QMI8658 与 PCF85063 必须复用板级既有 `i2c_bus_`（I2C_NUM_0, SDA=15, SCL=14）；吹气检测必须以只读观察者方式旁路挂载到 `AudioService` 现有麦克风 PCM 流，绝不可重新打开或抢占 I2S。
- 所有可选传感器（QMI8658 / PCF85063）必须使用探测与优雅降级，不可因单次 I2C 异常导致 `ESP_ERROR_CHECK` 复位重启。

## 2. 物理形态红线：严禁倾斜与摇晃交互
- 40mm 玻璃分光棱镜约 160g 重且平放静置在 AMOLED 屏幕正上方，四周仅留约 3mm 裸露屏边。
- **严禁设计或保留任何依赖倾斜机身（tilt/pitch/roll）或剧烈摇晃（shake）的交互代码**。
- QMI8658 仅允许在低优先级任务（~25Hz）中监测 **Z 轴垂直震动尖峰**，用于轻敲（Tap）与双击轻敲（DoubleTap）识别，并带去抖与 500ms 冷却。

## 3. 绝不破坏小智原生主链路
- 绝不破坏原有 Wi-Fi 配网 AP、唤醒词检测（WakeNet）、音频编解码、对话状态机与 OTA。
- 本地 Web 设置后台与 mDNS（`holofest.local`）仅允许在 **Wi-Fi STA 连网获取 IP 后**自动启动，断开或进入配网 AP 模式时立即停止，严禁干扰配网热点。
- 物理按键保留原有单机唤醒/对话/启动配网功能，仅通过双击/长按/三击扩展节日切换与界面切换。

## 4. 音频优先与防看门狗
- 当小智处于 `Listening` 或 `Speaking` 状态时，全息舞台动画自动由 **30fps 降频至 15fps**，回到 `Idle` 后恢复 **30fps**；切换回小智原界面时暂停全息渲染定时器。
- 吹气检测仅在 `Idle` 且无音频播放时启用，防止语音/TTS 播放误触发；检测逻辑在音频采集线程中必须 O(1) 非阻塞，触发动作通过 `Application::Schedule()` 异步投递。
- 严禁在渲染中使用昂贵的 LVGL 软件模糊阴影（`shadow_width`），严禁阻塞主循环或音频任务。

## 5. 严格内存、栈帧与线程安全纪律
- 大画布/图像缓冲（如全息画布）必须显式分配在 PSRAM（`heap_caps_malloc(..., MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)`），严禁挤占内部 SRAM。
- 粒子引擎必须使用固定长度静态对象池（最多 35–40 个粒子），严禁在 LVGL 定时回调中频繁 `new`/`malloc`/`free`。
- 切换节日/节气时必须彻底清理或复用既有 LVGL 子对象，严禁内存泄漏。
- 本地 Web 前端页面（HTML/CSS/JS）必须通过 `EMBED_FILES` 或只读常量存放在 Flash 中，零外链 CDN，严禁常驻内部 SRAM。
- 所有跨线程操作 LVGL 必须获取 `DisplayLockGuard` 互斥锁。
- 遵守工程编译约束：单函数栈帧必须严格小于 1536 字节（`-Werror=frame-larger-than=1536`），禁止 VLA 与 `alloca`。

## 6. 低侵入模块化隔离
- 所有新增业务代码统一置于 `main/holofest/` 目录。
- 所有持久化参数统一使用 NVS 命名空间 `holofest`。
- 对 `xiaozhi-esp32` 原有文件仅做最小侵入式挂载。
