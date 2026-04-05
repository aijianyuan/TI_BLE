## 2026-04-04 | 添加 ADC 采样通过蓝牙发送到手机

**完成：**
- `data_stream.syscfg`：添加 ADC 模块实例 `CONFIG_ADC_0`，引脚分配 DIO23
- `app/Profiles/app_data_stream.c`：
  - 打开 ADC（`ADC_open`）
  - 创建 FreeRTOS 软件定时器（周期 100ms，自动重载）
  - CCC 开启时启动定时器，关闭时停止定时器
  - 定时器回调通过 `BLEAppUtil_invokeFunctionNoData` 切换到 BLEAppUtil 任务上下文，再调用 `ADC_convert` + `DSP_sendData` 发送 2 字节原始值（大端序）

**问题：** 无

**解决：** 使用 `BLEAppUtil_invokeFunctionNoData` 保证 BLE 栈调用线程安全（timer daemon task 未注册 iCall）
