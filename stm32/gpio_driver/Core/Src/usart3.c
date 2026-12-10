/*
 * usart3.c - 与 ESP32-S3 的级联串口（USART3，PB10=TX / PB11=RX，115200 8N1）
 *
 * 为什么用 USART3 而不是 USART1：
 *   这块 STM32 没有 SWD 调试口，只能用出厂 UART bootloader 烧写，
 *   而 bootloader 固定占用 USART1（PA9/PA10）。所以 PA9/PA10 必须一直空着，
 *   级联链路改走 USART3。
 */

#include "usart3.h"

#include "stm32f103_regs.h"

#define RX_RING 128

static volatile char s_ring[RX_RING];
static volatile uint16_t s_head;
static volatile uint16_t s_tail;

void link_uart_init(uint32_t pclk1_hz, uint32_t baud)
{
	/* PB10 = USART3_TX：复用推挽；PB11 = USART3_RX：浮空输入 */
	GPIOB->CRH &= ~(0xFFU << 8);           /* 清 PB10/PB11 配置位 */
	GPIOB->CRH |= (0xBU << 8);             /* PB10: MODE=11 CNF=10 */
	GPIOB->CRH |= (0x4U << 12);            /* PB11: MODE=00 CNF=01 */

	RCC->APB1ENR |= RCC_APB1ENR_USART3EN;

	USART3->CR1 = 0;
	USART3->CR2 = 0;
	USART3->CR3 = 0;

	/* USART3 挂在 APB1，72MHz 主频下 APB1 = 36MHz */
	uint32_t div = (pclk1_hz + baud / 2U) / baud;
	USART3->BRR = (uint16_t)div;

	USART3->CR1 = USART_CR1_RE | USART_CR1_TE | USART_CR1_RXNEIE | USART_CR1_UE;

	nvic_set_priority(USART3_IRQn, 1);
	nvic_enable_irq(USART3_IRQn);
}

void link_write(const char * text)
{
	while (*text) {
		while (!(USART3->SR & USART_SR_TXE)) {
		}
		USART3->DR = (uint8_t)(*text++);
	}
	while (!(USART3->SR & USART_SR_TC)) {
	}
}

void link_write_byte(char c)
{
	while (!(USART3->SR & USART_SR_TXE)) {
	}
	USART3->DR = (uint8_t)c;
}

bool link_read_byte(char * c)
{
	if (s_tail == s_head) {
		return false;
	}

	*c = s_ring[s_tail];
	s_tail = (uint16_t)((s_tail + 1) % RX_RING);
	return true;
}

void USART3_IRQHandler(void)
{
	if (USART3->SR & USART_SR_RXNE) {
		char c = (char)(USART3->DR & 0xFF);
		uint16_t next = (uint16_t)((s_head + 1) % RX_RING);

		if (next != s_tail) {
			s_ring[s_head] = c;
			s_head = next;
		}
	}

	if (USART3->SR & USART_SR_ORE) {
		(void)USART3->DR;
	}
}
