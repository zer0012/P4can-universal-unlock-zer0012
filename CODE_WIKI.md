# P4-CAN Universal Unlock — Code Wiki

> 固件版本：v3.35.3 ｜ 目标硬件：ESP32-P4 + 3 × SN65HVD230 CAN 收发器 ｜ 框架：Arduino-ESP32 3.3.12 ｜ 许可证：GPL v3+

本文档是对仓库 `d:\P4can-universal-unlock` 的结构化代码百科，覆盖项目整体架构、模块职责、关键类/函数、依赖关系与运行方式。所有引用均带可点击的源码链接与行号。

---

## 目录

1. [项目概述](#1-项目概述)
2. [整体架构](#2-整体架构)
3. [目录结构与文件组织](#3-目录结构与文件组织)
4. [核心模块详解](#4-核心模块详解)
5. [关键数据结构与函数](#5-关键数据结构与函数)
6. [功能模块清单](#6-功能模块清单)
7. [Web API 端点一览](#7-web-api-端点一览)
8. [依赖关系图](#8-依赖关系图)
9. [构建与烧录](#9-构建与烧录)
10. [测试体系](#10-测试体系)
11. [启动流程与时序](#11-启动流程与时序)
12. [数据流与总线模型](#12-数据流与总线模型)
13. [关键设计模式与约定](#13-关键设计模式与约定)
14. [参考：车辆 CAN 数据参数清单（Scan My Tesla）](#14-参考车辆-can-数据参数清单scan-my-tesla)
    - [三路 CAN 只读采集候选](#1416-三路-can-只读采集候选)
    - [发送能力与授权车辆控制](#1417-发送能力与授权车辆控制)
15. [本次会话实现与验证记录](#15-本次会话实现与验证记录)

---

## 1. 项目概述

P4-CAN Universal 是一款运行在 **ESP32-P4** 上的特斯拉车辆 CAN 总线注入固件，通过 3 路 CAN 控制器连接车身（BODY）、底盘（CHASSIS）与娱乐（PARTY）总线，解锁/扩展 Model 3 / Model Y / Model YL 的一系列功能。

核心特性（来自 [README.md](file:///d:/P4can-universal-unlock/README.md)）：

| 功能 | 说明 |
| --- | --- |
| Nag-killer | 抑制 AP 方向盘扭矩提醒（Torque / TSL9 两种方式） |
| Advanced EAP / Auto Blinker | NOA 下自动触发转向灯 |
| EU R79 Unlock | 绕过欧盟 R79 对自动驾驶的限制 |
| Summon Unlock | 扩展召唤范围至 ±85 m（含 ESP32-P4 稳定性修复） |
| TLSSC | 在不支持的地区激活交通灯/停车标志控制 |
| Continuous AP | 实验性持续 AP |
| ISA suppression | 智能速度辅助蜂鸣抑制 |
| Country / Map Spoof | 国家/地图区域伪装 |
| Vision Speed Control | 视觉速度控制设置 |
| Pedal Map | 踏板映射（Chill / Sport / Performance） |
| S3XY BLE Buttons | 蓝牙按键映射（变道、FSD 可视化等） |
| ULC | 自动变道确认行为调整 |
| SmartShift | 自动换挡（来自上游 `kl79613/P4Can-automatic-shifting`） |
| Lighting | 远光、动态刹车灯（实验性） |
| Battery Preheat | 电池预热（Beta） |
| Service Mode | 进入服务模式 |
| FSD Visualization | FSD 可视化设置 |

> 部分功能需要有效的 EAP/FSD 订阅。

### 支持的车辆档案

在 [vehicle_profile.h](file:///d:/P4can-universal-unlock/vehicle_profile.h#L6-L13) 中定义了 5 个档案：

| 枚举 | 名称 | 默认拓扑 |
| --- | --- | --- |
| `VEHICLE_MODEL_YL` | Model Y L | `VEHICLE_TOPOLOGY_TRIPLE_YL` |
| `VEHICLE_MODEL_Y_JUNIPER` | Model Y Juniper | `VEHICLE_TOPOLOGY_TRIPLE_STANDARD` |
| `VEHICLE_MODEL_Y_LEGACY` | Model Y Legacy | `VEHICLE_TOPOLOGY_TRIPLE_STANDARD` |
| `VEHICLE_MODEL_3_HIGHLAND` | Model 3 Highland | `VEHICLE_TOPOLOGY_TRIPLE_STANDARD` |
| `VEHICLE_MODEL_3_LEGACY` | Model 3 Legacy | `VEHICLE_TOPOLOGY_TRIPLE_STANDARD` |

三种 CAN 拓扑（[vehicle_profile.h:L15-L20](file:///d:/P4can-universal-unlock/vehicle_profile.h#L15-L20)）：

- `VEHICLE_TOPOLOGY_TRIPLE_YL` — VEHICLE + BODY + PARTY（YL 专用）
- `VEHICLE_TOPOLOGY_TRIPLE_STANDARD` — BODY + CHASSIS + PARTY（标准 3/Y）
- `VEHICLE_TOPOLOGY_RETIRED_PARTY_CHASSIS` — PARTY + CHASSIS（已弃用）

---

## 2. 整体架构

固件采用 **分层 + 纯函数/运行时分离** 的架构：

```
┌──────────────────────────────────────────────────────────────┐
│  应用层：Web 仪表盘 / BLE 按键 / USB 日志 / OTA                │
│  web_api.h · s3xy_ble.h · can_usb_logger*.h                   │
├──────────────────────────────────────────────────────────────┤
│  功能逻辑层：NAG / Summon / R79 / Blinker / ULC / Preheat …   │
│  can_core.h · vehicle_logic.h · *_pure.h + *_runtime.h        │
├──────────────────────────────────────────────────────────────┤
│  CAN 运行时层：任务调度 / 总线恢复 / 错误处理 / TX 屏障         │
│  can_runtime.h · can_error_* · can_busoff_persistence.*       │
├──────────────────────────────────────────────────────────────┤
│  CAN 驱动层：定制 TWAI 驱动 / HAL / 诊断 / 优先级              │
│  p4_can.h · p4_twai_driver.c · p4_twai_hal_v1.c · p4_twai_*   │
├──────────────────────────────────────────────────────────────┤
│  硬件抽象：ESP32-P4 TWAI (3×) · ESP-Hosted (C6 WiFi/BLE)      │
│  driver/twai.h · esp32-hal-hosted.h                           │
└──────────────────────────────────────────────────────────────┘
```

### 设计哲学：纯函数与运行时分离

项目广泛使用 `*_pure.h` / `*_runtime.h`（或 `*_pure.h` + 主 `.h`）的配对模式：

- **`*_pure.h`** — 平台无关、无副作用、可在宿主机（x86）上编译测试的纯逻辑。不依赖 `Arduino.h`，使用固定输入输出。
- **`*_runtime.h`**（或无后缀 `.h`）— ESP32 运行时实现，调用 FreeRTOS、NVS、TWAI 等，并在 TX 屏障下执行决策。

这种分离使得核心决策逻辑可以在 `tests/` 中用 host 编译器做单元测试，而无需烧录到板子。

### FreeRTOS 任务模型

所有 CAN 与外设工作分布在多个 FreeRTOS 任务中，均使用 `xTaskCreatePinnedToCore` 绑定核心：

| 任务 | 名称 | 优先级 | 栈 | 核心 | 定义位置 |
| --- | --- | --- | --- | --- | --- |
| `canTaskNativeA` | canA | 5 | 8192 | 1 | [can_runtime.h:L1171](file:///d:/P4can-universal-unlock/can_runtime.h#L1171) |
| `canTaskTwai` | canB | `canBPriority` | 8192 | 1 | [can_runtime.h:L1179](file:///d:/P4can-universal-unlock/can_runtime.h#L1179) |
| `canSupervisorTask` | canSup | 3 | 6144 | 0 | [.ino:L308](file:///d:/P4can-universal-unlock/P4-CAN-Universal-v3.35.3.ino#L308) |
| `gearShiftTask` | autoShift | 2 | 12288 | 0 | [.ino:L304](file:///d:/P4can-universal-unlock/P4-CAN-Universal-v3.35.3.ino#L304) |
| `lightingTask` | lighting | 1 | 4096 | 0 | [.ino:L305](file:///d:/P4can-universal-unlock/P4-CAN-Universal-v3.35.3.ino#L305) |
| `webTask` | web | 1 | 8192 | 0 | [.ino:L318](file:///d:/P4can-universal-unlock/P4-CAN-Universal-v3.35.3.ino#L318) |
| `s3xyMapperTask` | s3xyMap | 1 | 8192 | 0 | [.ino:L328](file:///d:/P4can-universal-unlock/P4-CAN-Universal-v3.35.3.ino#L328) |
| `keyboardTask` | bleKeyboard | 1 | 8192 | 0 | [ble_keyboard.h](file:///d:/P4can-universal-unlock/ble_keyboard.h) |
| `canUsbTask` | usbCAN | 1 | 4096 | — | [can_usb_logger.h:L64](file:///d:/P4can-universal-unlock/can_usb_logger.h#L64) |
| Arduino `loop()` | — | 1 | — | 0 | [.ino:L343](file:///d:/P4can-universal-unlock/P4-CAN-Universal-v3.35.3.ino#L343)（仅心跳日志，`vTaskDelay(1000)`） |

CAN RX 任务被固定在 **核心 1** 以保证实时性；Web/BLE/换挡/灯光在 **核心 0**。

---

## 3. 目录结构与文件组织

```
P4can-universal-unlock/
├── P4-CAN-Universal-v3.35.3.ino   # 主入口（setup/loop）
├── README.md / CHANGELOG.md       # 项目说明与变更日志
├── build_opt.h                    # 编译期选项（变体宏）
├── pin_config.h                   # GPIO 引脚定义
│
├── *.h                            # 运行时头文件（含实现，单翻译单元）
├── *_pure.h                       # 平台无关纯逻辑头文件
├── *_runtime.h                    # ESP32 运行时实现头文件
│
├── automatic_shift/               # SmartShift 子系统（上游移植）
├── lighting/                      # 灯光子系统
├── src/p4_tinycrypt/              # BLE ECC 加密实现
├── third_party/tinycrypt/         # tinycrypt 上游头文件
├── vendor/twai/                   # 上游 TWAI 驱动参考（.txt）
├── zh-CN/                         # 中文仪表盘变体
├── fonts/                         # 内嵌 Web 字体
├── assets/                        # Web 静态资源
│
├── tools/                         # 构建与校验脚本（Python）
├── tests/                         # 宿主机单元/集成测试
│   ├── fakes/ · fixtures/         # 桩头文件与基线数据
│   └── test_*.{cpp,py,js}
│
└── *.json                         # 上游源指纹/基线（SOURCE_BASELINE 等）
```

> 注意：绝大多数 `.h` 文件**同时包含声明与实现**（`static` 函数），它们被唯一的 `.ino` 翻译单元 `#include`，目的是「保留已验证的运行时行为」（多处注释写明 *Kept in the same translation unit to preserve proven runtime behavior*）。

---

## 4. 核心模块详解

### 4.1 启动入口与系统初始化

主文件 [P4-CAN-Universal-v3.35.3.ino](file:///d:/P4can-universal-unlock/P4-CAN-Universal-v3.35.3.ino) 是固件唯一的 `.ino`。`setup()` 负责：

1. 诊断模块初始化（`p4TwaiDiagInit` / `canDiagInit`），生成 `diagnosticBootId`
2. 串口与网络引脚准备（`p4NetworkPrepare`）
3. NVS 初始化与车辆档案加载 —— 失败则进入 **SAFE SETUP MODE**（仅启动 WiFi AP + Web，不启动 CAN/BLE）
4. 加载所有功能配置（Nag、Summon、R79、FSD、ULC、Preheat、Lighting、SmartShift 等）
5. GPIO 有效性校验（`p4CanGpioValid`）—— 失败同样只起 Web 用于修复接线
6. 安装 3 路 CAN 控制器（`p4CanInstall`）
7. 启动 CAN RX 任务、换挡任务、灯光任务、CAN 监管任务
8. 启动 WiFi AP 与 Web 任务
9. 按配置启动 S3XY BLE 任务与 USB 日志任务

`loop()` 仅在 `P4CAN_SERIAL_DIAGNOSTICS` 开启时每 5 秒打印心跳，否则 `vTaskDelay(1000)` 让出 CPU。

### 4.2 车辆档案与拓扑层

[vehicle_profile.h](file:///d:/P4can-universal-unlock/vehicle_profile.h) 是整个固件的**能力门控中枢**。它定义档案、拓扑、转向信号变体，并提供一整套 `vehicleProfile*Supported(id, topology)` 谓词函数，决定某个功能在当前车型/总线下是否可用，例如：

- `vehicleProfileNagSupported` / `vehicleProfileNagTsl9Supported`
- `vehicleProfileAdvancedEapSupported`
- `vehicleProfileEuUnlockSupported`
- `vehicleProfilePedalMapSupported`
- `vehicleProfilePreheatSupported`
- `vehicleProfileR79Hw3Supported`

运行时通过 `activeVehicleProfile` / `activeVehicleTopology` 两个 `volatile` 全局变量（[L309-L311](file:///d:/P4can-universal-unlock/vehicle_profile.h#L309-L311)）以及一组 `activeProfile*()` 内联函数读取当前状态。

档案持久化使用 NVS namespace `v3profile`（[L302](file:///d:/P4can-universal-unlock/vehicle_profile.h#L302)），由 `CheckedPreferences` 封装。

### 4.3 CAN 驱动层（TWAI）

这是固件的底层基石，对 ESP-IDF 的 TWAI 驱动做了**定制补丁**。

#### 物理总线模型

[p4_can.h:L27](file:///d:/P4can-universal-unlock/p4_can.h#L27) 定义 3 路物理总线：

```cpp
enum P4CanBus : uint8_t { P4_BODY = 0, P4_CHASSIS = 1, P4_PARTY = 2, P4_CAN_COUNT = 3 };
```

逻辑路由 A/B（[L61-L63](file:///d:/P4can-universal-unlock/p4_can.h#L61-L63)）随档案变化：

| 档案 | 逻辑 A | 逻辑 B | Extra |
| --- | --- | --- | --- |
| YL | PARTY（CAN3） | VEHICLE = BODY 物理（CAN1） | BODY = CHASSIS 物理（CAN2） |
| 标准 3/Y | BODY（CAN1） | CHASSIS（CAN2） | PARTY（CAN3） |

#### 关键文件

| 文件 | 职责 |
| --- | --- |
| [p4_can.h](file:///d:/P4can-universal-unlock/p4_can.h) | 总线模型、`p4CanInstall`/`p4CanUninstall`/`p4CanReinstall`、`p4CanReadFrame`、`p4CanSendFrame`/`p4CanSendB`、500kbit/s 时序、GPIO 映射、在线/就绪掩码 |
| [p4_twai_driver.c](file:///d:/P4can-universal-unlock/p4_twai_driver.c) | 定制 TWAI 驱动：RX 边界与 MUX1 捕获（`p4_twai_rx_item_t`/`p4_twai_rx_boundary_t`）、RX 中断排水、R79/periodic 就绪接口、RX metadata |
| [p4_twai_hal_v1.c](file:///d:/P4can-universal-unlock/p4_twai_hal_v1.c) | TWAI HAL v1：控制器/GPIO/滤波/中断初始化、bus recovery 启动、中断事件解码（bus-off / error warning / arb lost 等） |
| [p4_twai_diag.h](file:///d:/P4can-universal-unlock/p4_twai_diag.h) / [.c](file:///d:/P4can-universal-unlock/p4_twai_diag.c) | TWAI 诊断：3 总线枚举、TX lifecycle 状态机、RX 捕获（仅 bus 1）、boot/vehicle context |
| [p4_twai_priority.h](file:///d:/P4can-universal-unlock/p4_twai_priority.h) | R79 原生 TX 优先级队列 |
| [p4_twai_error_decode_pure.h](file:///d:/P4can-universal-unlock/p4_twai_error_decode_pure.h) | 从 ECC 寄存器解码错误类型/方向/段，识别 ACK slot 错误 |
| [vendor/twai/](file:///d:/P4can-universal-unlock/vendor/twai) | 上游 `twai.c` / `twai_hal_v1.c` 参考（`.txt`），用于对比补丁 |

> 编译期要求（[p4_can.h:L22-L24](file:///d:/P4can-universal-unlock/p4_can.h#L22-L24)）：必须是 `CONFIG_IDF_TARGET_ESP32P4` 且 `SOC_TWAI_CONTROLLER_NUM >= 3`，否则 `#error`。

#### 安装流程

`p4CanInstall(bus, passive, txQueueLen)`（[p4_can.h:L89-L142](file:///d:/P4can-universal-unlock/p4_can.h#L89-L142)）：配置 500kbit/s 时序 → 设置 GPIO → 配置 RX/TX 队列与 alert → 调用 `twai_driver_install_v2` → `twai_start_v2`。

### 4.4 CAN 核心运行时层

#### can_core.h — 发送准入与 NAG

[can_core.h](file:///d:/P4can-universal-unlock/can_core.h) 包含三大块：

1. **Boot Capture**（[L6-L14](file:///d:/P4can-universal-unlock/can_core.h#L6-L14)）：被动记录首帧时间戳（首帧 0x370/0x399/0x24A 等），不参与门控，可通过 `/api/system/boot-capture.csv` 导出。
2. **TX 屏障 / epoch / freshness**（[L183-L202](file:///d:/P4can-universal-unlock/can_core.h#L183-L202)）：所有功能 TX 经过 `canTxEpochSnapshot` / `canTxMarkFresh`，在总线恢复/重建时保证发送时序与总线新鲜度，防止恢复瞬间注入过期帧。
3. **发送准入**（[L373-L475](file:///d:/P4can-universal-unlock/can_core.h#L373-L475)）：`canTxTwaiTransmitWithMaskTagged` / `canTxTwaiTransmitValidated` 在行政挂起、屏障互斥、epoch/fresh 掩码、校验全部通过后才调用底层 `p4CanSendB`。
4. **NAG 配置**（[L793-L841](file:///d:/P4can-universal-unlock/can_core.h#L793-L841)）：`NagConfig` 结构定义模式、目标 ID、AP state ID、steering ID、torque 表、HO rate、burst/pause 等。

#### can_runtime.h — 任务、恢复与状态失效

[can_runtime.h](file:///d:/P4can-universal-unlock/can_runtime.h) 负责：

- `recoveryStartCanTasks()`：创建 `canTaskNativeA`（核心1，优先级5）与 `canTaskTwai`（核心1）
- `canSupervisorTask`：监控总线状态，处理 bus-off / recovery / 重启决策
- `invalidateCanTxStateInternal(invalidatedBusMask)`（[L24-L120](file:///d:/P4can-universal-unlock/can_runtime.h#L24-L120)）：**总线恢复时的状态失效中心** —— 根据失效的总线掩码，清除 DAS/gear/SPR/NAG-TSL9/R79 模板/ULC 请求/Continuous AP/Preheat 等观测状态，并刷新 Summon 派生状态，确保恢复后不会基于过期证据继续注入。

#### 错误处理与持久化

| 文件 | 职责 |
| --- | --- |
| [can_error_hooks.h](file:///d:/P4can-universal-unlock/can_error_hooks.h) | 错误回调钩子 |
| [can_error_journal.h](file:///d:/P4can-universal-unlock/can_error_journal.h) / [_pure.h](file:///d:/P4can-universal-unlock/can_error_journal_pure.h) | CAN 错误日志（journal），记录 bus-off/recovery 事件 |
| [can_busoff_persistence.h](file:///d:/P4can-universal-unlock/can_busoff_persistence.h) / [_pure.h](file:///d:/P4can-universal-unlock/can_busoff_persistence_pure.h) | bus-off 事件跨重启持久化（NVS），用于 `/api/system/can-errors.json` |
| [can_error_diag_macros.h](file:///d:/P4can-universal-unlock/can_error_diag_macros.h) | 诊断写宏（带 NVS 错误包装） |
| [can_task_diagnostics_pure.h](file:///d:/P4can-universal-unlock/can_task_diagnostics_pure.h) | CAN 任务级诊断纯逻辑 |

#### USB CAN 日志

[can_usb_logger.h](file:///d:/P4can-universal-unlock/can_usb_logger.h) / [_pure.h](file:///d:/P4can-universal-unlock/can_usb_logger_pure.h) / [_task.h](file:///d:/P4can-universal-unlock/can_usb_logger_task.h)：通过 USB CDC（硬件 CDC/JTAG + CDC on boot 是硬性要求，见 [.ino:L35-L37](file:///d:/P4can-universal-unlock/P4-CAN-Universal-v3.35.3.ino#L35-L37)）把 CAN 流量以固定协议帧导出到 PC，固定 512 帧队列（[can_usb_logger.h:L6-L17](file:///d:/P4can-universal-unlock/can_usb_logger.h#L6-L17)）。诊断模式必须关闭以保持协议帧边界。果云板图片把 USB-C 标为 CH343 串口烧录；该口是否连接到 P4 的 GPIO24/25 原生 USB 尚无原理图证实，不能保证现有 `Serial` 日志从 USB-C 输出。 [板卡记录](BOARD_HARDWARE.md)

### 4.5 车辆逻辑层

[vehicle_logic.h](file:///d:/P4can-universal-unlock/vehicle_logic.h) 集中实现 R79、Summon、ALC、VH Recorder 等核心功能运行时逻辑（注释说明为保留行为放在同一翻译单元）。关键区域：

- NAG 右速辅助与 AP/NOA 状态门控（[L384-L427](file:///d:/P4can-universal-unlock/vehicle_logic.h#L384-L427)）：`autoBlinkerNOAGateOpen()` 判断 NOA 状态
- Summon 运行时状态（[L428-L470](file:///d:/P4can-universal-unlock/vehicle_logic.h#L428-L470)）：parked / summoning / ACA / SPR / confirmed gear / manual suppression

相关纯逻辑：

- [summon_state_pure.h](file:///d:/P4can-universal-unlock/summon_state_pure.h)：`summonRoutePure()` 按车型/拓扑决定 CAN A/B 上 gear、DAS、SPR、transport 归属（[L25-L58](file:///d:/P4can-universal-unlock/summon_state_pure.h#L25-L58)）；R79 手动驾驶抑制与 TX 决策（[L233-L301](file:///d:/P4can-universal-unlock/summon_state_pure.h#L233-L301)）
- [runtime_gate_pure.h](file:///d:/P4can-universal-unlock/runtime_gate_pure.h)：AP/NOA/manual 状态判断；`nagEligibilityReasonPure()` 是 NAG 注入准入的纯函数（[L11-L58](file:///d:/P4can-universal-unlock/runtime_gate_pure.h#L11-L58)）
- [auto_blinker_pure.h](file:///d:/P4can-universal-unlock/auto_blinker_pure.h)：NOA session 与 cancel pause 状态结构

### 4.6 网络与 Web 层

#### p4_network.h — WiFi/Hosted 引导

[p4_network.h](file:///d:/P4can-universal-unlock/p4_network.h) 管理 ESP-Hosted（P4 通过板载 SDIO 连接 C6 协同处理器提供 WiFi/BLE）：

- `p4NetworkPrepare()`：配置 hosted 引脚（C6 EN/reset 在 GPIO54）
- `p4NetworkStartAp(ssid, password)`：启动软 AP，固定 IP `192.168.4.1`
- `p4NetworkAllowsBle()`：AP 首次启动成功后才放行 BLE（原子门控）

阶段枚举 `P4NetworkPhase`（[L6-L9](file:///d:/P4can-universal-unlock/p4_network.h#L6-L9)）：`NOT_STARTED → PINS_FAILED / WIFI_FAILED / ADDRESS_FAILED / AP_FAILED / READY`。

#### web_api.h — REST API + OTA + 仪表盘

[web_api.h](file:///d:/P4can-universal-unlock/web_api.h) 是最大的文件之一（约 6600+ 行），定义约 100 个 HTTP 端点、OTA 升级处理与嵌入式仪表盘服务。端点注册集中在 [L6575-L6684](file:///d:/P4can-universal-unlock/web_api.h#L6575-L6684)（详见 [第 7 节](#7-web-api-端点一览)）。

关键入口示例：
- `httpPedalMapSet`（[L18-L45](file:///d:/P4can-universal-unlock/web_api.h#L18-L45)）：设置踏板映射，运行时生效但不写 NVS，受车辆活动状态阻塞
- `httpNagConfig` / `nagCfgToJson`（[L47+](file:///d:/P4can-universal-unlock/web_api.h#L47)）：NAG 配置序列化

OTA 端点：`/update`（POST，带 `httpOtaUpload` 上传回调 + `httpOtaFinish` 完成回调）与 `/api/ota/status`。

仪表盘 HTML 经 gzip 压缩内嵌于 [index_html.h](file:///d:/P4can-universal-unlock/index_html.h)（PROGMEM），源码为 [dashboard_source.html](file:///d:/P4can-universal-unlock/dashboard_source.html)，中文变体在 [zh-CN/](file:///d:/P4can-universal-unlock/zh-CN)。

### 4.7 BLE 与安全层

S3XY 按键通过 BLE 连接，支持多设备注册、自动重连、安全配对。

`ble_keyboard.h` 用独立的 `bleKeyboard` 任务管理一把 BLE HID Boot 键盘（HID 服务 0x1812、Boot Keyboard Input 0x2A22）。键盘开关、自动重连、地址及最多 24 条 HID usage／修饰键动作绑定存于独立的 `blekbd` NVS；按下沿进入键盘自己的动作队列，由 `keyboard_actions.h` 派发车辆动作。独立的 `/keyboard` 页面和 `/keyboard.js` 只调用 `/api/keyboard/*`，包括 `enable`、`disable`、`auto`、`stats`、`scan`、`pair`、`connect`、`forget`、`binding` 和 `learn`。S3XY 与键盘仅通过共用 C6 BLE Host 的互斥锁串行化扫描、配对和连接；S3XY 重置保留键盘配对与绑定。需要配对码或只提供 HID Report Protocol 的键盘尚不支持；实板兼容性待验证。

| 文件 | 职责 |
| --- | --- |
| [s3xy_ble.h](file:///d:/P4can-universal-unlock/s3xy_ble.h) | S3XY BLE 子系统：多设备注册表、自动重连、link setup 阶段、BLE master 行为、车辆动作处理（[L7-L29](file:///d:/P4can-universal-unlock/s3xy_ble.h#L7-L29)）；服务/特征 UUID 与时序常量（[L31-L60](file:///d:/P4can-universal-unlock/s3xy_ble.h#L31-L60)） |
| [p4_ble_security.h](file:///d:/P4can-universal-unlock/p4_ble_security.h) | BLE 安全配置：禁用隐式 ATT 重试、bonding/SC/MITM、GAP 事件观测（[L54-L85](file:///d:/P4can-universal-unlock/p4_ble_security.h#L54-L85)）；安全客户端握手循环（[L139-L198](file:///d:/P4can-universal-unlock/p4_ble_security.h#L139-L198)） |
| [p4_ble_crypto.h](file:///d:/P4can-universal-unlock/p4_ble_crypto.h) | BLE 加密原语 |
| [s3xy_notify_pure.h](file:///d:/P4can-universal-unlock/s3xy_notify_pure.h) | S3XY 通知纯逻辑 |
| [src/p4_tinycrypt/](file:///d:/P4can-universal-unlock/src/p4_tinycrypt) | ECC（ECDH/ECDSA）实现：`ecc.c`、`ecc_dh.c`、`ecc_dsa.c` + ESP 移植层 `esp_tinycrypt_port.c` |
| [third_party/tinycrypt/](file:///d:/P4can-universal-unlock/third_party/tinycrypt) | tinycrypt 上游头文件（带 `LICENSE-ESP-IDF`、`UPSTREAM.json`） |

### 4.8 NVS 与设置持久化

| 文件 | 职责 |
| --- | --- |
| [nvs_checked.h](file:///d:/P4can-universal-unlock/nvs_checked.h) | 包装 `Preferences` API 的安全读写层（`CheckedPreferences`），所有配置 blob 持久化都走它 |
| [service_settings.h](file:///d:/P4can-universal-unlock/service_settings.h) | 服务模式设置 |
| [fsd_settings.h](file:///d:/P4can-universal-unlock/fsd_settings.h) | FSD 可视化设置 |
| [build_opt.h](file:///d:/P4can-universal-unlock/build_opt.h) | 编译期功能开关宏 |
| [pin_config.h](file:///d:/P4can-universal-unlock/pin_config.h) | 所有 GPIO 引脚定义（CAN TX/RX、hosted、按键等） |
| [feature_config_migration_pure.h](file:///d:/P4can-universal-unlock/feature_config_migration_pure.h) | 配置 schema 迁移（v1→v2→v3） |

`setup()` 中配置加载顺序（[.ino:L225-L244](file:///d:/P4can-universal-unlock/P4-CAN-Universal-v3.35.3.ino#L225-L244)）：`nvsSchemaRead` → 迁移 → `featureCfgLoad` / `fsdSettingsLoad` / `gearShiftConfigLoad` / `serviceSettingsLoad` / `lightingSettingsLoad` / `continuousApControlLoad` / `nagCfgLoad` / `summonCfgLoad` / `ulcCfgLoadAndMigrate` / `visionControlCfgLoad` / `countryOverrideCfgLoad` / `r79CfgLoad` / `s3xyAutoLoadConfig` / `canBusOffPersistenceLoad` / `preheatMenuLoad`。

### 4.9 子系统

#### automatic_shift/ — SmartShift 自动换挡

来自上游 `https://github.com/kl79613/P4Can-automatic-shifting`（commit `c61c90d`，见 [UPSTREAM.json](file:///d:/P4can-universal-unlock/automatic_shift/UPSTREAM.json)），适配项包括 TX 屏障、恢复失效、持久化配置、调度与 UI 集成。

| 文件 | 职责 |
| --- | --- |
| [gear_shift_pure.h](file:///d:/P4can-universal-unlock/automatic_shift/gear_shift_pure.h) | 纯逻辑核心：协议枚举（Auto/V12/V13V14）、目标挡位、执行状态（[L8-L19](file:///d:/P4can-universal-unlock/automatic_shift/gear_shift_pure.h#L8-L19)）；配置 schema 与校验（[L35-L58](file:///d:/P4can-universal-unlock/automatic_shift/gear_shift_pure.h#L35-L58)）；CAN 帧模板校验与编码（legacy `0x678` / Tesla `0x229`，[L123-L158](file:///d:/P4can-universal-unlock/automatic_shift/gear_shift_pure.h#L123-L158)）；执行引擎（[L321-L420](file:///d:/P4can-universal-unlock/automatic_shift/gear_shift_pure.h#L321-L420)） |
| [gear_shift_runtime.h](file:///d:/P4can-universal-unlock/automatic_shift/gear_shift_runtime.h) | 运行时：档案可用性门控（[L135-L143](file:///d:/P4can-universal-unlock/automatic_shift/gear_shift_runtime.h#L135-L143)）、`gearShiftTask` 服务循环（[L209-L338](file:///d:/P4can-universal-unlock/automatic_shift/gear_shift_runtime.h#L209-L338)） |
| [gear_shift_web.h](file:///d:/P4can-universal-unlock/automatic_shift/gear_shift_web.h) | `/api/smartshift/*` 状态序列化（[L30-L68](file:///d:/P4can-universal-unlock/automatic_shift/gear_shift_web.h#L30-L68)） |
| [gear_hint_display_pure.h](file:///d:/P4can-universal-unlock/automatic_shift/gear_hint_display_pure.h) / [v12 系列](file:///d:/P4can-universal-unlock/automatic_shift) | 挡位提示显示逻辑 |

#### lighting/ — 灯光

| 文件 | 职责 |
| --- | --- |
| [lighting_reference_pure.h](file:///d:/P4can-universal-unlock/lighting/lighting_reference_pure.h) | 灯光纯逻辑参考 |
| [lighting_runtime.h](file:///d:/P4can-universal-unlock/lighting/lighting_runtime.h) | `lightingTask` 运行时：观察 3 路 RX，AP 权限需驾驶员 PUSH，写 BODY `0x3E9`，可发 4 帧校验正确的 `0x249` PUSH；动态刹车用踏板输入 + D 挡 + 速度 >8 km/h |
| [lighting_web.h](file:///d:/P4can-universal-unlock/lighting/lighting_web.h) | `/api/lighting/*` |
| [README.md](file:///d:/P4can-universal-unlock/lighting/README.md) / [SOURCE.json](file:///d:/P4can-universal-unlock/lighting/SOURCE.json) | 子系统说明与上游源指纹 |

#### preheat — 电池预热

| 文件 | 职责 |
| --- | --- |
| [preheat_pure.h](file:///d:/P4can-universal-unlock/preheat_pure.h) | 预热纯逻辑：依赖 Vehicle/Body 总线上的 `0x082`/`0x212`/`0x241`/`0x252`/`0x2E1`/`0x332` 帧（见 [vehicle_profile.h:L193-L216](file:///d:/P4can-universal-unlock/vehicle_profile.h#L193-L216) 的总线解析注释） |
| [preheat_runtime.h](file:///d:/P4can-universal-unlock/preheat_runtime.h) | 预热运行时，含 `preheatRuntimeResetUnderTxBarrier`（恢复时复位） |

#### r79_timing — R79 时序捕获与分析

| 文件 | 职责 |
| --- | --- |
| [r79_timing_capture.h](file:///d:/P4can-universal-unlock/r79_timing_capture.h) / [_pure.h](file:///d:/P4can-universal-unlock/r79_timing_capture_pure.h) | R79 帧时序捕获（RX/TX 时间戳），用于诊断 R79 注入问题 |
| [r79_timing_driver.h](file:///d:/P4can-universal-unlock/r79_timing_driver.h) | 与定制 TWAI 驱动的时序集成（通过 `P4_R79_TIMING_*` 宏接入，见 [.ino:L46-L50](file:///d:/P4can-universal-unlock/P4-CAN-Universal-v3.35.3.ino#L46-L50)） |
| [r79_timing_web.h](file:///d:/P4can-universal-unlock/r79_timing_web.h) | `/api/r79/timing/*`（status/start/stop/csv） |

主文件在 `#include` 前定义了 `P4_R79_TIMING_RX/TX_BEGIN/TX_END/GATE_REJECTED` 宏，把驱动层事件桥接到时序捕获模块。

#### 其他捕获子系统

| 文件 | 职责 |
| --- | --- |
| [can_research_capture.h](file:///d:/P4can-universal-unlock/can_research_capture.h) / [_pure.h](file:///d:/P4can-universal-unlock/can_research_capture_pure.h) | CAN 研究捕获（LAB 模式下录制流量，导出 CSV），仅 `labMenuEnabled` 时分配资源 |
| [driver_monitor_capture.h](file:///d:/P4can-universal-unlock/driver_monitor_capture.h) / [_pure.h](file:///d:/P4can-universal-unlock/driver_monitor_capture_pure.h) | 驾驶员监控捕获 |

---

## 5. 关键数据结构与函数

### 5.1 核心数据结构

| 结构 | 位置 | 说明 |
| --- | --- | --- |
| `VehicleProfileSpec` | [vehicle_profile.h:L28-L33](file:///d:/P4can-universal-unlock/vehicle_profile.h#L28-L33) | 档案规格（id/name/默认拓扑/默认转向） |
| `CanFrame` | [p4_can.h:L82-L87](file:///d:/P4can-universal-unlock/p4_can.h#L82-L87) | 通用 CAN 帧（id/dlc/data/bus），bus 保留物理来源 |
| `NagConfig` | [can_core.h:L793+](file:///d:/P4can-universal-unlock/can_core.h#L793) | NAG 配置（mode/targetId/torque 表/HO rate 等） |
| `BootHardReinitEvent` | [can_core.h:L32-L37](file:///d:/P4can-universal-unlock/can_core.h#L32-L37) | 硬重初始化事件 |
| `p4_twai_rx_item_t` / `p4_twai_rx_boundary_t` | [p4_twai_driver.c:L114-L159](file:///d:/P4can-universal-unlock/p4_twai_driver.c#L114-L159) | 驱动层 RX 项与 MUX1 边界 |
| `CheckedPreferences` | [nvs_checked.h](file:///d:/P4can-universal-unlock/nvs_checked.h) | NVS 安全读写封装 |
| `JsonWriterArduino` | [json_writer_arduino.h](file:///d:/P4can-universal-unlock/json_writer_arduino.h) | 无堆碎片的 JSON 序列化器（Web API 大量使用） |

### 5.2 关键全局状态（p4_can.h）

[p4_can.h:L40-L57](file:///d:/P4can-universal-unlock/p4_can.h#L40-L57) 维护每路总线的 `volatile` 计数器：`p4CanOnline` / `p4CanRxCount` / `p4CanTxAccepted` / `p4CanTxRejected` / `p4CanBusOffCount` / `p4CanMissed` / `p4CanOverrun` / `p4CanTec` / `p4CanRec` / `p4CanRecoveries` 等，供诊断与 Web `/api/system/stats` 读取。

`p4CanReadinessMask()`（[L72-L75](file:///d:/P4can-universal-unlock/p4_can.h#L72-L75)）返回 4 位掩码（bus0/bus1/bus2 + extraFresh），是功能 TX 准入的总线就绪判据。

### 5.3 关键函数索引

| 函数 | 位置 | 职责 |
| --- | --- | --- |
| `setup()` | [.ino:L102](file:///d:/P4can-universal-unlock/P4-CAN-Universal-v3.35.3.ino#L102) | 固件入口 |
| `p4CanInstall()` | [p4_can.h:L89](file:///d:/P4can-universal-unlock/p4_can.h#L89) | 安装 TWAI 控制器 |
| `p4CanReadFrame()` | [p4_can.h:L223](file:///d:/P4can-universal-unlock/p4_can.h#L223) | 读取并转换 `CanFrame` |
| `p4CanSendFrame()` / `p4CanSendB()` | [p4_can.h:L223+](file:///d:/P4can-universal-unlock/p4_can.h#L223) | 发送（含路由/校验/R79 优先级/MUX1 路径） |
| `canTxTwaiTransmitValidated()` | [can_core.h:L373](file:///d:/P4can-universal-unlock/can_core.h#L373) | 功能层 TX 准入 |
| `invalidateCanTxStateInternal()` | [can_runtime.h:L24](file:///d:/P4can-universal-unlock/can_runtime.h#L24) | 总线恢复状态失效 |
| `recoveryStartCanTasks()` | [can_runtime.h:L1171](file:///d:/P4can-universal-unlock/can_runtime.h#L1171) | 启动 CAN RX 任务 |
| `vehicleProfileLoadFromNvs()` | [vehicle_profile.h:L432](file:///d:/P4can-universal-unlock/vehicle_profile.h#L432) | 加载档案 |
| `summonRoutePure()` | [summon_state_pure.h:L25](file:///d:/P4can-universal-unlock/summon_state_pure.h#L25) | Summon 路由决策 |
| `nagEligibilityReasonPure()` | [runtime_gate_pure.h:L11](file:///d:/P4can-universal-unlock/runtime_gate_pure.h#L11) | NAG 准入判断 |
| `p4NetworkStartAp()` | [p4_network.h:L49](file:///d:/P4can-universal-unlock/p4_network.h#L49) | 启动 WiFi AP |
| `restartP4CanSafely()` | （can_runtime.h） | 关键任务创建失败时安全重启 |

### 5.4 车辆动作函数清单（S3XY / 按键可触发）

这一层是「输入 → 动作 → CAN 派发」的**动作层**，与输入源完全解耦：BLE S3XY 按键、Web 仪表盘、以及自定义 GPIO 按键都能调用同一套函数，自动复用 CAN 注入、TX barrier、profile 门控、NVS 持久化与日志。所有 `*FromButton` 函数在 [p4can_forward.h](file:///d:/P4can-universal-unlock/p4can_forward.h) 中声明为外部可调用。

#### 5.4.1 S3XY 动作枚举 → 函数映射

16 个动作枚举定义于 [s3xy_ble.h:L93-L111](file:///d:/P4can-universal-unlock/s3xy_ble.h#L93-L111)，由 mapper 任务在 [s3xy_ble.h:L3246-L3270](file:///d:/P4can-universal-unlock/s3xy_ble.h#L3246-L3270) 统一分发。动作还受 `s3xyActionSupportedForCurrentProfile()`（[s3xy_ble.h:L394-L403](file:///d:/P4can-universal-unlock/s3xy_ble.h#L394-L403)）的 profile 门控。

| 枚举 | 含义 | 调用函数 | 返回 |
| --- | --- | --- | --- |
| `S3XY_ACTION_NOA_CANCEL` (1) | 取消 NOA / 暂停自动转向灯 | `handleS3xySingleAction()` | void |
| `S3XY_ACTION_ACCEL_MODE_TOGGLE` (2) | 加速模式切换 CHILL↔SPORT | `requestPedalMapToggleFromButton()` | void |
| `S3XY_ACTION_PERFORMANCE_MODE` (10) | 切到 Performance 模式 | `requestPedalMapPerformanceFromButton()` | void |
| `S3XY_ACTION_TLSSC_TOGGLE` (8) | TLSSC 开/关 | `toggleTlsscEnabledFromButton()` | void |
| `S3XY_ACTION_AUTO_BLINKER_TOGGLE` (9) | 自动转向灯开/关 | `toggleAutoBlinkerEnabledFromButton()` | void |
| `S3XY_ACTION_FSD_VISUALISATION` (14) | FSD 可视化开/关 | `toggleFsdSettingsFromButton()` | bool |
| `S3XY_ACTION_AP_LEFT_LANE_CHANGE` (16) | AP 向左变道 | `requestApLaneChangeFromButton(1)` | bool |
| `S3XY_ACTION_AP_RIGHT_LANE_CHANGE` (15) | AP 向右变道 | `requestApLaneChangeFromButton(2)` | bool |
| `S3XY_ACTION_LEFT_BLINKER` (11) | 左转向灯脉冲 | `requestTurnSignalPulseFromButton(1)` | bool |
| `S3XY_ACTION_RIGHT_BLINKER` (12) | 右转向灯脉冲 | `requestTurnSignalPulseFromButton(2)` | bool |
| `S3XY_ACTION_BATTERY_PREHEAT` (13) | 电池预热开/关 | `togglePreheatEnabledFromButton()` | void |
| `S3XY_ACTION_RESEARCH_CAPTURE_A` (4) | 研究抓包打标记 A | `researchCaptureRequest(LABEL_A)` | bool |
| `S3XY_ACTION_RESEARCH_CAPTURE_B` (5) | 研究抓包打标记 B | `researchCaptureRequest(LABEL_B)` | bool |
| `S3XY_ACTION_RESEARCH_CAPTURE_C` (3) | 研究抓包打标记 C | `researchCaptureRequest(LABEL_C)` | bool |
| `S3XY_ACTION_RESEARCH_CAPTURE_D` (6) | 研究抓包打标记 D | `researchCaptureRequest(LABEL_D)` | bool |
| `S3XY_ACTION_RESEARCH_CAPTURE_RESET` (7) | 研究抓包复位 | `researchCaptureReset()` | void |

#### 5.4.2 按钮触发层函数（`*FromButton` 家族）

任意输入源可直接调用的入口：

| # | 函数 | 位置 | 车辆动作 | 关键门控 / 涉及 CAN |
| --- | --- | --- | --- | --- |
| 1 | `handleS3xySingleAction()` | [vehicle_logic.h:L1029](file:///d:/P4can-universal-unlock/vehicle_logic.h#L1029) | 取消 NOA / 暂停自动转向灯（ULC snooze） | 需 NOA 状态有效 + 0x24A 新鲜度，否则 BLOCKED |
| 2 | `requestPedalMapToggleFromButton()` | [vehicle_logic.h:L1911](file:///d:/P4can-universal-unlock/vehicle_logic.h#L1911) | CHILL↔SPORT 循环切换（Performance→CHILL） | 需 0x334 原厂帧新鲜 + 非 AP + 非 Summon + profile 支持 |
| 3 | `requestPedalMapPerformanceFromButton()` | [vehicle_logic.h:L1927](file:///d:/P4can-universal-unlock/vehicle_logic.h#L1927) | 直接切到 Performance | 同上 |
| 4 | `toggleTlsscEnabledFromButton()` | [vehicle_logic.h:L4795](file:///d:/P4can-universal-unlock/vehicle_logic.h#L4795) | TLSSC 总开关翻转并持久化 | 调 `setTlsscEnabled(!enabled, true)`，持久化失败记日志 |
| 5 | `toggleAutoBlinkerEnabledFromButton()` | [vehicle_logic.h:L4805](file:///d:/P4can-universal-unlock/vehicle_logic.h#L4805) | 自动转向灯总开关翻转并持久化 | 调 `setAutoBlinkerEnabled(!enabled, true)`，profile 不支持则拒绝 |
| 6 | `toggleFsdSettingsFromButton()` | [fsd_settings.h:L29](file:///d:/P4can-universal-unlock/fsd_settings.h#L29) | FSD 可视化主开关翻转并持久化 | 取 `canTxBarrierMutex`；观察 0x3FD（CHASSIS），写 `UI_enableFullSelfDriving` |
| 7 | `requestTurnSignalPulseFromButton(uint8_t dir)` | [vehicle_logic.h:L4819](file:///d:/P4can-universal-unlock/vehicle_logic.h#L4819) | 转向灯脉冲（dir=1 左 / 2 右），与自动转向灯状态解耦 | stalk 车型等空闲 0x249；stalkless 走 0x3C2；需变体已确定 |
| 8 | `requestApLaneChangeFromButton(uint8_t dir)` | [vehicle_logic.h:L4839](file:///d:/P4can-universal-unlock/vehicle_logic.h#L4839) | AP 自动变道（dir=1 左 / 2 右） | **仅 stalk 车型**；源 `BLINKER_TX_SOURCE_S3XY_AP_PURE` 走 `requestBlinkerTx` |
| 9 | `togglePreheatEnabledFromButton()` | [preheat_runtime.h:L554](file:///d:/P4can-universal-unlock/preheat_runtime.h#L554) | 电池预热开/关，与仪表盘同一引擎标志 | 取 `PreheatSettingsLock`；非维护模式 + profile 支持；调 `preheatSetEnabledLocked` |
| 10 | `researchCaptureRequest(uint8_t labelSlot)` | [can_research_capture.h:L1246](file:///d:/P4can-universal-unlock/can_research_capture.h#L1246) | 研究抓包打语义标记 A/B/C/D | 需缓冲区就绪、非快照/导出忙碌；RAW_AUTO_ALC 下 A/B 被自动逻辑占用 |
| 11 | `researchCaptureReset()` | [can_research_capture.h:L1489](file:///d:/P4can-universal-unlock/can_research_capture.h#L1489) | 清空研究抓包缓冲区与统计 | — |

#### 5.4.3 底层核心动作函数（被 `*FromButton` 调用，真正发 CAN）

| # | 函数 | 位置 | 作用 | 涉及的 CAN / 机制 |
| --- | --- | --- | --- | --- |
| 1 | `requestPedalMapMode(targetRaw, sourceLabel)` | [vehicle_logic.h:L1848](file:///d:/P4can-universal-unlock/vehicle_logic.h#L1848) | 请求并立即发送踏板图模式；`STOCK` 为释放覆盖（绕过门控，始终安全） | 读/覆盖 0x334；门控：0x334 新鲜 / 非 AP / 非 Summon / `canTxBarrier` |
| 2 | `pedalMapTransmitImmediateFromCache(targetRaw)` | [p4can_forward.h:L193](file:///d:/P4can-universal-unlock/p4can_forward.h#L193) | 踏板图模式的实际 CAN 立即发送（从缓存） | 0x334 立即注入 |
| 3 | `setTlsscEnabled(enabled, persist)` | [p4can_forward.h:L195](file:///d:/P4can-universal-unlock/p4can_forward.h#L195) | TLSSC 启用设置与持久化核心 | CAN-B 发送（`tlsscTransmitGuarded` → `p4CanSendB`），NVS 保存 |
| 4 | `setAutoBlinkerEnabled(enabled, persist)` | [p4can_forward.h:L196](file:///d:/P4can-universal-unlock/p4can_forward.h#L196) | 自动转向灯启用设置与持久化核心 | 切换后调 `evaluateAutoBlinker()` |
| 5 | `handleAutoBlinkerCancelToggle(source, edgeTriggered)` | [vehicle_logic.h:L955](file:///d:/P4can-universal-unlock/vehicle_logic.h#L955) | NOA 取消 / 自动转向灯暂停-恢复状态机（source=1 S3XY / 2 门） | 0x24A 新鲜度门控；发 `UI_ulcSnooze`；纯逻辑 `autoBlinkerCancelTogglePure` |
| 6 | `requestBlinkerTx(dir, source, token, now)` | （vehicle_logic.h，被 7/8 调用） | 转向灯/变道请求的实际发送核心，带事件 token 防重复 | 0x249 / 0x3C2 转向灯帧 |
| 7 | `preheatSetEnabledLocked(enabled)` | （preheat_runtime.h） | 预热启用核心，写 NVS + 翻转引擎标志 | TX 目标 0x082（UI_tripPlanning），读 0x332 等热管理帧 |
| 8 | `fsdSettingsSave(enabled, values, suspendAp)` | [fsd_settings.h:L22](file:///d:/P4can-universal-unlock/fsd_settings.h#L22) | FSD 可视化设置持久化核心 | 观察 0x3FD（CHASSIS），写 `UI_enableFullSelfDriving` |

> 做自定义 GPIO 物理按键时，只需调用 5.4.2 的 11 个 `*FromButton` 函数（或通过 `s3xyRunMappedAction()` 走枚举映射），即可复用整条现成管线，无需触碰底层 CAN 发送与门控。返回 `bool` 的函数可用来驱动按键的 LED 反馈（成功/被门控拒绝）。

---

## 6. 功能模块清单

下表汇总各功能与其实现文件、门控依赖：

| 功能 | 实现文件 | 门控（档案/拓扑） |
| --- | --- | --- |
| Nag-killer（Torque） | [can_core.h](file:///d:/P4can-universal-unlock/can_core.h) NAG 配置 + [vehicle_logic.h](file:///d:/P4can-universal-unlock/vehicle_logic.h) | `activeProfileNagTorqueSupported` |
| Nag-killer（TSL9） | [tsl9_input_scheduler_pure.h](file:///d:/P4can-universal-unlock/tsl9_input_scheduler_pure.h)、[tsl9_hands_on_0x399_pure.h](file:///d:/P4can-universal-unlock/tsl9_hands_on_0x399_pure.h) | `activeProfileNagTsl9Supported` |
| Advanced EAP / Auto Blinker | [auto_blinker_pure.h](file:///d:/P4can-universal-unlock/auto_blinker_pure.h) | `activeProfileAdvancedEapSupported` |
| EU R79 Unlock | [vehicle_logic.h](file:///d:/P4can-universal-unlock/vehicle_logic.h)、[r79_fixed_policy_pure.h](file:///d:/P4can-universal-unlock/r79_fixed_policy_pure.h)、[r79_dms_composition_pure.h](file:///d:/P4can-universal-unlock/r79_dms_composition_pure.h) | `activeProfileEuUnlockSupported` |
| Summon Unlock | [summon_state_pure.h](file:///d:/P4can-universal-unlock/summon_state_pure.h)、[vehicle_logic.h](file:///d:/P4can-universal-unlock/vehicle_logic.h) | `activeProfileEuUnlockSupported` |
| TLSSC | `summonCfg*`（vehicle_logic / web_api） | Summon 路由 |
| Continuous AP | [continuous_ap_fsm_pure.h](file:///d:/P4can-universal-unlock/continuous_ap_fsm_pure.h)、[continuous_ap_runtime.h](file:///d:/P4can-universal-unlock/continuous_ap_runtime.h) | — |
| ISA Suppression | [isa_suppression_pure.h](file:///d:/P4can-universal-unlock/isa_suppression_pure.h) | `activeProfileIsaSuppressionSupported` |
| Country/Map Spoof | [country_override_pure.h](file:///d:/P4can-universal-unlock/country_override_pure.h) | — |
| Vision Speed Control | [vision_speed_control_pure.h](file:///d:/P4can-universal-unlock/vision_speed_control_pure.h) | — |
| Pedal Map | [pedal_map_session_pure.h](file:///d:/P4can-universal-unlock/pedal_map_session_pure.h) | `activeProfilePedalMapSupported` |
| ULC | [ulc_compositor_pure.h](file:///d:/P4can-universal-unlock/ulc_compositor_pure.h) | `activeProfileUlcNoConfirmSupported` |
| Mode H（人机交互变体） | [mode_h_pure.h](file:///d:/P4can-universal-unlock/mode_h_pure.h)、[mode_h_runtime.h](file:///d:/P4can-universal-unlock/mode_h_runtime.h) | NAG 变体 |
| DAS 状态 | [das_status_pure.h](file:///d:/P4can-universal-unlock/das_status_pure.h)、[ap_display_hold_pure.h](file:///d:/P4can-universal-unlock/ap_display_hold_pure.h) | — |
| Auto Lane Change | [auto_lane_change_enable_pure.h](file:///d:/P4can-universal-unlock/auto_lane_change_enable_pure.h) | — |
| S3XY BLE Buttons | [s3xy_ble.h](file:///d:/P4can-universal-unlock/s3xy_ble.h) | `s3xyBluetoothEnabled` |
| SmartShift | [automatic_shift/](file:///d:/P4can-universal-unlock/automatic_shift) | 档案可用性门控 |
| Lighting | [lighting/](file:///d:/P4can-universal-unlock/lighting) | 实验性 |
| Battery Preheat | [preheat_pure.h](file:///d:/P4can-universal-unlock/preheat_pure.h)、[preheat_runtime.h](file:///d:/P4can-universal-unlock/preheat_runtime.h) | `activeProfilePreheatSupported` |
| Driver Monitoring Capture | [driver_monitor_capture*.h](file:///d:/P4can-universal-unlock/driver_monitor_capture.h) | LAB 模式 |
| CAN Research Capture | [can_research_capture*.h](file:///d:/P4can-universal-unlock/can_research_capture.h) | LAB 模式 |
| Service Mode | [service_settings.h](file:///d:/P4can-universal-unlock/service_settings.h) | 单发无重试 |
| FSD Visualization | [fsd_settings.h](file:///d:/P4can-universal-unlock/fsd_settings.h) | 实验性 |
| 固定点运算 | [fixed_point_pure.h](file:///d:/P4can-universal-unlock/fixed_point_pure.h) | 工具 |
| 文本格式化 | [text_format_pure.h](file:///d:/P4can-universal-unlock/text_format_pure.h)、[text_format_arduino.h](file:///d:/P4can-universal-unlock/text_format_arduino.h) | 工具 |

---

## 7. Web API 端点一览

端点集中注册于 [web_api.h:L6575-L6684](file:///d:/P4can-universal-unlock/web_api.h#L6575-L6684)。按功能分组：

| 分组 | 端点 |
| --- | --- |
| 静态资源 | `GET /`、`GET /apple-touch-icon.png`、`GET /fonts/geist-lab.woff2`、`GET /fonts/geist-mono-lab.woff2` |
| 档案 | `GET /api/profile/status`、`POST /api/profile/select` |
| 系统 | `POST /api/system/factory-reset`、`POST /api/system/reset-nvs-keep-ble`、`POST /api/system/reboot`、`GET/POST /api/system/can-gpio`、`GET /api/system/stats`、`GET /api/system/boot-capture.csv`、`GET /api/system/can-errors.json` |
| WiFi | `GET /api/wifi/status`、`POST /api/wifi/apply` |
| OTA | `GET /api/ota/status`、`POST /update` |
| 仪表盘快照 | `GET /api/snapshot` |
| 车辆遥测 | `GET /api/telemetry` |
| Lighting | `GET /api/lighting/stats`、`POST /api/lighting/update` |
| Service Mode | `GET /api/service-mode/stats`、`POST /api/service-mode/enter`、`POST /api/service-mode/restore` |
| SmartShift | `GET /api/smartshift/stats`、`POST /api/smartshift/update` |
| FSD | `GET /api/fsd/stats`、`POST /api/fsd/update` |
| NAG | `GET /api/nag/config`、`GET /api/nag/stats`、`POST /api/nag/mode`、`POST /api/nag/h-variant`、`POST /api/nag/update`、`POST /api/nag/reset`、`GET/POST /api/nag/h-profile/*` |
| Driver Monitoring | `GET/POST /api/driver-monitoring/config` |
| Continuous AP | `GET/POST /api/continuous-ap/config` |
| ISA | `GET/POST /api/isa-suppression/config` |
| Summon | `GET /api/summon/stats`、`POST /api/summon/tlssc-enable`、`/tlssc-disable`、`/tlssc-highway-gate`、`/tlssc-noa-block` |
| BlinkA | `GET /api/blinkA/stats`、`POST /api/blinkA/enable`、`/disable`、`/delay`、`/timing`、`/tx-mode` |
| LAB | `GET/POST /api/lab/driver-window/*`、`/api/lab/summon-heartbeat/*`、`/api/lab/auto-lane-change/*`、`/api/lab/vision-control/*`、`/api/lab/country/*` |
| Features | `GET /api/features/status`、`POST /api/features/lab`、`/preheat`、`/door-cancel`、`/ap-drive-profile`、`/s3xy` |
| Preheat | `GET /api/preheat/stats`、`POST /api/preheat/set` |
| DAS | `GET /api/das/stats` |
| R79 | `GET /api/r79/stats`、`POST /api/r79/update`、`GET/POST /api/r79/ap-control/*`、`GET/POST /api/r79/timing/*`、`GET /api/r79/timing/csv` |
| ULC | `GET /api/ulc/stats`、`POST /api/ulc/update` |
| Vision Control | `GET/POST /api/vision-control/*` |
| Country | `GET/POST /api/country/*` |
| Research Capture | `/api/researchcapture/stats`、`/start`、`/labels`、`/config`、`/mode`、`/reset`、`/log.csv` |
| Driver Monitor | `/api/drivermonitor/stats`、`/start`、`/reset`、`/log.csv` |
| Pedal Map | `GET /api/pedalmap/stats`、`POST /api/pedalmap/set` |

> 部分端点受 `labMenuEnabled` 或功能支持谓词门控，未启用时不会注册或返回 409。

---

## 8. 依赖关系图

### 8.1 源码层依赖（主翻译单元 include 链）

```
P4-CAN-Universal-v3.35.3.ino
├── Arduino / WiFi / WebServer / Preferences / nvs_flash / freertos / BLE*
├── driver/twai.h  ── 定制 TWAI（p4_twai_driver.c / p4_twai_hal_v1.c 补丁）
├── pin_config.h
├── serial_diag.h
├── index_html.h / lab_fonts.h / dashboard_icon.h   （PROGMEM 资源）
├── p4_twai_diag.h / p4_twai_error_decode_pure.h / can_error_hooks.h
├── vehicle_profile.h ──┬── ulc_compositor_pure.h
│                       └── tsl9_hands_on_0x399_pure.h
├── r79_timing_capture.h（P4_R79_TIMING_* 宏桥接）
├── p4_can.h ── p4_twai_priority.h / can_gpio_pure.h / r79_timing_capture_pure.h / p4_can_mode_pure.h
├── can_gpio_runtime.h / r79_timing_driver.h
├── esp32-hal-hosted.h / p4_network.h
├── 功能纯逻辑（summon_state / auto_blinker / runtime_gate / can_task_diagnostics /
│              can_research_capture / das_status / ap_display_hold / mode_h / pedal_map /
│              ulc_compositor / feature_config_migration / can_busoff_persistence /
│              auto_lane_change_enable / country_override / nvs_keep_ble_reset /
│              tsl9_input_scheduler / driver_window_lab / preheat / driver_monitor_capture /
│              r79_fixed_policy / r79_dms_composition / tsl9_hands_on_0x399 / fixed_point）
├── text_format_arduino.h / json_writer_arduino.h
├── continuous_ap_fsm_pure.h → p4can_core_state.h → p4can_forward.h
├── can_usb_logger.h / can_research_capture.h / driver_monitor_capture.h
├── s3xy_ble.h ── p4_ble_security.h / p4_ble_crypto.h / src/p4_tinycrypt/*
├── can_core.h / can_busoff_persistence.h / vehicle_logic.h
├── automatic_shift/gear_shift_runtime.h
├── continuous_ap_runtime.h / preheat_runtime.h / lighting/lighting_runtime.h
├── web_api.h ── r79_timing_web.h / can_error_diag_macros.h / text_format_arduino.h
└── can_runtime.h / can_usb_logger_task.h
```

### 8.2 外部依赖

| 依赖 | 用途 | 版本/来源 |
| --- | --- | --- |
| Arduino-ESP32 核心 | 框架 | 3.3.12（board `esp32:esp32:esp32p4`） |
| ESP-IDF TWAI | CAN 控制器驱动 | 随核心，已定制补丁 |
| ESP-Hosted | P4↔C6 WiFi/BLE | 随核心 |
| tinycrypt | BLE ECC（ECDH/ECDSA） | 上游头文件 vendored 于 `third_party/tinycrypt/`，实现于 `src/p4_tinycrypt/` |
| ArduinoJson（无） | — | 项目自实现 `JsonWriterArduino`，不依赖第三方 JSON 库 |
| Python 3 | 构建/校验脚本 | `tools/*.py`、`tests/*.py` |
| arduino-cli | 编译 | `Compile-P4-Variants.ps1` 调用 |
| Node.js | 仪表盘测试 | `tests/*.js` |

### 8.3 基线指纹文件

根目录下的 JSON 文件用于校验 vendored/补丁代码与上游一致：

| 文件 | 用途 |
| --- | --- |
| [SOURCE_BASELINE.json](file:///d:/P4can-universal-unlock/SOURCE_BASELINE.json) | 源码基线指纹 |
| [DIAGNOSTIC_BASELINE.json](file:///d:/P4can-universal-unlock/DIAGNOSTIC_BASELINE.json) | 诊断输出基线 |
| [P4_TWAI_SOURCE.json](file:///d:/P4can-universal-unlock/P4_TWAI_SOURCE.json) | 定制 TWAI 源指纹 |
| [P4_TWAI_DRIVER_SOURCE.json](file:///d:/P4can-universal-unlock/P4_TWAI_DRIVER_SOURCE.json) | 驱动补丁指纹 |
| [PREHEAT_SOURCE.json](file:///d:/P4can-universal-unlock/PREHEAT_SOURCE.json) | 预热子系统源指纹 |

校验脚本：[tools/verify_p4_twai.py](file:///d:/P4can-universal-unlock/tools/verify_p4_twai.py)、[tools/verify_p4_crypto.py](file:///d:/P4can-universal-unlock/tools/verify_p4_crypto.py)。

---

## 9. 构建与烧录

### 9.1 环境要求

- **Arduino-ESP32 3.3.12**（board package `esp32:esp32`）
- **arduino-cli**（用于命令行批量编译）
- **Python 3**（构建辅助脚本）
- 可选：Node.js（仪表盘前端测试）

### 9.2 Arduino IDE 单变体编译

按 [README.md:L86-L105](file:///d:/P4can-universal-unlock/README.md#L86-L105)：

- Board：`ESP32P4 Dev Module`
- Flash size：`16MB (128Mb)`，对应当前果云 ESP32-P4-WIFI6 V1.3 的 16 MiB 外置 Flash；板卡器件和 USB 限制见 [BOARD_HARDWARE.md](BOARD_HARDWARE.md)
- Partition scheme：`app3M_fat9M_16MB`（两个 3 MiB OTA 应用槽，9.875 MiB FAT 分区）
- PSRAM：enabled
- USB mode：Hardware CDC/JTAG
- CDC on boot：enabled
- Chip variant：用户提供的 V1.3 板卡说明指向 `prev3`（V1.X）；仍应以实物 P4 芯片 Revision 核实，V3.X 才选 `postv3`

postv3 FQBN：
```
esp32:esp32:esp32p4:ChipVariant=postv3,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=enabled,USBMode=hwcdc,CDCOnBoot=cdc,FlashMode=qio
```

### 9.3 批量编译四变体

项目提供 [Compile-P4-Variants.ps1](file:///d:/P4can-universal-unlock/Compile-P4-Variants.ps1)（及 `.cmd` 包装）一次性编译 4 个变体：

| 变体 | Chip | 语言 |
| --- | --- | --- |
| `postv3` | REV3.X | 英文 |
| `prev3` | REV1.X | 英文 |
| `postv3.zh-CN` | REV3.X | 中文 |
| `prev3.zh-CN` | REV1.X | 中文 |

中文变体在隔离副本中嵌入 `zh-CN/dashboard_source.zh-CN.html` 后编译。项目目录名和主 `.ino` 文件名不一致时，英文变体也会创建同名的 Arduino 草图目录再编译。 [草图准备脚本](tools/prepare_chinese_build.py)

运行（PowerShell）：
```powershell
.\Compile-P4-Variants.ps1          # 编译全部 4 变体
.\Compile-P4-Variants.ps1 -DryRun  # 仅打印计划，不编译
```

产物输出到 `Final-Build/`，每个变体生成两个文件：
- `<name>.OTA.<REV>.bin` — OTA 升级用应用固件
- `<name>.FULLFLASH.<REV>.merged.bin` — 全量烧录合并固件

### 9.4 仪表盘构建

- [tools/build_dashboard.py](file:///d:/P4can-universal-unlock/tools/build_dashboard.py)：从 `dashboard_source.html` 生成 demo 与内嵌资源
- [tools/embed_dashboard.py](file:///d:/P4can-universal-unlock/tools/embed_dashboard.py)：把 HTML gzip 后嵌入 `index_html.h`

### 9.5 烧录

- **首次/全量**：用 `FULLFLASH.*.merged.bin` 通过 esptool/Arduino IDE 烧录
- **OTA**：设备启动 WiFi AP（`192.168.4.1`）后，在仪表盘上传 `OTA.*.bin` 到 `/update`

### 9.6 硬件接线

标准 3/Y（[README.md:L49-L55](file:///d:/P4can-universal-unlock/README.md#L49-L55)）：

| 物理总线 | 控制器 | TX | RX |
| --- | --- | --- | --- |
| CAN 1 BODY | CAN 1 | GPIO20 | GPIO21 |
| CAN 2 CHASSIS | CAN 2 | GPIO22 | GPIO23 |
| CAN 3 PARTY | CAN 3 | GPIO26 | GPIO27 |

Model YL（2026 年 4 月后）：CAN1=VH、CAN2=BODY、CAN3=PARTY。推荐移除 120Ω 终端电阻并启用 SN65HVD230 高速模式。

---

## 10. 测试体系

测试位于 [tests/](file:///d:/P4can-universal-unlock/tests)，按语言分三类，核心策略是**把纯逻辑放到宿主机验证**。

### 10.1 C++ 宿主机测试（`test_*.cpp`）

用 host C++ 编译器编译，提供桩头文件模拟 Arduino/ESP-IDF：

- 桩头：[tests/fakes/driver/twai.h](file:///d:/P4can-universal-unlock/tests/fakes/driver/twai.h)、[tests/fakes/soc/soc_caps.h](file:///d:/P4can-universal-unlock/tests/fakes/soc/soc_caps.h)、[tests/r79_timing_fakes/](file:///d:/P4can-universal-unlock/tests/r79_timing_fakes)（含 `Arduino.h`、`esp_timer.h` 等）、[tests/p4_tinycrypt_fakes/](file:///d:/P4can-universal-unlock/tests/p4_tinycrypt_fakes)
- 典型：[test_p4.cpp](file:///d:/P4can-universal-unlock/tests/test_p4.cpp) 自定义 `millis()/delay()` 假时间，用 `traceRx/traceBegin/traceEnd/traceGate` 追踪 R79 时序门控行为（见 [L1-L30](file:///d:/P4can-universal-unlock/tests/test_p4.cpp#L1-L30)）

主要覆盖组：CAN GPIO、CAN 错误 journal/export、R79 时序捕获、预热、灯光、网络、FSD 设置、服务设置、SmartShift 适配、tinycrypt 等。

### 10.2 Python 测试（`test_*.py`）

覆盖端到端/集成场景：TWAI 链路、加密生命周期、变体构建打包、仪表盘渲染、R79 各类调度/权限/队列场景、S3XY 配对/安全、车辆上下文等。例如 [tests/diagnostic_inverse.py](file:///d:/P4can-universal-unlock/tests/diagnostic_inverse.py) 配合 `tests/fixtures/diagnostic_v*.json` 做诊断反向校验。

### 10.3 JavaScript 测试（`test_*.js`）

仪表盘 UI 测试：[test_dashboard.js](file:///d:/P4can-universal-unlock/tests/test_dashboard.js)、[test_dashboard_layout.js](file:///d:/P4can-universal-unlock/tests/test_dashboard_layout.js)、[test_can_gpio_dashboard.js](file:///d:/P4can-universal-unlock/tests/test_can_gpio_dashboard.js)、[test_r79_timing_dashboard.js](file:///d:/P4can-universal-unlock/tests/test_r79_timing_dashboard.js) 等，配合 [tests/render_dashboard.py](file:///d:/P4can-universal-unlock/tests/render_dashboard.py)。

### 10.4 测试数据

- [tests/fixtures/](file:///d:/P4can-universal-unlock/tests/fixtures)：golden 数据（`diagnostic_v*_inverse.json`、`settings_v3291_reference.html`、`tinycrypt_v555/` 上游快照等）
- 断言风格：C++ 用 `assert`，Python/JS 用各自框架。

---

## 11. 启动流程与时序

`setup()` 的完整执行顺序（关键节点）：

```
setup()
 ├─ p4TwaiDiagInit(diagnosticBootId)        # 诊断初始化
 ├─ canDiagInit(diagnosticBootId)
 ├─ Serial.begin(115200)
 ├─ p4NetworkPrepare()                       # hosted 引脚（失败仅打印，不阻断）
 ├─ canUsbLoadMode()
 ├─ setCanTxAdministrativeHold(false)
 ├─ nvs_flash_init()
 │   ├─ 失败 → vehicleProfileNvsError=true → SAFE SETUP MODE
 │   └─ 成功 → resetNvsKeepBleGuard*  → vehicleProfileLoadFromNvs()
 │         ├─ 档案无效且未初始化 → 擦除 NVS 迁移（仅首次 Universal 启动）
 │         └─ 档案无效 → SAFE SETUP MODE
 ├─ p4CanGpioLoadAtBoot()
 ├─ 创建 canTxBarrierMutex
 ├─【SAFE SETUP MODE】wifiApBootStart() + webTask → return
 ├─ 加载全部功能配置（nag/summon/r79/fsd/ulc/preheat/lighting/...）
 ├─【GPIO 无效】wifiApBootStart() + webTask → return
 ├─ p4CanInstall(bus) × 3                    # 安装 TWAI 控制器
 ├─ recoveryStartCanTasks()                  # canTaskNativeA + canTaskTwai（核心1）
 ├─ gearShiftTask / lightingTask             # 核心0
 ├─ canSupervisorTask                        # 核心0
 ├─ wifiApBootStart() + webTask              # 核心0
 ├─【s3xyBluetoothEnabled】s3xyMapperTask    # 核心0
 └─ canUsbStartTask()
```

**Fail-closed 设计**：任何关键初始化失败（NVS、档案、GPIO、CAN 安装、任务创建）都会进入受限模式或调用 `restartP4CanSafely()`，绝不在总线未就绪时注入帧。

---

## 12. 数据流与总线模型

### 12.1 物理 ↔ 逻辑总线映射

```
物理控制器：   CAN1(TWAI0)        CAN2(TWAI1)        CAN3(TWAI2)
              P4_BODY=0          P4_CHASSIS=1       P4_PARTY=2

YL 档案：     逻辑B=VEHICLE      extra=BODY         逻辑A=PARTY
标准档案：    逻辑A=BODY         逻辑B=CHASSIS      extra=PARTY
```

逻辑 A 承载 Summon/NAG/Party 路由，逻辑 B 承载 Chassis/VH 路由；`p4CanBusA()`/`p4CanBusB()`/`p4CanBusExtra()`（[p4_can.h:L61-L63](file:///d:/P4can-universal-unlock/p4_can.h#L61-L63)）动态解析。

### 12.2 RX 数据流

```
车辆 CAN 帧
  → TWAI 硬件 FIFO
  → p4_twai_driver.c RX 排水（解析 MUX1 边界、入队、overrun 处理）
  → canTaskNativeA / canTaskTwai（核心1）p4CanReadFrame()
  → 按 bus/id 分发：
      ├─ bootCaptureObserve*（首帧时间戳）
      ├─ vehicle_logic：DAS/gear/SPR/AP 状态更新
      ├─ R79 模板捕获 / 时序捕获
      ├─ research capture（LAB）
      ├─ driver monitor capture（LAB）
      └─ canUsbLogger 队列（USB 导出）
```

### 12.3 TX（注入）数据流

```
功能决策（pure）→ 运行时请求
  → canTxTwaiTransmitValidated（行政挂起/屏障/epoch/fresh 校验）
  → p4CanSendFrame / p4CanSendB（路由、R79 优先级、MUX1 特殊路径）
  → p4_twai_driver.c 入队 → 硬件发送
  → 总线恢复时 invalidateCanTxStateInternal 清除过期观测，防止重复/错误注入
```

TX 屏障（`canTxBarrierMutex`）确保恢复期间功能 TX 与状态失效串行化，避免竞态。

### 12.4 恢复（bus-off）流程

1. 监管任务 `canSupervisorTask` 检测到 bus-off / 持续无帧
2. 调用 `p4CanReinstall` 重装对应控制器
3. `invalidateCanTxStateInternal` 按掩码清除该总线拥有的观测（DAS/gear/SPR/NAG/R79/ULC/ContinuousAP/Preheat…）
4. 功能门控等待新的新鲜证据（`RECOVERY_BUS_FRESH_MS` 窗口内收到帧）才重新允许注入

---

## 13. 关键设计模式与约定

### 13.1 纯/运行时分离（Pure/Runtime Split）

- 决策逻辑放 `*_pure.h`：无 Arduino 依赖、无全局副作用、输入→输出纯函数，可 host 测试。
- 运行时放 `*_runtime.h` 或主 `.h`：持有 `volatile` 全局状态、调用 FreeRTOS/NVS/TWAI。
- 示例：`gear_shift_pure.h`（决策）↔ `gear_shift_runtime.h`（任务循环）↔ `gear_shift_web.h`（API 序列化）。

### 13.2 单翻译单元（Single Translation Unit）

几乎所有 `.h` 含 `static` 实现，被唯一 `.ino` 包含。注释反复强调 *Kept in the same translation unit to preserve proven runtime behavior* —— 这是一种保守策略，避免跨文件链接改变已验证的内联/常量折叠行为。

### 13.3 Epoch / Freshness 屏障

每次总线恢复递增全局 epoch（`canTxEpochSnapshot`），并标记总线 fresh 掩码（`canTxMarkFresh`）。功能 TX 必须携带有效的 epoch+fresh 掩码，否则被准入层拒绝。这保证恢复瞬间不会注入基于旧总线证据的帧。

### 13.4 Fail-Closed 安全门控

- 档案/GPIO/CAN 任一失败 → 不启动 CAN 注入
- 每个功能都有 `activeProfile*Supported()` 谓词，Web API 在不支持时返回 409
- TX 路径有多层校验：行政挂起 → 屏障 → epoch → fresh → 路由 → 总线就绪

### 13.5 NVS 配置 Schema 迁移

`feature_config_migration_pure.h` 提供 v1→v2→v3 迁移，`setup()` 中调用 `featureConfigMigrateToSchema2()` / `featureConfigMigrateToSchema3()`（[.ino:L226](file:///d:/P4can-universal-unlock/P4-CAN-Universal-v3.35.3.ino#L226)），保证升级固件时旧配置平滑迁移。

### 13.6 零依赖 JSON

Web API 不使用 ArduinoJson，而是自实现 [json_writer_arduino.h](file:///d:/P4can-universal-unlock/json_writer_arduino.h) 的 `JsonWriterArduino`，在预分配 `String` 上顺序写入，减少堆碎片（嵌入式场景重要）。

### 13.7 上游代码可追溯

所有从上游移植/补丁的代码都带 `UPSTREAM.json` 或 `SOURCE.json` 记录仓库与 commit，并由 `tools/verify_*.py` 与基线 JSON 比对，确保定制不偏离上游。

---

## 14. 参考：车辆 CAN 数据参数清单（Scan My Tesla）

> 整理自实车 Scan My Tesla 软件「All」信号列表截图（车辆为 **Model S / Model X**，108 节电芯；截图时蓝牙 OBD 已断开，故多数数值显示为占位符 `C`，但列表为软件已定义的全部可抓取信号）。信号列表包含车辆 CAN 读数和 Scan My Tesla 计算出的统计、行程指标。Model 3/Y 公开 DBC [joshwardell/model3dbc](https://github.com/joshwardell/model3dbc) 的 **`0x401 ID401BrickVoltages`** 是单体电压的候选复用帧之一。
> 下列是 Scan My Tesla 的 Model S/X 信号示例。可公开查到的候选帧、车型/总线路由和本固件当前解码状态见本节 14.11–14.13；候选 DBC 定义不等于目标车实测可达或本固件已解码。

### 14.1 列表统计信息

| 英文原名 | 中文翻译 | 单位 | 示例值 |
| --- | --- | --- | --- |
| Signals defined | 已定义信号总数 | 个 | 250 |
| Signals received | 实际接收到的信号数 | 个 | 267 |
| Packets per second | 每秒接收 CAN 报文数 | 包/秒 | 39.0 |
| Last cell block updated | 最后更新的电芯块序号 | 块 | 13.0 |

### 14.2 电芯（单体）电压

| 英文原名 | 中文翻译 | 单位 | 示例值 |
| --- | --- | --- | --- |
| Cell volt max | 最高单体电压 | Vc | 4.142 |
| Cell volt min | 最低单体电压 | Vc | 4.062 |
| Cell volt avg | 平均单体电压 | Vc | 4.102 |
| Cell volt min brick id | 最低电压所在电芯组 ID | — | 75.0 |
| Cell volt max brick id | 最高电压所在电芯组 ID | — | 3.00 |
| Cell imbalance | 单体电压不均衡度（最高−最低） | mV | 80.0 |
| Cell 1 voltage ~ Cell 108 voltage | 第 1 ~ 第 108 节单体电芯电压 | Vc | Cell1=4.137，Cell91~96≈4.07 |

> 截图仅截到 Cell 1–3 与 Cell 91–108，中间 Cell 4–90 在未截取的滚动段内，但列表中 Cell 1~108 全部存在（共 108 节，符合 Model S/X 配置；Model 3/Y 约 96 节）。单位 `Vc` 为 Scan My Tesla 对"cell voltage 伏特"的标注。

### 14.3 电池包电压 / 电流

| 英文原名 | 中文翻译 | 单位 |
| --- | --- | --- |
| Battery voltage | 电池包总电压 | V |
| Max pack voltage | 电池包最高电压 | V |
| Min pack voltage | 电池包最低电压 | V |
| Battery current | 电池电流（放为正 / 充为负） | A |
| Max discharge current | 最大允许放电电流 | A |
| Max charge current | 最大允许充电电流 | A |
| PTC input voltage | PTC 加热器输入电压 | V |
| DC-DC input voltage | DC-DC 输入电压 | V |
| DC-DC output voltage | DC-DC 输出电压 | V |
| DC-DC output current | DC-DC 输出电流 | A |

### 14.4 SOC 与容量 / SOH

| 英文原名 | 中文翻译 | 单位 |
| --- | --- | --- |
| SOC | 电池荷电状态（当前电量） | % |
| SOC expected | 预期 SOC | % |
| BMS SOC UI | BMS 仪表显示 SOC | % |
| BMS SOC Min / Max / Avg | BMS 最低 / 最高 / 平均单体 SOC | % |
| CAC min / avg / max | 最低 / 平均 / 最高单体容量 (Capacity) | Ah |
| CAC imbalance | 容量不均衡度（max−min） | Ah |
| CAC min brick id / CAC max brick id | 最低 / 最高容量电芯组 ID | — |
| Discharge cycles / Charge cycles | 累计放电 / 充电循环次数 | 次 |
| Birthday year/month/day/hour/minute | 电池生产日期（年/月/日/时/分） | — |

### 14.5 能量（kWh）

| 英文原名 | 中文翻译 | 单位 |
| --- | --- | --- |
| Nominal full pack | 标称满包能量 | kWh |
| Full pack when new | 出厂时满包能量（SOH 对照基准） | kWh |
| Nominal remaining | 标称剩余能量 | kWh |
| Ideal remaining | 理想剩余能量 | kWh |
| Expected remaining | 预期剩余能量 | kWh |
| Energy buffer | 能量缓冲（隐藏保底电量） | kWh |
| Usable | 可用能量 | kWh |
| To charge complete | 充至满电还需能量 | kWh |
| Energy | 当前能量 | kWh |
| Regenerated | 累计回收能量 | kWh |
| Discharge / Charge / Stationary | 本次放电 / 充电 / 静置能量 | kWh |
| Discharge total / Charge total | 累计放电 / 充电能量 | kWh |
| DC Charge total / AC Charge total | 累计直流 / 交流充电能量 | kWh |
| Regen total / Drive total | 累计回收 / 累计行驶消耗能量 | kWh |
| Consumption | 瞬时能耗 | Wh/km |
| Avg consumption | 平均能耗 | Wh/km |

### 14.6 功率（kW / W）

| 英文原名 | 中文翻译 | 单位 |
| --- | --- | --- |
| Battery power | 电池总功率 | kW |
| F power / R power | 前 / 后电机功率 | kW |
| R heat power | 后电机加热功率 | kW |
| Max discharge power | 最大放电功率 | kW |
| Max charge power | 最大充电功率 | kW |
| Max regen power / Max regen power neg | 最大回收功率 / 最大负向回收功率 | kW |
| Max charge power neg | 最大负向充电功率 | kW |
| DC Charge / AC Charge | 当前直流 / 交流充电功率 | kW |
| DC-DC output power | DC-DC 输出功率 | W |
| Evap demand | 蒸发器（空调）需求功率 | W |
| PTC heater left / right / total | 左 / 右 / 总计 PTC 加热器功率 | W |

### 14.7 电驱 / 动力总成

| 英文原名 | 中文翻译 | 单位 |
| --- | --- | --- |
| F torque / R torque | 前 / 后电机扭矩 | Nm |
| F torque 186 / R torque 108 | 前（0x186 帧）/ 后（0x108 帧）扭矩 | Nm |
| F RPM / R RPM | 前 / 后电机转速 | RPM |
| F Inverter temp / R Inverter temp | 前 / 后逆变器温度 | °C |
| F Inverter PCB temp / R Inverter PCB temp | 前 / 后逆变器 PCB 温度 | °C |
| F Stator temp / R Stator temp | 前 / 后电机定子温度 | °C |
| F heatsink temp / R heat sink | 前 / 后散热器温度 | °C |
| Front oil temp / Rear oil temp | 前 / 后桥齿轮油温度 | °C |
| Front oil flow / Rear oil flow | 前 / 后桥油流量 | L/min |

### 14.8 温度（热管理）

| 英文原名 | 中文翻译 | 单位 |
| --- | --- | --- |
| Cell temp max / min / avg | 电芯最高 / 最低 / 平均温度 | °C |
| Battery inlet | 电池冷却液入口温度 | °C |
| Powertrain inlet | 动力总成冷却液入口温度 | °C |
| Outside temp / Outside temp filtered | 外界温度 / 滤波后外界温度 | °C |
| Evap temp / Evap target | 蒸发器温度 / 目标温度 | °C |
| Target bat ActiveCool | 电池主动冷却目标温度 | °C |
| Target bat Passive | 电池被动冷却目标温度 | °C |
| Target bat ActiveHeat | 电池主动加热目标温度 | °C |
| Duct left / Duct right | 左 / 右风道温度 | °C |
| Cabin temp probe / mid / deep | 座舱温度（探针 / 中部 / 深部） | °C |
| Battery flow / Powertrain flow | 电池 / 动力总成冷却液流量 | L/min |
| Radiator bypass | 散热器旁通阀开度 | % |
| A/C compressor duty | 空调压缩机占空比 | % |
| Evap enabled | 蒸发冷却是否启用 | 0/1 |
| Regen % | 能量回收比例 | % |
| Blower speed target | 鼓风机目标转速 | RPM |

### 14.9 行驶数据

| 英文原名 | 中文翻译 | 单位 |
| --- | --- | --- |
| Speed | 车速 | km/h |
| Odometer | 总里程 | km |
| Distance | 本次行驶距离 | km |
| Integrated distance | 积分距离 | m |
| Ideal range / Full ideal range | 理想续航 / 满电理想续航 | km |
| Accuracy | （GPS/里程）精度 | s |
| 0–30 … 0–250，100–200，45–65，60–100，80–120 | 各区间加速时间（共 14 个，由 CAN 速度积分计算） | s |

### 14.10 转向 / 制动 / 悬挂 / 其他

| 英文原名 | 中文翻译 | 单位 |
| --- | --- | --- |
| Steering Speed / Steering Angle | 转向速度 / 转向角 | °/s 、 ° |
| Accelerator Pedal | 加速踏板开度 | % |
| Brake Pedal | 制动踏板状态 | On/Off |
| FL/FR/RL/RR brake est | 左前 / 右前 / 左后 / 右后 刹车估计温度 | °C |
| Rr/Fr torque bias | 后/前扭矩分配比 | % |
| Front ride height / Rear ride height | 前 / 后悬挂高度（空气悬挂） | mm |
| Series/Parallel | 电池模组串/并联状态 | % |
| Sleep current | 车辆休眠电流 | mA |
| Left/Right headlamp Fan | 左/右大灯风扇 | 0/1 |
| Left/Right headlamp position | 左/右大灯位置 | pos |

### 14.11 开源 CAN 数据库核对（帧 ID 与适用范围）

本节把第 14.2–14.10 节的 Scan My Tesla 显示项映射到公开 CAN 定义。这里列的是**公开资料中的候选帧/信号定义**，不代表本固件已经解码，也不代表每个目标车型在当前物理接线上都能收到它。

#### 证据优先级与范围

- **主参考：** [talas9/tesla-can-signal-db](https://github.com/talas9/tesla-can-signal-db)。该库按 Model 3、Model Y、固件版本和 VEH/CH/PARTY 分开提供 DBC；当前公开数据含固件 **2026.26.6.5** 与 **2025.20.8**。CAN ID 来自各车型 gateway ID map，并注明信号布局置信度；应优先选与车辆档案、生产年份和总线相符的 DBC。
- **交叉参考：** [joshwardell/model3dbc](https://github.com/joshwardell/model3dbc) 及 [tesla-can-mod 电池/能量参考](https://github.com/tuncasoftbildik/tesla-can-mod/blob/main/TESLA_CAN_BATTERY_REFERENCE.md)。后者汇总了 2018–2024 Model 3/Y 社区 DBC，适合交叉核对旧平台，不能覆盖新固件或所有电池包。
- 公开定义库覆盖的是 Model 3/Y 的特定车型、固件和 bus map；其中的 Bayberry（社区映射为 2025+ Juniper）是产品元数据子集，没有独立、完整的 Juniper 路由表。它们**没有建立 Model YL、所有 Highland/Legacy 硬件和 Model S/X 的完整覆盖**。固件、网关路由、电池包和驱动单元变化都可能改变帧是否存在或字段布局。
- 下表的“来源总线”使用公开数据库的 `VEH`、`CH`、`PARTY` 逻辑标签。它们必须按当前车辆档案映射到本项目的物理 CAN1/2/3；不能把 CAN ID 当成全车唯一，也不能因三路 CAN 控制器均设为 accept-all 就断言每个信号三路都有。

#### 按数据类别对应的公开帧

| Scan My Tesla 数据类别 | 候选帧 ID（公开名称；来源总线） | 可以映射/需要注意 |
| --- | --- | --- |
| 单体电压、单体组状态 | `0x401` `BMS_brickMeasurements`（VEH，MUX）；`0x332` `BMS_bmbMinMax`（VEH，MUX） | `0x401` 有复用选择器和按组发送的 brick voltage 信号。现代 Model 3/Y DBC 定义到 `BMS_brickVoltage1…`，比例为 0.0001 V；每帧只覆盖部分砖，需收齐有效 mux 页。`0x332` mux 1 是电压 min/max 与 brick 编号，mux 0 是温度数据；不要把不同 mux 的位域混用。电芯总数/页数必须读目标车配置或验证抓包，不能把 S/X 的 108 节截图照搬到 3/Y。 |
| 电池包电压、电流、充电时间 | `0x132` `BMS_hvBusStatus`（VEH） | 现代 6 字节布局提供直流母线电压和有符号电流，不含旧版的充满时间；包内电压另见 `0x372`。 |
| SOC、仪表 SOC、续航 | `0x292` `BMS_socStatus`（VEH）；`0x33A` `UI_range`/旧库 `UI_rangeSOC`（VEH） | SOC min/UI/max/avg 与 UI/usable SOC 属不同信号，不能合并为单一 SOC。 |
| 标称能量、剩余能量、容量健康度 | `0x352` `BMS_energyStatus`（VEH）；`0x492` `BMS_stateOfHealth`（VEH）；`0x3B2` `BMS_log2`（VEH） | 现代 `0x352` 多路复用承载 nominal/expected/ideal/buffer/charge-complete 等能量；`0x492` 提供能量 SOH。现代 `0x292` 不含旧库的初始满包能量。`0x3B2` mux 0 提供 CAC min/avg/max，电芯容量差由最大值减最小值。 |
| 累计充放电/回收能量 | `0x3D2` `BMS_kwhCounter`（VEH）；`0x3F2` `BMS_kwhCountersMultiplexed`（VEH） | `0x3F2` 按 mux 区分 AC/DC 充电、回收和驱动消耗等累计量；逐项名称和口径以目标 DBC 为准。 |
| 允许功率、充电机与 DC-DC | `0x252` `BMS_powerAvailable`（VEH）；`0x204` `PCS_chgStatus`、`0x264` `PCS_chgLineStatus`、`0x224` `PCS_dcdcStatus`、`0x2B4` `PCS_dcdcRailStatus`、`0x2A4` `PCS_thermalStatus`（VEH） | `0x252` 表示 BMS 可用/限制功率，不必然等于正在流动的功率。充电实时功率可来自 PCS/充电帧；显示前要区分 AC/DC 与请求值/实测值。电池瞬时功率可从同一时间窗的电压、电流计算，但需先确认正负号约定。 |
| 前/后电机扭矩、转速、功率 | 旧 Model 3/Y 社区定义包含 `0x266` 后驱相关量、`0x2E5` 前驱相关量（AWD）；新 DBC 将 drive inverter、front/rear drive unit 的消息按车型/固件/bus 分开列出 | 旧库的 `0x108`、`0x118`、`0x186` 等名字在不同资料中存在差异，且本项目已把 `0x186` 用作受车型门控的备用挡位源。**不要只凭帧 ID 推断扭矩/转速**；实施前需以选定车型 DBC 的逐信号定义和实车数据核对。 |
| 电驱/逆变器/定子/散热温度与油流 | 项目已有部分 `0x2E5`、`0x2E6`、`0x376` 解码候选；完整定义应查目标 DBC 对应 DIF/DIR/PMF/PMR 等 ECU 与 bus | Scan My Tesla 的 F/R 温度名称不一定对应单一公开字段；各电驱版本/车型可能缺少某侧电机或油温/油流信号。 |
| 电池包与热管理温度 | `0x332` `BMS_bmbMinMax`（VEH）；`0x312` `BMS_thermalStatus`、`0x212` `BMS_status`、`0x712` `BMS_packTemperatureMeasurements`（VEH）；`0x321`（VEH，环境/冷却入口相关字段）；`0x2A4`（PCS 热状态，VEH） | 项目已解码一部分 `0x332`、`0x321`、`0x2A4` 和其他预热所需温度字段。Pack 温度、BMS thermistor 温度、环境温度及冷却液 inlet 是不同传感器/估算值，需保留原始含义。 |
| 车速、里程、GPS/续航 | `0x257` `DI_speed`（PARTY）；`0x5F3` `UI_odo`（VEH）；`0x3B6` `DI_odometerStatus`（VEH）；`0x373` `UI_gpsVehicleSpeed`（VEH）、`0x2F8`（CH） | `0x257` 可提供驱动单元车速及 UI speed 字段；`0x5F3` 是经 Model 3 VEH 抓包核验为单调合理值的里程锚点。GPS 车速是不同来源，低频且可能不可用。 |
| 转向角/转向速度 | `0x129` `SCCM_steeringAngleSensor`（VEH）；另外可见 EPAS3S/EPAS3P ECU 专属帧 | `0x129` 在公开 Model 3 2026 DBC 中为 SCCM steering angle frame。该 DBC 也有独立 `SCCM_steeringAngleSpeed` 字段；角度传感器/EPAS 款式依车型而变。 |
| 制动踏板、车轮速度、制动温度 | `0x145` `ESP_status`、`0x175` `ESP_wheelSpeeds`（PARTY）；`0x3FE` `DI_estimatedBrakeTemp`（VEH）；CH 上另有 `IBST`（制动控制）消息 | ESP brake apply 与踏板输入、制动估算温度是不同概念；四轮刹车温度为 ECU 估算时应在 UI 标为 estimate。 |
| 加速踏板、能耗、加速成绩 | `0x257` 中有 `DI_accelPedalPressed`（PARTY，布尔态）；`0x33A` 的 rated consumption/续航类字段（VEH）；其余依目标 APP/APS/DI DBC 信号核实 | 布尔“踏板已按下”不等同连续踏板开度百分比。加速成绩是按速度时间序列派生的指标，不是一个独立 CAN 帧；消费率/平均值也需定义算法或使用已确认 BMS/UI 信号。 |
| 悬挂高度、扭矩分配、模组串并联 | `0x297` `UI_suspensionControl`（VEH）；另查目标 DBC 的 chassis、drive unit 与 BMS 信号 | 帧存在不代表所有车型都装空气悬挂或公开信号可还原 Scan My Tesla 字段。串/并联状态、前后扭矩分配也要逐信号确认。 |
| 休眠电流、大灯风扇/位置、充电日期等 | 需在特定 ECU 的目标车型 DBC 中逐信号搜索；目前没有足够证据把第 14 节每个显示名唯一映射到帧 | 对没有明确 DBC 信号名和来源 bus 的项目，保持“待映射”；不要凭相似名称或同一个 CAN ID 猜解码。 |

#### 当前能确认的主要 VEH BMS 帧清单

Model 3 与 Model Y 的公开 `2026.26.6.5` BMS 路由表都列出以下帧；这只证明该版本 ID map 收录了相应消息，不能替代目标车辆抓包和硬件/软件版本确认。

| CAN ID | 消息名 | 对应数据方向 |
| --- | --- | --- |
| `0x132` | `BMS_hvBusStatus` | 包电压/电流状态 |
| `0x212` | `BMS_status` | BMS 状态与部分温度/允许标志 |
| `0x252` | `BMS_powerAvailable` | 可用功率/回收与加热限制 |
| `0x292` | `BMS_socStatus` | SOC、容量相关状态 |
| `0x312` | `BMS_thermalStatus` | 包温/热状态 |
| `0x332` | `BMS_bmbMinMax` | 电芯组 min/max 与温度复用数据 |
| `0x352` | `BMS_energyStatus` | 标称/剩余/预期能量复用数据 |
| `0x3D2` | `BMS_kwhCounter` | 累计充放电能量 |
| `0x3F2` | `BMS_kwhCountersMultiplexed` | AC/DC/回收/行驶累计能量 |
| `0x401` | `BMS_brickMeasurements` | 单体电压分组与状态复用数据 |
| `0x492` | `BMS_stateOfHealth` | SOH/容量健康相关状态 |
| `0x712` | `BMS_packTemperatureMeasurements` | 电池包温度测量 |

完整目标版本 DBC 还列有 BMS 消息 `0x320, 0x42F, 0x472, 0x53F, 0x612, 0x72A` 等。它们是消息层目录命中，不意味着第 14 节每个 Scan My Tesla 名称都有对应信号；具体 signal name、mux、bit layout、比例、SNA 和置信度应以选定 `.dbc` 为准。

### 14.12 对原始信号清单的映射结论

1. **已有较强映射基础：** `0x401` 单体电压、`0x332` 单体组 min/max/温度、`0x132` 包电压/电流、`0x292` SOC、`0x352` 能量、`0x3D2/0x3F2` 累计能量、`0x257` 车速、`0x5F3` 里程、`0x129` 转向角、`0x145/0x175` 制动/轮速，以及 PCS/热管理消息。
2. **不能当成直接帧字段：** packets-per-second 可由本机 RX 统计；最后电芯块更新是解码器状态；功率、能耗和 14 个加速时间可能需要从原始信号计算；准确度/滤波等名称需先确认 Scan My Tesla 定义。
3. **暂时未完成一对一映射：** CAC 与 brick ID 的所有车型布局、电池生产日期、特定前后电机扭矩/RPM/温度/油流、PTC 左右分路、休眠电流、悬挂高度、扭矩偏置、大灯风扇/位置等。应将它们列为逐项 DBC 搜索和实车验证任务；若公开 DBC 无对应信号，继续保留未映射状态。
4. **车种边界：** Wiki 截图是 Model S/X、108 节电芯；本项目目标为 Model 3/Y/YL。新公开库主要覆盖 Model 3/Y 的特定固件，旧社区 DBC 主要覆盖早期 Model 3/Y；这些都不能单独证明 S/X 或 YL 的信号布局。即使某字段同名，也要分别核对电池包、驱动单元、firmware 和 bus routing。

### 14.13 与本固件的关系

- 三路 TWAI 控制器配置 accept-all，仅表示控制器不按 CAN ID 硬件过滤；车辆网关路由、实际接线、车辆是否休眠/唤醒、帧周期和车型档案仍决定固件能否收到特定信号。
- 当前已解析不止 `0x332`：预热运行时还使用 `0x212`、`0x252`、`0x312`、`0x321`、`0x2A4`、`0x2E5`、`0x2E6`、`0x376`、`0x3A1`、`0x201`、`0x353` 等的部分字段。以 `preheat_pure.h`、`preheat_runtime.h` 中的具体 decoder 和物理 bus 门控为准；不要把整个帧内全部信号视为已解析。
- 现已实现 `0x401` 单体逐组解析，详见 14.15。实际电芯数、整轮计数语义与车型覆盖仍需抓包验证。
- 每个新增解码字段应记录：车型与固件、公开信号名、DBC 源文件、来源 bus、ID、DLC、mux、bit/scale/offset、SNA 值、freshness 超时及实车抓包证据。只读遥测观察器接入现有 RX 路径，避免阻塞或改变现有 CAN 转发/注入时序。
- 研究抓包由 `can_research_capture` 支持，可导出原始总线样本，供离线对照 DBC；抓包可观察到帧，不代表该帧每次都含有效信号，也不证明 CAN ID/字段布局正确。

---

。

---

### 14.14 车辆遥测页面

仪表盘底部的「遥测」入口每秒读取一次 `GET /api/telemetry`。离开页面时停止轮询。当前页面有 **129 个固定读数项**（原有 23 项、新增 95 个直接读数、10 个派生读数和最新电芯页），另有按实际接收页号显示的单体电压明细。

原有 23 项仍使用 NAG 和预热模块的现有快照：车速、方向盘转角、电池温度、冷却回路、定子温度及加热功率、电子设备温度。扩展部分通过独立的只读缓存接收，不发送 CAN，不改原有车辆控制逻辑。接口的 `signals` 成员以 `{value, ageMs}` 表示读数；缺测为双 `null`，过期为 `value: null` 加有效的采样年龄。`cells` 为自最小索引起的单体电压数组，缺页、坏砖、无效状态和过期均返回 `null`。它的长度是当前 CAN 恢复周期内实际见过有效电压的最高电芯编号，最多 108。单体平均值只统计当前有效槽位。

单体电压明细下方的「模组电压压差」提供四种手动分组。车型与容量标注供选择时参考，按实车电池包结构选取。浏览器会记住所选模式。

| 分组 | 对应电池包示例 | 编号范围 |
| --- | --- | --- |
| 25 + 28 + 28 + 25 | 早期 Model Y 标续，约 55 kWh（60 kWh 级） | 1–25、26–53、54–81、82–106 |
| 26 + 28 + 28 + 26 | 部分 Model Y 后驱，CATL LFP 60／62.5 kWh | 1–26、27–54、55–82、83–108 |
| 23 + 25 + 25 + 23 | Model 3 长续航版（2019 款起）及高性能版／Model Y 长续航版及高性能版，96 串 2170 电池包 | 1–23、24–48、49–73、74–96 |
| 24 + 24 + 24 + 24 | 2019 Model 3 标续升级版（SR+），2170 电池包 | 1–24、25–48、49–72、73–96 |

组内至少有两个有效读数时显示最高减最低的压差，单位 mV。最高已观测编号超过所选分组范围时，页面提示切换分组。

### 14.15 已核对的开源定义和扩展解码

- **实现基准：** [talas9/tesla-can-signal-db Model 3 2026.26.6.5 VEH](https://github.com/talas9/tesla-can-signal-db/blob/04e7eca731ca342b25bbea78ea7fd681f353c01e/dbc/Model3/2026.26.6.5/VEH.dbc) 与 [PARTY](https://github.com/talas9/tesla-can-signal-db/blob/04e7eca731ca342b25bbea78ea7fd681f353c01e/dbc/Model3/2026.26.6.5/PARTY.dbc)。已与同提交的 Model Y 对照本节所用总线和字段。用于解码的字段表在 `telemetry_signals_pure.h`；包含帧长、复用页、起始位、位宽、符号、系数、偏移及库中列出的 SNA 值。MIT 许可在 `third_party/tesla-can-signal-db/LICENSE`。
- **交叉对照：** [joshwardell/model3dbc](https://github.com/joshwardell/model3dbc/blob/c56c113c353d09b1a5dd57677461f02fe8b7c6ca/Model3CAN.dbc)、[OpenTeslaBuyer 的代码](https://github.com/ErikHakobyan/OpenTeslaBuyer/tree/c6587b0e031c6414c1982bef2cb839dec1feefe2/src/OpenTeslaBuyer.Core/Vehicles)、[OVMS 的老款 Model S 解码器](https://github.com/openvehicles/Open-Vehicle-Monitoring-System-3/blob/4fb83d545657c5582939b16ae48c3c8cda5951de/vehicle/OVMS.V3/components/vehicle_teslamodels/src/vehicle_teslamodels.cpp) 和 [PiCanScanMyTesla 的 85 kWh 包样本笔记](https://github.com/jetpax/PiCanScanMyTesla/blob/4e7f0e79fcdfdc8b32b132ef556158cf83efee83/NOTES.md)。用于区分版本，不混用不同来源的布局。
- **适用边界：** 扩展表只在标准 Model 3/Y 档案启用，`VEH` 候选走档案指定的 A 侧网关路由，`PARTY` 走标准档案的第三路。只接收标准数据帧并严格核对 DLC。部分同 ID、同 DLC 但有已知布局差异的帧，还要求当前 CAN 恢复周期内观察到现代 6 字节 `0x132` 和 `0x2B4`。这是保守的兼容性筛选，不是固件版本识别；接线、网关转发或版本不匹配时会缺测。YL 和 Model S/X 不套用该扩展表。

表中位域为 Intel little-endian，`起始位/位宽` 从 0 起算，`s` 表示有符号。没有列出的信号名称、范围及哨兵值以固定版本 DBC 和代码表为准。

| 范围 | 公开帧与解码要点 |
| --- | --- |
| 电池电压和电流 | VEH `0x132` DLC 6：直流母线电压 `0/16 ×0.01 V`，电池电流 `16/16s ×0.1 A`，原始值 `0x8000` 为 SNA。本页保留该 DBC 的电流方向，旧库采用不同的符号约定。电池接触器内侧电压另见 VEH `0x372` mux 13 的 `48/16 ×0.01 V`。 |
| 电压、电流限制 | VEH `0x2D2` DLC 8：母线电压下限/上限 `0/16`、`16/16`，系数 0.02 V；充电/放电电流上限 `32/14 ×0.1 A`、`48/14 ×0.15 A`。不是实测历史最大/最小电压。 |
| 单体统计与明细 | VEH `0x332` DLC 6、mux 1：最高/最低电压 `2/12`、`16/12`，系数 0.002 V；对应砖号分别 `32/7 +1`、`40/7 +1`。`0x401` DLC 8：低 8 位为页号，电压在 `16/16`、`32/16`、`48/16`（0.0001 V）；状态在 8、10、12 位各 2 位，只接受状态 2。计数器在 14 位，当前不以计数器推断完整扫描。 |
| BMS SOC、健康和容量 | VEH `0x292` DLC 8：min/UI/max/avg 在 0、10、20、30 位，各 10 位、0.1%；现代定义的 40 位起不能按旧版「出厂满包能量」解析。`0x492` DLC 7：能量 SOH `0/10 ×0.1%`，SNA=1023。`0x3B2` DLC 8、mux 0：CAC 平均/最小/最大在 8、24、44 位，各 13 位、0.1 Ah；最小/最大砖号在 37、57 位，各 7 位、加 1。`0x72A` mux 2、`8/32` 是生产日期编码，尚不能拆成年月日时分。 |
| 能量信息 | VEH `0x352` DLC 8：低 2 位为复用页。mux 0：标称满包、标称剩余、理想剩余分别位于 16、32、48 位，均 16 位、0.02 kWh。mux 1：缓冲/预期剩余/充满需量在相同起始位，比例为 0.01/0.02/0.02 kWh。mux 2 有显示剩余和用户 SOE。能量原始 `0xFFFF` 为 SNA。旧 Model 3 的固定 11 位布局和老 S/X 的 `0x382` 固定 10 位布局不使用此解码。 |
| 生命周期计数器 | VEH `0x3D2` DLC 8：充放电总量为两个 32 位字段（低位放电、高位充电），0.001 kWh。`0x3F2` DLC 8：低 4 位页号 0/1/2/3 对应 AC 充、DC 充、回收、驱动消耗；从 bit 8 起 32 位、0.001 kWh。 |
| 功率与外设 | VEH `0x252` 放电和回收能力，`0x268` 驱动系统负向回收限值，`0x292` 瞬时充电能力，`0x372` mux 5 DC 功率上限。`0x264` AC 输入功率（DLC 6，`24/8 ×0.1 kW`）；`0x29D` DC 桩输出电压/电流；`0x2B4` DC–DC 高压侧电压及低压输出电压、电流；`0x287` PTC 高压输入和左右电流。DC 输出与 PTC 功率由同帧电压乘电流计算。 |
| 电驱 | VEH `0x2E5/0x266` 的 `0/11s ×0.5 kW` 是电驱电功率，不是定子加热。PARTY `0x186/0x108` 的 `27/13s ×2 Nm`、`40/16s ×0.1 RPM` 分别为轴扭矩和轴转速，检查各自质量位；不能当成电机转子 RPM。VEH `0x376/0x315` mux 0 的 bit 8/16/40 分别为 PCB/逆变器/散热器温度（各 8 位，raw − 40 °C）。油泵实测流量和油温见前 `0x396` PARTY、后 `0x395` VEH；旧库流量比例 0.06 L/min，不等于现代 0.1 L/min。 |
| 热管理 | VEH `0x321` 滤波外温，`0x20C` 蒸发器温度、目标、需求、启用状态及鼓风机目标，`0x243` mux 1 左右风道，`0x2B3` mux 0 座舱探针/中部，`0x70B` mux 8 深部。`0x381` mux 0 三种电池目标，mux 2 为散热器旁通比例；新旧库位移不同。 |
| 行驶及车身 | VEH `0x5F3` 仪表里程（DLC 3，`0/24 ×0.1 km`），`0x33A` 额定续航和额定能耗（mi、Wh/mi，不是瞬时或行程平均），`0x129` 转向速度 `32/14 ×0.5 −4096 °/s`，`0x118` 加速踏板和制动状态，`0x3FE` 四轮制动温度估算（bit 12/22/32/42 各 10 位，raw −40 °C，1023 为 SNA），`0x3E2` 前后车身高度传感器（检查故障位）。`0x2E1` mux 0 左右大灯风扇、mux 1 休眠电流；`0x709` mux 3 左右实时垂直位置。 |

**老款 S/X 对照（未实现）：** OVMS 和 PiCanScanMyTesla 的早期 S/X Powertrain CAN 样本用 `0x6F2` 而非 `0x401`，前 24 页每页 4 槽，起始位 8/22/36/50，每槽 14 位，0.000305 V，原始 0/0x3FFF 无效。该样本有 96 槽，不能代表截图的 108 槽。`0x102` 电压、`0x302` SOC（不同源选择不同 SOC 字段）、`0x382` 能量和 `0x5D8` 总里程也需要独立车型档案及抓包验证。

**仍待确认：** Scan My Tesla 的预期 SOC、充放电循环计数、日期编码、通用电机转子转速和轴扭矩之外的同名指标、空气悬挂专属绝对高度、回收比例、压缩机占空比、模组串并联状态。`0x392` 有 BMS 寿命初期能量候选，与实测出厂容量的对应关系仍待确认，详见 14.16。行程能量、瞬时及行程平均能耗、积分里程和加速区间等属于应用统计；要先确定起止条件、单位和丢帧策略，再实现。Source DBC 列有近似定义时仍不把额定值、上限、请求和实测当作同一个信号。扩展功能尚未做实车采样验证。

### 14.16 三路 CAN 只读采集候选

以下是现有遥测页以外的候选字段，部分来源帧已供其他功能使用。帧号为十六进制，DLC 是数据长度，mux 为复用页，SNA 为信号不可用。表中定义已对照同一提交下 Model 3 和 Model Y 的六份 DBC，固件样本均为 `2026.26.6.5`。这些字段尚未接入遥测页，也没有本项目实车样本验证可见性。

| DBC 样本 | VEH | CH | PARTY |
| --- | --- | --- | --- |
| Model 3 | [VEH](https://github.com/talas9/tesla-can-signal-db/blob/04e7eca731ca342b25bbea78ea7fd681f353c01e/dbc/Model3/2026.26.6.5/VEH.dbc) | [CH](https://github.com/talas9/tesla-can-signal-db/blob/04e7eca731ca342b25bbea78ea7fd681f353c01e/dbc/Model3/2026.26.6.5/CH.dbc) | [PARTY](https://github.com/talas9/tesla-can-signal-db/blob/04e7eca731ca342b25bbea78ea7fd681f353c01e/dbc/Model3/2026.26.6.5/PARTY.dbc) |
| Model Y | [VEH](https://github.com/talas9/tesla-can-signal-db/blob/04e7eca731ca342b25bbea78ea7fd681f353c01e/dbc/ModelY/2026.26.6.5/VEH.dbc) | [CH](https://github.com/talas9/tesla-can-signal-db/blob/04e7eca731ca342b25bbea78ea7fd681f353c01e/dbc/ModelY/2026.26.6.5/CH.dbc) | [PARTY](https://github.com/talas9/tesla-can-signal-db/blob/04e7eca731ca342b25bbea78ea7fd681f353c01e/dbc/ModelY/2026.26.6.5/PARTY.dbc) |

标准 Model 3/Y 档案的 CAN1 接 BODY，现有 VEH 遥测候选从 CAN1 上收到的网关转发帧解码。CAN2 接 CHASSIS，目前没有通用 CH 遥测解码路由。CAN3 接 PARTY，已有 PARTY 遥测路径。YL 档案的 CAN1 是 VEH、CAN2 是 BODY（硬件只听）、CAN3 是 PARTY，现有扩展解码未启用该档案。公开 DBC 给出信号定义，实际收到哪些帧取决于接入位置、车辆硬件、软件版本、网关转发和车辆状态。当前接收路径使用 500 kbit/s 经典 CAN，最大 8 字节。参见 `p4_can.h`、`p4_can_mode_pure.h`、`telemetry_runtime.h`、`telemetry_signals_pure.h` 和 [Espressif ESP32-P4 TWAI 文档](https://docs.espressif.com/projects/esp-idf/en/stable/esp32p4/api-reference/peripherals/twai.html)。

| 新增显示候选 | DBC 总线与帧 | 解码和验证要点 |
| --- | --- | --- |
| 预计充至设定上限的剩余时间、绝缘电阻 | VEH `0x32A` `BMS_vehicleNotifications`，DLC 5 | 时间为 `BMS_chgTimeToFull`，`16/12`，每原始计数约 1 分钟，4095 为 SNA，目标是当前充电终止百分比。绝缘电阻 `6/10 ×10 kΩ`，1023 为 SNA。 |
| BMS 寿命初期电池包能量及配置 | VEH `0x392` `BMS_packConfig`，DLC 8，mux 1 | `BMS_beginningOfLifePackEnergy` 为 `40/10 ×0.1 kWh`，1023 为 SNA。同页有模组类型、热管理包类型、包质量。寿命初期能量与实测出厂容量的对应关系待验证，四组电芯分布继续使用页面已有的手动选择。 |
| 电池包各温度探针 | VEH `0x712` `BMS_packTemperatureMeasurements`，DLC 8 | 每页 3 个探针，各自有质量状态，状态 `2` 为 `SENSOR_NOMINAL`。探针数量和物理位置按电池包确认，现有单体电压编号与探针编号的对应关系未知。 |
| BMS 工作状态 | VEH `0x212` `BMS_status`，DLC 8 | 接触器、BMS 状态、对用户显示的充电状态和预调温允许。项目预热功能已消费部分字段，可复用现有接收路径。 |
| AC 输入电压、电流和电流上限 | VEH `0x264` `PCS_chgLineStatus`，DLC 6 | 已显示 AC 输入功率。可补输入电压、线电流、AC 电压在场标志和 AC 电流上限，实测与限值分别显示。 |
| 充电口和充电机状态 | VEH `0x13D` `CP_chargeStatus`，DLC 6；`0x25D` `CP_status`、`0x204` `PCS_chgStatus`，DLC 8 | 电能传输状态、桩侧充电类型、枪盖开合、插枪、锁扣、充电机工作状态及各相启用标志。相启用状态、请求和实测电流各有独立含义。 |
| 四轮胎压、胎压警告和胎内温度 | VEH `0x25A` `VCSEC_TPMSDisplay`，DLC 6；CH `0x31F` `TPMS_data`，DLC 8 | VEH 提供胎压和警告，CH 提供胎压和温度。胎压分辨率 0.025 bar，原始 254 为超量程、255 为 SNA。温度为原始值减 40 °C，原始 255 为 SNA。独立验证两路更新频率、有效性和四轮对应关系。 |
| 四轮独立轮速 | PARTY `0x175` `ESP_wheelSpeeds`，DLC 8 | 四轮各 13 位，系数 0.042 km/h。页面可与已有的整车车速同时记录。 |
| 车身三轴角速度和加速度 | CH `0x101` `RCM_inertial1`、`0x111` `RCM_inertial2`，DLC 均为 8 | 分别提供横摆、俯仰、侧倾角速度和纵向、横向、垂向加速度。按各字段的质量位判断有效性，核对单位、坐标方向和静止基准。 |
| 四门、尾门和外后视镜状态 | VEH / PARTY `0x102` `VCLEFT_doorStatus`、`0x103` `VCRIGHT_doorStatus`，DLC 均为 8 | 车门闭合和锁扣、尾门锁扣、外后视镜折叠等。项目已读取部分门状态，扩展页可补齐只读状态并核对重复来源。 |
| 四窗位置、电机电流和校准状态 | VEH `0x2C2` `VCLEFT_windowStatus`、`0x2C3` `VCRIGHT_windowStatus`，DLC 均为 8，mux 0 | 左右控制器各报告两扇车窗，显示位置前检查对应校准位。 |
| 空调运行状态 | VEH `0x243` `VCRIGHT_hvacStatus`，DLC 8，mux 0 | 可补座舱估算温度及其有效位、内外循环、鼓风机档位和 AC 运行状态。现有左右风道温度来自 mux 1。 |
| 低压电池 SOC、SOH | VEH `0x718` `VC_LVBMS_statusLow`，mux 0 | 样本中 Model 3 为 DLC 8、Model Y 为 DLC 7。SOC `3/10 ×0.1%`，1023 为 SNA；SOH `24/7 ×1%`，127 为 SNA。按档案校验 DLC，并确认车辆配有能报告这些字段的低压电池管理系统。 |

实车验证可用现有 USB CAN 日志的 `LOGGER START PASSIVE` 采集三路物理总线。该模式将控制器切入硬件 `LISTEN_ONLY`。分别记录静止、插枪充电、正常行驶时的帧来源、DLC、更新间隔、mux、质量位和 SNA，再对照车机能显示的同类读数。验证优先级建议先看充电和电池诊断、VEH 胎压、PARTY 轮速，再为 CH 的胎内温度和惯性数据新增独立遥测路由；车身和低压电池可按车型实测结果补入。参见 `can_usb_logger_task.h`、`can_runtime.h`。

### 14.17 发送能力与授权车辆控制

项目已有灯光、实验性换挡、电池预热和辅助驾驶相关的发送路径，具体功能及车型档案见第 6 节。接收路径上的状态、反馈和诊断字段只能证明 DBC 公布了这些报文定义，无法据此确认某个 ECU 接受外部控制，也无法推断三路 CAN 之间的转发关系。

新增的空调、座椅加热、充电开始与停止、设置充电上限、充电口开合和闪灯功能，可评估车主授权的 [Tesla Fleet API Vehicle Commands](https://developer.tesla.com/docs/fleet-api/endpoints/vehicle-commands)。可用性取决于车辆、账户授权和虚拟钥匙要求。验证项目页面对自定义报文、缺测或异常值的处理时，可用离线日志回放或与实车隔离的台架虚拟节点。

## 15. 本次会话实现与验证记录

### 遥测页面与电池包明细

- 当前 `v3.35.3` 源码已包含中英文车辆遥测页面。页面打开时每 **1,000 ms** 读取一次 `GET /api/telemetry`。后台独立接收和缓存适用车型的 CAN 信号，页面通过该接口读取已有快照。已实现和待验证的各字段见 [第 14.14–14.16 节](#1414-车辆遥测页面)。
- 单体电压明细最多显示 **108 个电压采样位置**，按已收到的有效最高编号扩展。每块背景由该位置电压偏离当前有效样本均值的绝对值决定，接近均值为绿色，偏差变大时过渡到黄色和红色。缺测位置显示空值。
- 明细下方的模组压差支持手动选择 **25 + 28 + 28 + 25**、**26 + 28 + 28 + 26**、**23 + 25 + 25 + 23** 和 **24 + 24 + 24 + 24**。每组显示有效读数的最高电压减最低电压，单位为 mV。车型标签是选型参考，按实车电池包结构选择。  [车型标签和分组范围](#1414-车辆遥测页面)
- 开源 CAN 定义比对结果已补充到 Wiki。新增候选还需按车型、软件版本和网关可见性用实车数据核对。USB 有线小键盘作为方案讨论，当前待实现 USB Host/HID 接入。果云板图片已确认 GPIO26/27 引出，但它们现被 CAN3 占用；若使用全速 USB Host，须迁移 CAN3 接线与配置。P4 高速 USB OTG 的专用数据脚是否引出、Host 5 V 供电路径仍待果云原理图确认，不能套用其他厂家接口。 [板卡硬件记录](BOARD_HARDWARE.md) · [三路 CAN 只读采集候选](#1416-三路-can-只读采集候选)

### 果云 ESP32-P4-WIFI6 的 16 MiB 构建

- 用户提供的果云 V1.3 产品说明列出 ESP32-P4NRW32（32 MiB PSRAM）、ESP32-C6-MINI-1-N4 和 16 MiB 外置 Flash。销售文字写 W25Q128FVSIQ，接口图却标 GD25Q128，具体品牌/料号须看实板；32 MiB 是 PSRAM，不是当前 Flash 容量。 [板卡硬件记录](BOARD_HARDWARE.md)
- Arduino IDE、PowerShell 批量脚本和 Python 发布入口统一选择 `FlashSize=16M` 与 `PartitionScheme=app3M_fat9M_16MB`，同时启用 PSRAM。该布局含两个各 **3 MiB** 的 OTA 槽和 **9.875 MiB** 的 FAT 分区。网页作为 gzip 资源编入应用，配置保存在 NVS。 [构建设置](README.md#build) · [PowerShell 构建脚本](Compile-P4-Variants.ps1) · [Python 发布入口](tools/build_p4.py)
- Arduino-ESP32 **3.3.12** 下，中英文、`REV1.X` 和 `REV3.X` 共四个变体均已编译通过。四份整片镜像都为 **16,777,216 字节**，已检查镜像中的分区表和各自的应用大小。简体中文 `REV1.X` 应用为 **1,578,592 字节**，约占一个 OTA 槽的 **50.2%**。
- 测试构建测得静态数据 RAM 为 **161,480 字节**。Flash 占用较多的部分包括项目自身代码及资源、ESP-Hosted、BLE 和 lwIP。静态 RAM 占用较大的缓冲区包括 CAN 诊断日志和 USB CAN 日志队列。验证范围为构建、打包和镜像检查。启动、Wi-Fi、CAN 与 OTA 仍需上板验证，运行时可通过 `/api/system/stats?section=memory` 查看内部 RAM 与 PSRAM 的剩余量。

### 自行编译与首次刷写

1. 安装 `arduino-cli`、Arduino-ESP32 **3.3.12** 和 Python 3，确保 `arduino-cli` 与 `python` 都能在 PowerShell 中运行。
2. 在仓库目录运行 `powershell -ExecutionPolicy Bypass -File .\Compile-P4-Variants.ps1`。中英文和两种芯片版本的镜像会输出到 `Final-Build/`。
3. 以板上 **ESP32-P4 芯片 Revision** 为准选择产物。芯片版本低于 v3.00 选 `REV1.X`，v3.00 及以上选 `REV3.X`。首次 USB 刷写使用对应的 `FULLFLASH.*.merged.bin`。以后在同一分区布局上进行网页 OTA 时使用对应的 `OTA.*.bin`。 [烧录说明](#95-烧录)

## 附录：快速参考

| 想知道… | 看哪里 |
| --- | --- |
| 有哪些功能 | [README.md](file:///d:/P4can-universal-unlock/README.md) 或本 Wiki 第 6 节 |
| 功能在我的车型是否可用 | [vehicle_profile.h](file:///d:/P4can-universal-unlock/vehicle_profile.h) 的 `vehicleProfile*Supported` |
| CAN 为什么没注入 | `can_runtime.h` 恢复逻辑 + `can_core.h` TX 准入 + `/api/system/stats` |
| 如何加新 Web 端点 | [web_api.h](file:///d:/P4can-universal-unlock/web_api.h) handler 函数 + 在 L6575 区注册 `server.on(...)` |
| 如何加新功能配置 | 参考 `feature_config_migration_pure.h` + NVS load/save 模式 + `vehicle_profile.h` 门控谓词 |
| 如何编译 | [第 9 节](#9-构建与烧录) 或 `Compile-P4-Variants.ps1 -DryRun` |
| 如何测试纯逻辑 | 在 `tests/` 新建 `test_*.cpp`，include 对应 `*_pure.h` + fakes |
| R79 时序问题诊断 | `/api/r79/timing/start` 捕获 → `/api/r79/timing/csv` 导出 |

---

*本 Wiki 基于仓库当前版本（v3.35.3，固件文件 `P4-CAN-Universal-v3.35.3.ino`）生成。后续版本变更请对照 [CHANGELOG.md](file:///d:/P4can-universal-unlock/CHANGELOG.md) 更新。*
