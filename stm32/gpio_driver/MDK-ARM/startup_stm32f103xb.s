;******************************************************************************
; startup_stm32f103xb.s - STM32F103C8T6 启动文件（ARM 汇编，Keil MDK v6 / armclang）
;
; 只做三件事：
;   1. 定义中断向量表（必须和参考手册的 IRQn 顺序一致）
;   2. 复位后把 .data 从 Flash 拷到 RAM、把 .bss 清零，然后调 main
;   3. 其余中断默认死循环，C 里定义同名函数即可覆盖
;******************************************************************************

Stack_Size      EQU     0x00000800          ; 2KB 栈
Heap_Size       EQU     0x00000200          ; 512B 堆（本工程不用 malloc）

                AREA    STACK, NOINIT, READWRITE, ALIGN=3
                EXPORT  __initial_sp
Stack_Mem       SPACE   Stack_Size
__initial_sp

                AREA    HEAP, NOINIT, READWRITE, ALIGN=3
                EXPORT  __heap_base
                EXPORT  __heap_limit
__heap_base
Heap_Mem        SPACE   Heap_Size
__heap_limit

                PRESERVE8
                THUMB

; ---------------- 中断向量表 ----------------
                AREA    RESET, DATA, READONLY
                EXPORT  __Vectors
                EXPORT  __Vectors_End
                EXPORT  __Vectors_Size

__Vectors       DCD     __initial_sp                ; 0  栈顶
                DCD     Reset_Handler               ; 1  复位
                DCD     NMI_Handler                 ; 2
                DCD     HardFault_Handler           ; 3
                DCD     MemManage_Handler           ; 4
                DCD     BusFault_Handler            ; 5
                DCD     UsageFault_Handler          ; 6
                DCD     0                           ; 7
                DCD     0                           ; 8
                DCD     0                           ; 9
                DCD     0                           ; 10
                DCD     SVC_Handler                 ; 11
                DCD     DebugMon_Handler            ; 12
                DCD     0                           ; 13
                DCD     PendSV_Handler              ; 14
                DCD     SysTick_Handler             ; 15
                DCD     WWDG_IRQHandler             ; 16
                DCD     PVD_IRQHandler              ; 17
                DCD     TAMPER_IRQHandler           ; 18
                DCD     RTC_IRQHandler              ; 19
                DCD     FLASH_IRQHandler            ; 20
                DCD     RCC_IRQHandler              ; 21
                DCD     EXTI0_IRQHandler            ; 22
                DCD     EXTI1_IRQHandler            ; 23
                DCD     EXTI2_IRQHandler            ; 24
                DCD     EXTI3_IRQHandler            ; 25
                DCD     EXTI4_IRQHandler            ; 26
                DCD     DMA1_Channel1_IRQHandler    ; 27
                DCD     DMA1_Channel2_IRQHandler    ; 28
                DCD     DMA1_Channel3_IRQHandler    ; 29
                DCD     DMA1_Channel4_IRQHandler    ; 30
                DCD     DMA1_Channel5_IRQHandler    ; 31
                DCD     DMA1_Channel6_IRQHandler    ; 32
                DCD     DMA1_Channel7_IRQHandler    ; 33
                DCD     ADC1_2_IRQHandler           ; 34
                DCD     USB_HP_CAN1_TX_IRQHandler   ; 35
                DCD     USB_LP_CAN1_RX0_IRQHandler  ; 36
                DCD     CAN1_RX1_IRQHandler         ; 37
                DCD     CAN1_SCE_IRQHandler         ; 38
                DCD     EXTI9_5_IRQHandler          ; 39
                DCD     TIM1_BRK_IRQHandler         ; 40
                DCD     TIM1_UP_IRQHandler          ; 41
                DCD     TIM1_TRG_COM_IRQHandler     ; 42
                DCD     TIM1_CC_IRQHandler          ; 43
                DCD     TIM2_IRQHandler             ; 44
                DCD     TIM3_IRQHandler             ; 45
                DCD     TIM4_IRQHandler             ; 46
                DCD     I2C1_EV_IRQHandler          ; 47
                DCD     I2C1_ER_IRQHandler          ; 48
                DCD     I2C2_EV_IRQHandler          ; 49
                DCD     I2C2_ER_IRQHandler          ; 50
                DCD     SPI1_IRQHandler             ; 51
                DCD     SPI2_IRQHandler             ; 52
                DCD     USART1_IRQHandler           ; 53
                DCD     USART2_IRQHandler           ; 54
                DCD     USART3_IRQHandler           ; 55  ← 级联串口
                DCD     EXTI15_10_IRQHandler        ; 56
                DCD     RTCAlarm_IRQHandler         ; 57
                DCD     USBWakeUp_IRQHandler        ; 58
__Vectors_End

__Vectors_Size  EQU     __Vectors_End - __Vectors

                AREA    |.text|, CODE, READONLY

; ---------------- 复位处理 ----------------
; 注意：不调用 SystemInit。时钟在 main.c 的 clock_init() 里自己做，
; 这样可以完全不依赖 DFP 包里的 system_stm32f1xx.c。
Reset_Handler   PROC
                EXPORT  Reset_Handler               [WEAK]
                IMPORT  __main
                LDR     R0, =__main
                BX      R0
                ENDP

; ---------------- 默认处理（C 里定义同名强符号即可覆盖）----------------
Default_Handler PROC
                EXPORT  NMI_Handler                 [WEAK]
                EXPORT  HardFault_Handler           [WEAK]
                EXPORT  MemManage_Handler           [WEAK]
                EXPORT  BusFault_Handler            [WEAK]
                EXPORT  UsageFault_Handler          [WEAK]
                EXPORT  SVC_Handler                 [WEAK]
                EXPORT  DebugMon_Handler            [WEAK]
                EXPORT  PendSV_Handler              [WEAK]
                EXPORT  SysTick_Handler             [WEAK]
                EXPORT  WWDG_IRQHandler             [WEAK]
                EXPORT  PVD_IRQHandler              [WEAK]
                EXPORT  TAMPER_IRQHandler           [WEAK]
                EXPORT  RTC_IRQHandler              [WEAK]
                EXPORT  FLASH_IRQHandler            [WEAK]
                EXPORT  RCC_IRQHandler              [WEAK]
                EXPORT  EXTI0_IRQHandler            [WEAK]
                EXPORT  EXTI1_IRQHandler            [WEAK]
                EXPORT  EXTI2_IRQHandler            [WEAK]
                EXPORT  EXTI3_IRQHandler            [WEAK]
                EXPORT  EXTI4_IRQHandler            [WEAK]
                EXPORT  DMA1_Channel1_IRQHandler    [WEAK]
                EXPORT  DMA1_Channel2_IRQHandler    [WEAK]
                EXPORT  DMA1_Channel3_IRQHandler    [WEAK]
                EXPORT  DMA1_Channel4_IRQHandler    [WEAK]
                EXPORT  DMA1_Channel5_IRQHandler    [WEAK]
                EXPORT  DMA1_Channel6_IRQHandler    [WEAK]
                EXPORT  DMA1_Channel7_IRQHandler    [WEAK]
                EXPORT  ADC1_2_IRQHandler           [WEAK]
                EXPORT  USB_HP_CAN1_TX_IRQHandler   [WEAK]
                EXPORT  USB_LP_CAN1_RX0_IRQHandler  [WEAK]
                EXPORT  CAN1_RX1_IRQHandler         [WEAK]
                EXPORT  CAN1_SCE_IRQHandler         [WEAK]
                EXPORT  EXTI9_5_IRQHandler          [WEAK]
                EXPORT  TIM1_BRK_IRQHandler         [WEAK]
                EXPORT  TIM1_UP_IRQHandler          [WEAK]
                EXPORT  TIM1_TRG_COM_IRQHandler     [WEAK]
                EXPORT  TIM1_CC_IRQHandler          [WEAK]
                EXPORT  TIM2_IRQHandler             [WEAK]
                EXPORT  TIM3_IRQHandler             [WEAK]
                EXPORT  TIM4_IRQHandler             [WEAK]
                EXPORT  I2C1_EV_IRQHandler          [WEAK]
                EXPORT  I2C1_ER_IRQHandler          [WEAK]
                EXPORT  I2C2_EV_IRQHandler          [WEAK]
                EXPORT  I2C2_ER_IRQHandler          [WEAK]
                EXPORT  SPI1_IRQHandler             [WEAK]
                EXPORT  SPI2_IRQHandler             [WEAK]
                EXPORT  USART1_IRQHandler           [WEAK]
                EXPORT  USART2_IRQHandler           [WEAK]
                EXPORT  USART3_IRQHandler           [WEAK]
                EXPORT  EXTI15_10_IRQHandler        [WEAK]
                EXPORT  RTCAlarm_IRQHandler         [WEAK]
                EXPORT  USBWakeUp_IRQHandler        [WEAK]

NMI_Handler
HardFault_Handler
MemManage_Handler
BusFault_Handler
UsageFault_Handler
SVC_Handler
DebugMon_Handler
PendSV_Handler
SysTick_Handler
WWDG_IRQHandler
PVD_IRQHandler
TAMPER_IRQHandler
RTC_IRQHandler
FLASH_IRQHandler
RCC_IRQHandler
EXTI0_IRQHandler
EXTI1_IRQHandler
EXTI2_IRQHandler
EXTI3_IRQHandler
EXTI4_IRQHandler
DMA1_Channel1_IRQHandler
DMA1_Channel2_IRQHandler
DMA1_Channel3_IRQHandler
DMA1_Channel4_IRQHandler
DMA1_Channel5_IRQHandler
DMA1_Channel6_IRQHandler
DMA1_Channel7_IRQHandler
ADC1_2_IRQHandler
USB_HP_CAN1_TX_IRQHandler
USB_LP_CAN1_RX0_IRQHandler
CAN1_RX1_IRQHandler
CAN1_SCE_IRQHandler
EXTI9_5_IRQHandler
TIM1_BRK_IRQHandler
TIM1_UP_IRQHandler
TIM1_TRG_COM_IRQHandler
TIM1_CC_IRQHandler
TIM2_IRQHandler
TIM3_IRQHandler
TIM4_IRQHandler
I2C1_EV_IRQHandler
I2C1_ER_IRQHandler
I2C2_EV_IRQHandler
I2C2_ER_IRQHandler
SPI1_IRQHandler
SPI2_IRQHandler
USART1_IRQHandler
USART2_IRQHandler
USART3_IRQHandler
EXTI15_10_IRQHandler
RTCAlarm_IRQHandler
USBWakeUp_IRQHandler
                B       .
                ENDP

                ALIGN

                END
