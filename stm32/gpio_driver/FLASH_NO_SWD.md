# 没有 SWD，怎么烧 STM32F103C8T6

STM32 出厂自带的 **System Memory Bootloader** 支持 UART 下载，占用 **USART1：PA9 (TX) / PA10 (RX)**。
本工程特意把级联串口放在 USART3（PB10/PB11），因此 PA9/PA10 全程空闲，烧写不会和运行冲突。

## 一、进入下载模式

| BOOT0 | BOOT1 | 启动位置 |
|---|---|---|
| **1** | 0 | System Memory（下载模式） |
| 0 | 0 | Main Flash（正常运行） |

步骤：

1. 把 **BOOT0 跳线接到 1**（Blue Pill 上是 BOOT0 跳帽，从 `0` 挪到 `1`）
2. 按一下 **RESET**（或断电重上电）
3. 此时芯片不再跑用户程序，而是等 PC 通过 USART1 下载
4. 烧完把 **BOOT0 接回 0**，再按 RESET

## 二、接线（USB-TTL 模块）

| USB-TTL | STM32 | 说明 |
|---|---|---|
| TXD | **PA10** | 模块发 → 芯片收 |
| RXD | **PA9** | 芯片发 → 模块收 |
| GND | GND | 必接 |
| 3V3 | 3V3 | 或由 STM32 板自身供电 |

⚠️ 烧写时把 ESP32 侧断开（GPIO40/GPIO3 悬空即可，它们接的是 USART3 的 PB10/PB11，本来就不冲突；
但为避免电平干扰，建议直接拔掉这两根线）。

## 三、烧写命令

### 方式 A：stm32flash（命令行，推荐）

```powershell
# 安装：scoop install stm32flash  或从 https://github.com/stm32flash/stm32flash 编译
# 先确认端口
stm32flash COM7

# 写入（-b 115200，bootloader 自动切到 8E1）
stm32flash -w gpio_driver.hex -v -g 0x0 -b 115200 COM7
```

- `-g 0x0` 写完直接跳转到用户程序（省得手动复位）
- 若模块是 CH340，端口号一般是 COM7/COM8

### 方式 B：STM32CubeProgrammer（图形界面）

1. 打开 CubeProgrammer → 左上角选 **UART**
2. Port 选 USB-TTL 的 COM，Baudrate `115200`，Parity **Even**
3. `Connect` → 识别到 `Device ID 0x410`（F103 中容量）
4. `Erase & Programming` → 选 `.hex` 或 `.bin`，Start Address `0x08000000`
5. 烧完点 `Disconnect`，BOOT0 回 0，复位

### 方式 C：FlyMcu（国内常用）

端口选 COM，波特率 115200，"校验" 与 "编程后执行" 勾上，选 hex 文件，点"开始编程"。

## 四、Keil 里生成 hex

`Options for Target → Output` 勾选 **Create HEX File**。
`User` 页可加 After Build 命令，但**Keil 不支持 STM32 的 UART ISP**，
下载动作必须交给上面三种工具之一。

## 五、常见问题

| 现象 | 原因 |
|---|---|
| `Failed to init device` / 连不上 | BOOT0 没接 1，或没复位 |
| 能连上但写入失败 | 波特率太高，降到 57600 或 115200 |
| 写完不运行 | BOOT0 还是 1，或没复位 |
| 运行后 ESP32 收不到 `READY` | 级联线接错：ESP32 GPIO40→**PB11**（不是 PA10），GPIO3←**PB10** |

## 六、级联线最终接线（改到 USART3 之后）

```
ESP32-S3 GPIO40 (TX) ──→ STM32 PB11 (USART3_RX)
ESP32-S3 GPIO3  (RX) ←── STM32 PB10 (USART3_TX)
GND ──────────────────── GND
5V  ──────────────────── 5V
```

PA9/PA10 保持空着，随时可以插 USB-TTL 重新烧写，不用拆线。
