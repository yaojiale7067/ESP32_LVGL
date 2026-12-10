/*
 * usart1.c - USART1 中断收发（PA9=TX, PA10=RX, 115200 8N1）
 *
 * 与 ESP32-S3 的第二串口对接：
 *   ESP32 TX(GPIO40) → PA10
 *   ESP32 RX(GPIO3)  ← PA9
 */

#include "usart1.h"

#include "stm32f10x.h"

#define RX_RING 128

static volatile char s_ring[RX_RING];
static volatile uint16_t s_head;
static volatile uint16_t s_tail;

void usart1_init(uint32_t pclk2_hz, uint32_t baud)
{
	/* PA9 复用推挽输出，PA10 浮空输入 */
	GPIOA->CRH &= ~(0xFFU << 4);           /* 清 PA9/PA10 的配置位 */
	GPIOA->CRH |= (0xBU << 4);             /* PA9: MODE=11 CNF=10 复用推挽 */
	GPIOA->CRH |= (0x4U << 8);             /* PA10: MODE=00 CNF=01 浮空输入 */

	RCC->APB2ENR |= RCC_APB2ENR_USART1EN;

	USART1->CR1 = 0;
	USART1->CR2 = 0;
	USART1->CR3 = 0;

	/* 波特率：BRR = pclk / baud，四舍五入 */
	uint32_t div = (pclk2_hz + baud / 2U) / baud;
	USART1->BRR = (uint16_t)div;

	/* 使能 RXNE 中断 + 收发 */
	USART1->CR1 = USART_CR1_RE | USART_CR1_TE | USART_CR1_RXNEIE | USART_CR1_UE;

	NVIC_SetPriority(USART1_IRQn, 1);
	NVIC_EnableIRQ(USART1_IRQn);
}

void usart1_write(const char * text)
{
	while (*text) {
		while (!(USART1->SR & USART_SR_TXE)) {
			/* 等发送缓冲空 */
		}
		USART1->DR = (uint8_t)(*text++);
	}
	while (!(USART1->SR & USART_SR_TC)) {
		/* 等最后一个字节移出 */
	}
}

void usart1_write_byte(char c)
{
	while (!(USART1->SR & USART_SR_TXE)) {
	}
	USART1->DR = (uint8_t)c;
}

bool usart1_read_byte(char * c)
{
	if (s_tail == s_head) {
		return false;
	}

	*c = s_ring[s_tail];
	s_tail = (uint16_t)((s_tail + 1) % RX_RING);
	return true;
}

/* 中断里只做入环，解析放在主循环 */
void USART1_IRQHandler(void)
{
	if (USART1->SR & USART_SR_RXNE) {
		char c = (char)(USART1->DR & 0xFF);     /* 读 DR 自动清 RXNE */
		uint16_t next = (uint16_t)((s_head + 1) % RX_RING);

		if (next != s_tail) {
			s_ring[s_head] = c;
			s_head = next;
		}
	}

	if (USART1->SR & USART_SR_ORE) {
		(void)USART1->DR;                       /* 清溢出 */
	}
}
