/*
 * stm32f103_regs.h - STM32F103 寄存器定义（自带，不依赖 CMSIS / DFP 包）
 *
 * 只包含本工程用到的外设：RCC / FLASH / GPIOA / GPIOB / USART3 / NVIC。
 * 这样 Keil 工程不需要 CMSIS 组件，也不需要 core_cm3.h —— 换台电脑照样能编。
 */

#ifndef STM32F103_REGS_H
#define STM32F103_REGS_H

#include <stdint.h>

/* ---------------- 基础类型 ---------------- */

typedef struct {
	volatile uint32_t CR;
	volatile uint32_t CFGR;
	volatile uint32_t CIR;
	volatile uint32_t APB2RSTR;
	volatile uint32_t APB1RSTR;
	volatile uint32_t AHBENR;
	volatile uint32_t APB2ENR;
	volatile uint32_t APB1ENR;
	volatile uint32_t BDCR;
	volatile uint32_t CSR;
} RCC_TypeDef;

typedef struct {
	volatile uint32_t ACR;
	volatile uint32_t KEYR;
	volatile uint32_t OPTKEYR;
	volatile uint32_t SR;
	volatile uint32_t CR;
	volatile uint32_t AR;
	volatile uint32_t RESERVED;
	volatile uint32_t OBR;
	volatile uint32_t WRPR;
} FLASH_TypeDef;

typedef struct {
	volatile uint32_t CRL;
	volatile uint32_t CRH;
	volatile uint32_t IDR;
	volatile uint32_t ODR;
	volatile uint32_t BSRR;
	volatile uint32_t BRR;
	volatile uint32_t LCKR;
} GPIO_TypeDef;

typedef struct {
	volatile uint32_t SR;
	volatile uint32_t DR;
	volatile uint32_t BRR;
	volatile uint32_t CR1;
	volatile uint32_t CR2;
	volatile uint32_t CR3;
	volatile uint32_t GTPR;
} USART_TypeDef;

typedef struct {
	volatile uint32_t ISER[8];
	uint32_t RESERVED0[24];
	volatile uint32_t ICER[8];
	uint32_t RESERVED1[24];
	volatile uint32_t ISPR[8];
	uint32_t RESERVED2[24];
	volatile uint32_t ICPR[8];
	uint32_t RESERVED3[24];
	volatile uint32_t IABR[8];
	uint32_t RESERVED4[56];
	volatile uint8_t  IP[240];
} NVIC_TypeDef;

/* ---------------- 基址 ---------------- */

#define RCC      ((RCC_TypeDef *)   0x40021000UL)
#define FLASH    ((FLASH_TypeDef *) 0x40022000UL)
#define GPIOA    ((GPIO_TypeDef *)  0x40010800UL)
#define GPIOB    ((GPIO_TypeDef *)  0x40010C00UL)
#define USART3   ((USART_TypeDef *) 0x40004800UL)
#define NVIC     ((NVIC_TypeDef *)  0xE000E100UL)

/* ---------------- RCC ---------------- */

#define RCC_CR_HSEON            (1UL << 16)
#define RCC_CR_HSERDY           (1UL << 17)
#define RCC_CR_PLLON            (1UL << 24)
#define RCC_CR_PLLRDY           (1UL << 25)

#define RCC_CFGR_SW             (3UL << 0)
#define RCC_CFGR_SW_PLL         (2UL << 0)
#define RCC_CFGR_SWS            (3UL << 2)
#define RCC_CFGR_SWS_PLL        (2UL << 2)
#define RCC_CFGR_HPRE           (0xFUL << 4)      /* AHB 预分频字段 */
#define RCC_CFGR_HPRE_DIV1      (0UL << 4)
#define RCC_CFGR_PPRE1          (0x7UL << 8)      /* APB1 预分频字段 */
#define RCC_CFGR_PPRE1_DIV2     (4UL << 8)
#define RCC_CFGR_PPRE2          (0x7UL << 11)     /* APB2 预分频字段 */
#define RCC_CFGR_PPRE2_DIV1     (0UL << 11)
#define RCC_CFGR_PLLSRC         (1UL << 16)       /* PLL 时钟源字段 */
#define RCC_CFGR_PLLSRC_HSE     (1UL << 16)
#define RCC_CFGR_PLLMULL        (0xFUL << 18)
#define RCC_CFGR_PLLMULL9       (7UL << 18)

#define RCC_APB2ENR_AFIOEN      (1UL << 0)
#define RCC_APB2ENR_IOPAEN      (1UL << 2)
#define RCC_APB2ENR_IOPBEN      (1UL << 3)
#define RCC_APB2ENR_USART1EN    (1UL << 14)

#define RCC_APB1ENR_USART2EN    (1UL << 17)
#define RCC_APB1ENR_USART3EN    (1UL << 18)

/* ---------------- FLASH ---------------- */

#define FLASH_ACR_PRFTBE        (1UL << 4)
#define FLASH_ACR_LATENCY_2     (2UL << 0)

/* ---------------- USART ---------------- */

#define USART_SR_TXE            (1UL << 7)
#define USART_SR_TC             (1UL << 6)
#define USART_SR_RXNE           (1UL << 5)
#define USART_SR_ORE            (1UL << 3)

#define USART_CR1_RE            (1UL << 2)
#define USART_CR1_TE            (1UL << 3)
#define USART_CR1_RXNEIE        (1UL << 5)
#define USART_CR1_UE            (1UL << 13)

/* ---------------- 中断号 ---------------- */

#define USART1_IRQn             37
#define USART2_IRQn             38
#define USART3_IRQn             39

/* ---------------- CMSIS 常用内建函数的替代 ---------------- */

static inline void nvic_enable_irq(uint32_t irq)
{
	NVIC->ISER[irq >> 5] = 1UL << (irq & 0x1F);
}

static inline void nvic_set_priority(uint32_t irq, uint8_t prio)
{
	NVIC->IP[irq] = (uint8_t)(prio << 4);
}

static inline void __NOP(void)
{
	__asm volatile ("nop");
}

static inline void __WFI(void)
{
	__asm volatile ("wfi");
}

#endif
