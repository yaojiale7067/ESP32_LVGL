/*
 * keys.c - 按键扫描（PA0..PA7，上拉输入，低电平有效）
 *
 * 20ms 去抖，只在状态变化时通过回调上报，避免刷屏。
 * 上报格式由 main.c 决定：KEY <idx> <0|1>，1 = 按下。
 */

#include "keys.h"

#include "stm32f103_regs.h"
#include "usart3.h"

#include <stdio.h>

#define KEY_COUNT   8
#define KEY_MASK    0xFFU
#define DEBOUNCE_N  4          /* 每次扫描间隔 5ms，4 次 = 20ms */

static uint8_t s_stable;       /* 已确认的键状态位图 */
static uint8_t s_counter[KEY_COUNT];
static uint8_t s_last_reported;
static uint8_t s_auto_report = 1;

void keys_init(void)
{
	RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;

	/* PA0..PA7：输入 + 上拉（CNF=10, MODE=00, ODR=1 选上拉） */
	GPIOA->CRL &= ~0xFFFFFFFFU;
	GPIOA->CRL |= 0x88888888U;
	GPIOA->ODR |= 0x00FFU;

	s_stable = 0;
	s_last_reported = 0;

	for (uint8_t i = 0; i < KEY_COUNT; i++) {
		s_counter[i] = 0;
	}
}

uint8_t keys_raw(void)
{
	/* 低电平 = 按下，这里翻成 1 = 按下 */
	return (uint8_t)(~GPIOA->IDR & KEY_MASK);
}

void keys_set_auto_report(uint8_t on)
{
	s_auto_report = on ? 1 : 0;
}

void keys_scan(void)
{
	uint8_t raw = keys_raw();

	for (uint8_t i = 0; i < KEY_COUNT; i++) {
		uint8_t bit = (uint8_t)(1U << i);
		bool pressed = (raw & bit) != 0;

		if (pressed == ((s_stable & bit) != 0)) {
			s_counter[i] = 0;
			continue;
		}

		/* 状态和稳定值不一致：连续 4 次才认 */
		if (++s_counter[i] >= DEBOUNCE_N) {
			s_counter[i] = 0;
			s_stable ^= bit;

			if (s_auto_report) {
				char buf[24];

				snprintf(buf, sizeof(buf), "KEY %d %d\n",
					 i, (s_stable & bit) ? 1 : 0);
				link_write(buf);
				s_last_reported = s_stable;
			}
		}
	}
}

uint8_t keys_state(void)
{
	return s_stable;
}
