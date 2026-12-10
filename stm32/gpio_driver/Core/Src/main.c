/*
 * main.c - STM32F103C8T6 GPIO 驱动板（ESP32-S3 的级联从机）
 *
 * 时钟：HSE 8MHz × 9 = 72MHz
 * 级联串口：USART3 PB10(TX) / PB11(RX)，115200 8N1
 * 烧写串口：USART1 PA9/PA10（出厂 bootloader，保持空闲）
 * 协议：ASCII 行，见 README.md
 */

#include "stm32f103_regs.h"

#include "gpio_map.h"
#include "usart3.h"
#include "keys.h"

#include <stdio.h>

#define FW_VERSION "gpio-driver 1.0"


static void clock_init(void)
{
	/* 打开 HSE 并等就绪 */
	RCC->CR |= RCC_CR_HSEON;
	while (!(RCC->CR & RCC_CR_HSERDY)) {
	}

	/* Flash 2 个等待周期（72MHz 必需） */
	FLASH->ACR = FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY_2;

	/* PLL: HSE × 9 = 72MHz */
	RCC->CFGR &= ~(RCC_CFGR_PLLSRC | RCC_CFGR_PLLMULL | RCC_CFGR_HPRE |
		       RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);
	RCC->CFGR |= RCC_CFGR_PLLSRC_HSE | RCC_CFGR_PLLMULL9;
	RCC->CFGR |= RCC_CFGR_HPRE_DIV1 | RCC_CFGR_PPRE1_DIV2 | RCC_CFGR_PPRE2_DIV1;

	RCC->CR |= RCC_CR_PLLON;
	while (!(RCC->CR & RCC_CR_PLLRDY)) {
	}

	/* 切到 PLL 作为系统时钟 */
	RCC->CFGR &= ~RCC_CFGR_SW;
	RCC->CFGR |= RCC_CFGR_SW_PLL;
	while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {
	}
}

/* ---------------- 命令解析 ---------------- */

static char s_line[64];
static uint8_t s_len;

static int parse_int(const char * s, int * out)
{
	int v = 0;
	int digits = 0;

	while (*s == ' ') {
		s++;
	}
	while (*s >= '0' && *s <= '9') {
		v = v * 10 + (*s - '0');
		s++;
		digits++;
	}
	if (digits == 0) {
		return 0;
	}
	*out = v;
	return 1;
}

static void reply_ok(const char * what, int a, int b, int has_b)
{
	char buf[48];

	if (has_b) {
		snprintf(buf, sizeof(buf), "OK %s %d %d\n", what, a, b);
	} else {
		snprintf(buf, sizeof(buf), "OK %s %d\n", what, a);
	}
	link_write(buf);
}

static void handle_line(char * line)
{
	/* 去掉行尾空格 */
	int n = 0;

	while (line[n]) {
		if (line[n] == '\r' || line[n] == '\n') {
			line[n] = 0;
			break;
		}
		n++;
	}

	if (line[0] == 0) {
		return;
	}

	if (line[0] == 'P' && line[1] == 'I') {           /* PING */
		link_write("PONG " FW_VERSION "\n");
		return;
	}

	if (line[0] == 'O' && line[1] == 'U') {           /* OUT <pin> <0|1> */
		int pin = 0, val = 0;

		if (!parse_int(line + 3, &pin)) {
			link_write("ERR pin\n");
			return;
		}
		const char * p = line + 3;

		while (*p == ' ' || (*p >= '0' && *p <= '9')) {
			p++;
		}
		if (!parse_int(p, &val)) {
			link_write("ERR value\n");
			return;
		}
		if (!gpio_map_write((uint8_t)pin, (uint8_t)(val ? 1 : 0))) {
			link_write("ERR range\n");
			return;
		}
		reply_ok("OUT", pin, val ? 1 : 0, 1);
		return;
	}

	if (line[0] == 'I' && line[1] == 'N') {           /* IN <pin> */
		int pin = 0;
		uint8_t v = 0;

		if (!parse_int(line + 2, &pin) ||
		    !gpio_map_read((uint8_t)pin, &v)) {
			link_write("ERR pin\n");
			return;
		}
		char buf[24];

		snprintf(buf, sizeof(buf), "VAL %d %d\n", pin, v);
		link_write(buf);
		return;
	}

	if (line[0] == 'M' && line[1] == 'O') {           /* MODE <pin> <0|1> */
		int pin = 0, out = 0;

		if (!parse_int(line + 4, &pin) ||
		    !gpio_map_mode((uint8_t)pin, 1)) {
			link_write("ERR pin\n");
			return;
		}
		const char * p = line + 4;

		while (*p == ' ' || (*p >= '0' && *p <= '9')) {
			p++;
		}
		parse_int(p, &out);
		gpio_map_mode((uint8_t)pin, (uint8_t)(out ? 1 : 0));
		reply_ok("MODE", pin, out ? 1 : 0, 1);
		return;
	}

	if (line[0] == 'A' && line[1] == 'L') {           /* ALL <0|1> */
		int val = 0;

		parse_int(line + 3, &val);
		gpio_map_write_all((uint8_t)(val ? 1 : 0));
		reply_ok("ALL", val ? 1 : 0, 0, 0);
		return;
	}

	if (line[0] == 'K' && line[1] == 'E' && line[2] == 'Y') {
		/* KEYS            → KEYS <bitmap>      位图：bit0..7 = KEY0..7 */
		if (line[4] == 'S' && line[5] == 0) {
			char buf[20];

			snprintf(buf, sizeof(buf), "KEYS %02X\n", keys_state());
			link_write(buf);
			return;
		}
		/* KEYSCAN <0|1>   → OK KEYSCAN <0|1>   是否主动上报 */
		if (line[4] == 'S' && line[5] == 'C') {
			int on = 0;

			parse_int(line + 8, &on);
			keys_set_auto_report((uint8_t)(on ? 1 : 0));
			link_write(on ? "OK KEYSCAN 1\n" : "OK KEYSCAN 0\n");
			return;
		}
		link_write("ERR keycmd\n");
		return;
	}

	if (line[0] == 'R' && line[1] == 'E') {           /* RESET */
		gpio_map_init();
		link_write("OK RESET\n");
		return;
	}

	link_write("ERR unknown\n");
}

int main(void)
{
	clock_init();
	gpio_map_init();
	keys_init();
	link_uart_init(36000000U, 115200U);

	/* 上电打招呼：ESP32 侧 sio ping 能立刻看到 */
	link_write("READY " FW_VERSION "\n");

	char c;
	uint32_t tick = 0;

	for (;;) {
		/* 每约 5ms 扫一次按键（忙等计数，不依赖 SysTick/RTOS） */
		if (++tick >= 720U) {
			tick = 0;
			keys_scan();
		}

		if (!link_read_byte(&c)) {
			continue;
		}

		if (c == '\n' || c == '\r') {
			if (s_len > 0) {
				s_line[s_len] = 0;
				handle_line(s_line);
				s_len = 0;
			}
		} else if (s_len < sizeof(s_line) - 1) {
			s_line[s_len++] = c;
		}
	}


}
