# data_stream — CC2340R5 BLE ADC 数据流传输

基于 TI CC2340R5（CC23xx 系列）的 BLE 数据流示例项目。在 TI BLE SDK data_stream 模板基础上修改，通过 ADC 定时采集 DIO23（AIN_C0C2 通道）的电压值，经 BLE Notification 实时推送至手机 App。

## 演示

**采集 3.3V 输入：**

![c0c2通道采集3.3V](c0c2_3.3V.jpg)

**采集 0V 输入：**

![c0c2通道采集0V](c0c2_0V.jpg)

> 演示使用 BTool / LightBlue 等 App 连接设备，开启 Notification 后实时接收 ADC 采样数据。

## 功能说明

- **ADC 通道**：AIN_C0C2（DIO23），12-bit 精度
- **采样频率**：100ms 定时采样（10Hz），可通过 `ADC_SAMPLE_PERIOD_MS` 修改
- **数据格式**：每次发送 2 字节 `[高字节, 低字节]`，原始 12-bit ADC 值
- **BLE 传输**：手机开启 Notification 后自动启动采样，断开后停止
- **RTOS**：FreeRTOS + BLEAppUtil 框架

## 硬件

| 项目 | 说明 |
|------|------|
| 芯片 | CC2340R5 |
| 开发板 | LP-EM-CC2340R5 |
| ADC 引脚 | DIO23（AIN_C0C2） |
| IDE | CCS Theia |
| SDK | SimpleLink CC23xx SDK |

## 项目结构

```
data_stream/
├── app/
│   ├── Profiles/
│   │   ├── app_data_stream.c   # ADC 采集 + BLE Notification 发送（核心修改）
│   │   └── app_dev_info.c      # 设备信息服务
│   ├── app_main.c              # 应用主入口
│   ├── app_peripheral.c        # BLE 外设角色
│   ├── app_connection.c        # 连接管理
│   ├── app_pairing.c           # 配对管理
│   └── app_data.c              # 数据处理
├── common/                     # BLE SDK 公共模块
│   ├── BLEAppUtil/             # BLEAppUtil 框架
│   ├── Profiles/data_stream/   # Data Stream Profile
│   ├── Services/data_stream/   # Data Stream GATT Service
│   └── Startup/
├── main_freertos.c             # FreeRTOS 入口
├── data_stream.syscfg          # SysConfig（ADC/BLE 配置）
├── cc2340_freertos.cmd         # 链接脚本
└── targetConfigs/
    └── CC2340R5.ccxml          # 目标器件配置
```

## 核心修改

相比 SDK 原始 data_stream 示例，主要改动在 `app/Profiles/app_data_stream.c`：

1. 引入 `ti/drivers/ADC.h`，手动调用 `ADC_init()` + `ADC_open()`
2. 创建 FreeRTOS 软件定时器，每 100ms 触发一次 ADC 采样
3. 在 BLEAppUtil 任务上下文中调用 `ADC_convert()`，采样完成后通过 `DSP_sendData()` 发送 2 字节数据
4. SysConfig（`data_stream.syscfg`）中添加 ADC 实例，配置为 DIO23（AIN_C0C2）

## 编译与烧录

1. 用 CCS Theia 打开工程（Import → Existing CCS Eclipse Project）
2. 确认 SDK 路径配置正确
3. Build → 生成 `Release/data_stream.hex`
4. 通过 XDS110 烧录到 LP-EM-CC2340R5

## 手机端测试

1. 下载 **LightBlue** 或 **BTool**
2. 扫描并连接设备（名称 `data_stream`）
3. 找到 Data Stream Service → 开启 Notification
4. 实时接收 2 字节 ADC 数据，高字节 × 256 + 低字节 = 原始 ADC 值

## 作者

kuimu
