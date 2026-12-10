# 第二块 STM32F103C8T6（Keil MDK v6）

同一套代码模板，独立工程、独立固件，用于第二块板（例如另一组继电器、
传感器采集、或电机驱动级）。两块板都用 **Keil MDK v6 + ARM Compiler 6**。

## 与第一块的区别

| 项目 | gpio_driver（第一块） | second_board（第二块） |
|---|---|---|
| 逻辑引脚数 | 32（PB0..PB15 + PA0..PA8 等） | 16（PB8..PB15 + PA0..PA7） |
| 协议 | 相同 | 相同 |
| 串口 | USART1 115200 | USART1 115200 |
| 用途 | 通用 GPIO 驱动 | 预留（按需改 `gpio_map.c`） |

两块板的地址/区分：目前协议没有设备地址，**一块板接一路 UART**。
若要在同一条总线挂两块，把 `main.c` 里的 `handle_line()` 前面加一层地址过滤
（例如 `@1 OUT 3 1`），回复带 `@1`，本工程预留了这种扩展空间。

## 建立工程

与 `../gpio_driver/README.md` 的步骤完全相同，只把工程名改成 `second_board`：

1. 新建工程，器件 `STM32F103C8`
2. RTE 勾 `Device → Startup`
3. 加入 `Core/Src/main.c`、`usart1.c`、`gpio_map.c`，`Core/Inc` 进 Include Paths
4. ARM Compiler 6 + Use MicroLIB + 宏 `STM32F103xB`
5. ST-Link 下载

## 硬件

- 供电 3.3V，与 ESP32 共地
- PA9 → ESP32 GPIO3（RX），PA10 → ESP32 GPIO40（TX）
  若两块 STM32 都要挂到 ESP32，需要 ESP32 再开一路串口（UART2），
  接线方式与第一块完全一致。

## 引脚表（第二块）

| 逻辑号 | 物理引脚 |
|---|---|
| 0..7 | PB8..PB15 |
| 8..15 | PA0..PA7 |

改法同上：只改 `Core/Src/gpio_map.c` 的 `kMap[]`。
