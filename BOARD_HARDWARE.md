# 果云科技 ESP32-P4-WIFI6 硬件记录

本项目当前使用的板卡由用户提供的产品资料识别为**果云科技 ESP32-P4-WIFI6**，资料称 ESP32-P4NRW32 为 **V1.3**。以下将产品图片所写内容、ESP32-P4 芯片能力和本项目实际占用分开记录。尚无这块板的原理图，也未读取实板芯片标识或电路连通性；不能借用微雪同名板的接口定义。

资料图片：[器件说明](docs/hardware/guoyun-p4-wifi6-spec.jpg) · [功能表](docs/hardware/guoyun-p4-wifi6-features.jpg) · [接口与正反面](docs/hardware/guoyun-p4-wifi6-interfaces.jpg) · [完整排针图](docs/hardware/guoyun-p4-wifi6-pinout.jpg)。图片由板卡所有者提供，保存于仓库以免临时聊天附件失效。

## 器件与能力

| 项目 | 产品图片所列信息 | 说明 |
| --- | --- | --- |
| 主控 | ESP32-P4NRW32，V1.3；双核 RISC-V，最高 360 MHz | `V1.3` 来自销售资料；刷写时仍需确认实物 P4 芯片 Revision。 |
| 主控内存 | 768 KiB SRAM、32 MiB PSRAM | 32 MiB 是 PSRAM 容量，**不是 Flash**。功能图还细列 128 KiB HP ROM、16 KiB LP ROM、768 KiB HP L2MEM、32 KiB LP SRAM、8 KiB TCM。 |
| 主控外设能力 | USB 2.0 高速 OTG、SDIO Host 3.0、5 个 UART、MIPI DSI/CSI | 功能图还列 JPEG 编解码、PPA 像素处理、ISP 和 H.264 编码。芯片具备外设不代表板上均已引出可用接口。 |
| 无线协处理器 | ESP32-C6-MINI-1-N4 | 图片标 Wi-Fi 6、BLE 5；模块型号中的 N4 对应 4 MiB 模块 Flash，与 P4 的 16 MiB 主 Flash 分开。项目通过 SDIO/ESP-Hosted 使用 C6。 |
| 主 Flash | 16 MiB（128 Mbit），外置 | 器件说明图写 `W25Q128FVSIQ`，接口图背面却标 `GD25Q128`。两图均指向 128 Mbit 级容量，但**品牌和确切料号不一致**，以实板丝印为准。 |
| 存储扩展 | TF/microSD 卡座 | 图片只证明板上有卡座；本项目尚未把它作为固件数据存储。 |
| 显示、摄像头 | MIPI DSI、MIPI CSI 插座 | 图片称可接 MIPI 屏幕和摄像头；插座针序、排线方向与电压须另查板卡资料。 |
| 音频 | 板载麦克风、ES8311、NS4150B、PH2.0 双线喇叭接口 | 产品图片称可接 2 W 喇叭并有一路麦克风输入；功率与供电条件未在本项目实测。 |
| 控制与供电 | RESET、BOOT 按键，外接 5 V 供电插座，USB-C 烧录接口 | 接口图背面标 CH343，功能图把 USB 口描述为下载、通信和串口调试用途。CH343 是 USB 转串口器件，不能当作 USB 键盘 Host。 |
| GPIO | 两侧共 2 × 20 排针，功能图称 27 个剩余可编程 GPIO | 具体可用性还取决于本项目 CAN、C6、USB 与外设占用。 |

芯片能力可对照[乐鑫 ESP32-P4 数据手册](https://documentation.espressif.com/esp32-p4_datasheet_en.pdf)及[ESP32-C6-MINI-1 数据手册](https://documentation.espressif.com/esp32-c6-mini-1_mini-1u_datasheet_en.pdf)。这些数据手册不能代替果云板级原理图。

销售文字还说可将 Flash 换为 `W25Q256JVEIQ` 以取得 32 MiB；这属于改装建议，不代表当前板已安装 32 MiB。尤其要注意：销售文字所写的 `W25Q128FVSIQ` 是 [SOIC-8 208 mil](https://www.mouser.com/datasheet/2/949/w25q128fv_rev.m_05132016_kms-1489795.pdf)，而 Winbond 将 [`W25Q256JVEIQ` 列为 SON-8 8×6 mm](https://www.winbond.com/hq/product/code-storage-flash/qspi-nor/w25q-jv/?__locale=en&partNo=W25Q256JVEIQ)；两者不能仅凭型号视为同焊盘替换。实板闪存还可能是图上所示的 GD25Q128。更换前须核对实板封装、焊盘、供电和器件兼容性；改装后也要改构建的 Flash 大小、分区布局和整片镜像。当前仓库的正式构建配置仍是 **16 MiB**。

## 板上接口与 2 × 20 排针

观察方向：**C6 模块在上，USB-C 在下，正面朝向观察者**。下表按产品引脚图从上到下抄录；它是销售图片标注，尚非原理图连通性验证。

| 从上到下 | 左侧 | 右侧 |
| ---: | --- | --- |
| 1 | GPIO48 | GND |
| 2 | GPIO47 | GPIO49 |
| 3 | GND | GPIO50 |
| 4 | GPIO46 | GPIO51 |
| 5 | GPIO33 | GPIO52 |
| 6 | GPIO32 | GND |
| 7 | GPIO31 | GPIO2 |
| 8 | GND | GPIO3 |
| 9 | GPIO30 | GPIO4 |
| 10 | EN | GPIO5 |
| 11 | GPIO29 | GND |
| 12 | GPIO28 | GPIO7 |
| 13 | GND | GPIO8 |
| 14 | GPIO27 | GPIO20 |
| 15 | GPIO26 | GPIO21 |
| 16 | DP/GPIO25 | GND |
| 17 | DM/GPIO24 | GPIO22 |
| 18 | GND | GPIO23 |
| 19 | 5V | 3.3V |
| 20 | VBUS | 3.3V |

图中还标出 C6 烧录插座、5 V 外部供电插座、DSI/CSI 连接器和 PH2.0 喇叭插座。**`5V` 与 `VBUS` 是两个分别标注的排针**；照片不能证明它们是否直连、哪个是输入或输出、是否具备 USB Host 限流。接外设前应查果云原理图或测量。

## 与当前固件的关系

| 用途 | 当前软件占用或配置 |
| --- | --- |
| CAN1 BODY/VH | GPIO20 TX、GPIO21 RX。 |
| CAN2 CHASSIS/BODY | [CAN GPIO 默认配置](can_gpio_pure.h)为 GPIO22 TX、GPIO23 RX；[pin_config.h](pin_config.h) 的静态定义为 GPIO50/GPIO49。启动时可加载已保存的 CAN GPIO 映射，因此以设备实际配置和接线为准。 |
| CAN3 PARTY | GPIO26 TX、GPIO27 RX；当前默认映射与代码静态定义一致。 |
| C6 ESP-Hosted | GPIO6、14–19、54 由项目保留，不能分配给 CAN。 |
| USB Serial/JTAG | 项目保留 GPIO24/25，构建选 `USBMode=hwcdc` 和 `CDCOnBoot=cdc`；当前 `Serial` CAN 日志走这个控制器。 |

GPIO 分配来自 [pin_config.h](pin_config.h)、[can_gpio_pure.h](can_gpio_pure.h) 与 [固件入口](P4-CAN-Universal-v3.35.3.ino)。图片中的排针标签说明可接触这些引脚，但不说明其未被软件使用。

## USB 键盘接入判断

ESP32-P4 默认有三条不同的 USB 路径：[USB Serial/JTAG 用 GPIO24/25、USB 全速 OTG Host 用 GPIO26=D−/GPIO27=D+，高速 OTG Host 用芯片专用 `USB_DM/USB_DP`](https://docs.espressif.com/projects/esp-faq/en/latest/software-framework/peripherals/usb.html)。高速专用线与排针上的 `DM/GPIO24`、`DP/GPIO25` **不是同一对**。功能图写有“USB OTG 2.0 HS”，这证明芯片能力，但现有板卡图片没有标出高速专用线的外接接口。

板上的 USB-C 被标为烧录/串口调试口，背面可见 CH343；不能直接将 USB 键盘插到该口并期望 P4 枚举 HID。排针上的 GPIO24/25 默认用于固定功能的 USB Serial/JTAG，也不是保持当前配置时的键盘 Host 口。图片尚不能证明 USB-C 是否另接了原生 P4 USB 信号，因此这点最终需原理图确认。

**目前最明确的可实施路径**是利用已引出的 GPIO26/27 做 USB 全速 Host，把第三路 CAN 收发器改接到另一组可用 GPIO，例如图中引出的 GPIO28/29，并同步修改设备保存的 CAN GPIO 映射；要长期采用还应调整代码默认映射，防止配置复位后恢复到 26/27。这样会涉及实际重接线；在完成板卡电气核查前不改固件默认引脚。键盘的 5 V VBUS 应由经核实、可限流的 5 V 电源提供，共地；不能仅凭排针 `VBUS` 标签假定它是 Host 供电输出。高速专用 `USB_DM/USB_DP` 若在果云原理图或测试点中可用，也可重新评估无需迁移 CAN3 的方案。

软件上需要 USB Host/HID 驱动。ESP-IDF 的全速控制器选择为 `usb_host_config_t.peripheral_map = BIT1`；只在按下沿派发键码，再由普通任务调用现有动作入口。当前仓库尚无此实现。参考[乐鑫 USB Host 文档](https://docs.espressif.com/projects/esp-idf/en/stable/esp32p4/api-reference/peripherals/usb_host.html)和[ESP-IDF HID Host 示例](https://github.com/espressif/esp-idf/tree/v5.5.5/examples/peripherals/usb/host/hid)。

## BLE 键盘接入

板载 C6 的 BLE 通过 ESP-Hosted 供 P4 使用。固件用独立键盘任务连接一把 BLE HID 键盘：扫描广播 HID 服务 0x1812 的设备、配对并保存地址、断线自动重连、订阅 Boot Keyboard Input 0x2A22。键盘无需改动 CAN GPIO 或接 USB Host 供电。网页独立 `/keyboard` 页面可扫描、配对、学习按键并绑定车辆动作；绑定按 HID 修饰键掩码与 usage 保存于 `blekbd` NVS，只有新按下的键触发动作。学习期间暂时禁止键盘动作。键盘拥有自己的开关与自动重连设置；关闭后保留配对及绑定。键盘和 S3XY 共用 C6 BLE Host，扫描、配对和连接通过互斥锁串行执行，S3XY 重置保留键盘数据。

当前实现要求键盘支持 **BLE HID Boot Keyboard Input** 并接受无输入输出能力的安全配对。仅支持传统蓝牙、仅支持 2.4 GHz USB 接收器、必须输入配对码或仅提供 Report Protocol 的键盘不在这个实现的兼容范围内。尚需实板和具体键盘验证连接、重连与按键报告；目前没有宣称所有 BLE 键盘通用。

另一个独立问题是：代码把 CAN 日志写到原生 USB Serial/JTAG 的 `Serial`，而板卡图片将 USB-C 标为 CH343 串口烧录。**不能仅凭 USB-C 外形认定现有日志会通过该口出现**；要使用日志需确认实际数据线连接，或另行调整串口实现。此处只记录硬件差异，未改变固件的 USB 日志行为。
