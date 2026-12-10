# STM32F103C8T6 GPIO 驱动板（Keil MDK v6）

ESP32-S3 的级联从机：接收第二串口上的 ASCII 命令，驱动 32 路 GPIO。

- 主控：STM32F103C8T6（Blue Pill / 最小系统板）
- 编译：**Keil MDK v6（ARM Compiler 6）**
- 时钟：HSE 8 MHz × 9 = 72 MHz
- 级联串口：**USART3，PB10 = TX，PB11 = RX**，115200 8N1
- 烧写串口：**USART1，PA9/PA10**（出厂 bootloader，保持空着，见 FLASH_NO_SWD.md）

## 与 ESP32-S3 的连接

| ESP32-S3 | 方向 | STM32F103 |
|---|---|---|
| GPIO40 (TX) | → | **PB11**（USART3_RX） |
| GPIO3 (RX) | ← | **PB10**（USART3_TX） |
| GND | — | GND |

⚠️ 两块板各自供电时**必须共地**；ST 板不要用 5V 直接接 ESP32 的 3V3。

## 编译（Keil MDK v6）

工程文件已经做好了，**双击打开，按 F7 就能编译**：

```
stm32/gpio_driver/MDK-ARM/gpio_driver.uvprojx
```

产物在 `MDK-ARM/Objects/gpio_driver.hex`。

工程里已经配好：

| 项目 | 值 |
|---|---|
| Device | STM32F103C8 |
| Compiler | ARM Compiler 6（AC6） |
| 宏定义 | `STM32F103xB` |
| 头文件路径 | `..\Core\Inc` |
| 分散加载 | `STM32F103C8.sct`（64KB Flash / 20KB RAM） |
| 输出 | `gpio_driver.hex`（勾了 Create HEX File） |
| 源文件 | `startup_stm32f103xb.s` + `main.c` + `gpio_map.c` + `usart3.c` + `keys.c` |

启动文件是本工程自带的（`MDK-ARM/startup_stm32f103xb.s`，含完整向量表，USART3_IRQHandler 在第 55 项），
寄存器定义也是自带的（`Core/Inc/stm32f103_regs.h`，只写了用到的 RCC/FLASH/GPIO/USART3/NVIC），
**不依赖 CMSIS 组件、不需要 `core_cm3.h`、也不需要 DFP 包里的任何头文件**。

> 之前编译报 `core_cm3.h not found` 就是因为缺 CMSIS 组件；现在这条路已经不需要了。
> 器件仍然选 STM32F103C8，只是为了拿到 Flash 下载算法（调试/下载用），编译本身不依赖它。

编译产物约 6–8 KB（寄存器级，无 HAL、无 RTOS）。

## 烧写（无 SWD）

```powershell
stm32flash -w MDK-ARM\Objects\gpio_driver.hex -v -g 0x0 -b 115200 COM7
```

BOOT0 接 1 → 复位 → 烧写 → BOOT0 回 0 → 复位。接线与细节见 [FLASH_NO_SWD.md](FLASH_NO_SWD.md)。

## 串口协议

ASCII 行，`\n` 结尾。ESP32 侧 `sio` 命令、或任意串口助手（115200）均可直接调试。

| 命令 | 回复 | 说明 |
|---|---|---|
| `PING` | `PONG gpio-driver 1.0` | 心跳 |
| `OUT <pin> <0\|1>` | `OK OUT <pin> <0\|1>` | 设置输出电平 |
| `IN <pin>` | `VAL <pin> <0\|1>` | 读回电平 |
| `MODE <pin> <0\|1>` | `OK MODE <pin> <0\|1>` | 0=输入（浮空），1=输出（推挽 2 MHz） |
| `ALL <0\|1>` | `OK ALL <0\|1>` | 全部输出同时置位 |
| `KEYS` | `KEYS <两位十六进制>` | 查询按键位图 |
| `KEYSCAN <0\|1>` | `OK KEYSCAN <0\|1>` | 开关按键主动上报 |
| `RESET` | `OK RESET` | 全部恢复输出、电平清零 |
| 非法参数 | `ERR pin` / `ERR value` / `ERR range` / `ERR unknown` | — |

上电会主动发一行 `READY gpio-driver 1.0`。
按键变化时主动上报 `KEY <idx> <0|1>`（1 = 按下）。

## 按键（上下左右 + ENTER + ESC）

按键接在 **PA0~PA7**，另一端接 **GND**，内部上拉，按下为低电平。
20ms 去抖，只在变化时上报。

| idx | 引脚 | ESP32 语义 | 主菜单 | 详情页 |
|---|---|---|---|---|
| 0 | PA0 | UP | 焦点上移 | 由屏幕决定 |
| 1 | PA1 | DOWN | 焦点下移 | 由屏幕决定 |
| 2 | PA2 | LEFT | — | 文件：退回上一级 |
| 3 | PA3 | RIGHT | 等同 ENTER | 文件：进入目录 |
| 4 | PA4 | ENTER | 打开当前项 | 执行（继电器翻转 / 输出翻转） |
| 5 | PA5 | ESC | — | 返回主菜单 |
| 6 | PA6 | 预留 | — | — |
| 7 | PA7 | 预留 | — | — |

接线示例（6 个独立轻触开关）：

```
PA0 ──┬── 开关 ── GND     (UP)
PA1 ──┼── 开关 ── GND     (DOWN)
PA2 ──┼── 开关 ── GND     (LEFT)
PA3 ──┼── 开关 ── GND     (RIGHT)
PA4 ──┼── 开关 ── GND     (ENTER)
PA5 ──┴── 开关 ── GND     (ESC)
```

共享一根 GND 即可，无需外部上拉电阻。

## 逻辑引脚映射

**PA0..PA7 已分配给按键**，输出从下面这张表取：

| 逻辑号 | 物理引脚 | | 逻辑号 | 物理引脚 |
|---|---|---|---|---|
| 0..15 | PB0..PB15 | | 20 | PB3 |
| 16 | PA8 | | 21 | PB4 |
| 17 | PA11 | | 22 | PB5 |
| 18 | PA12 | | 23 | PB6 |
| 19 | PA15 | | | |

保留未用：**PA0..PA7**（按键）、**PA9 / PA10**（USART1 bootloader 烧写口）、**PB10 / PB11**（USART3 级联）、**PA13 / PA14**（SWD，本板未引出）。

要改成自己的顺序，只改 `Core/Src/gpio_map.c` 里的 `kMap[]` 表即可。

## 驱动能力

每路是 3.3V 推挽 2 MHz 输出，**不能直驱继电器线圈**，接继电器模块（带光耦/三极管）
或 ULN2803 / 74HC245 一类缓冲。感性负载记得加续流二极管。
