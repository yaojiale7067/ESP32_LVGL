/*
 * gpio_map.c - 寄存器级 GPIO 映射实现（不依赖 HAL）
 */

#include "gpio_map.h"

#include "stm32f103_regs.h"

typedef struct {
	GPIO_TypeDef * port;
	uint8_t pin;
} pin_desc_t;

/* 逻辑号 → (端口, 位号)。0xFFFF 表示保留 */
/* PA0..PA7 留给按键（keys.c），这里不再占用。
 * 0..15  → PB0..PB15
 * 16..23 → PA8, PA11, PA12, PA15, PB3, PB4, PB5, PB6 */
/* PB10/PB11 让给 USART3（级联串口），PA9/PA10 让给 USART1 bootloader。
 * 0..9   → PB0..PB9
 * 10..17 → PA8, PA11, PA12, PA15, PB3, PB4, PB5, PB6
 * 18..21 → PB12, PB13, PB14, PB15 */
static const pin_desc_t kMap[GPIO_PIN_COUNT] = {
	{ GPIOB, 0 },  { GPIOB, 1 },  { GPIOB, 2 },  { GPIOB, 3 },
	{ GPIOB, 4 },  { GPIOB, 5 },  { GPIOB, 6 },  { GPIOB, 7 },
	{ GPIOB, 8 },  { GPIOB, 9 },
	{ GPIOA, 8 },  { GPIOA, 11 }, { GPIOA, 12 }, { GPIOA, 15 },
	{ GPIOB, 3 },  { GPIOB, 4 },  { GPIOB, 5 },  { GPIOB, 6 },
	{ GPIOB, 12 }, { GPIOB, 13 }, { GPIOB, 14 }, { GPIOB, 15 },
};

static bool valid(uint8_t pin)
{
	return pin < GPIO_PIN_COUNT;
}

/* 把某位置成推挽输出（2 MHz，够驱动继电器模块） */
static void set_output(const pin_desc_t * d)
{
	volatile uint32_t * cr;

	if (d->port == GPIOA) {
		cr = &GPIOA->CRL;
	} else {
		cr = &GPIOB->CRL;
	}

	uint32_t shift = (d->pin % 8) * 4;
	volatile uint32_t * reg = (d->pin < 8) ? cr : (cr + 1);

	*reg &= ~(0xFU << shift);
	*reg |= (0x2U << shift);            /* MODE=10 输出 2MHz, CNF=00 推挽 */
}

static void set_input(const pin_desc_t * d)
{
	volatile uint32_t * crl;

	if (d->port == GPIOA) {
		crl = &GPIOA->CRL;
	} else {
		crl = &GPIOB->CRL;
	}

	uint32_t shift = (d->pin % 8) * 4;
	volatile uint32_t * reg = (d->pin < 8) ? crl : (crl + 1);

	*reg &= ~(0xFU << shift);
	*reg |= (0x4U << shift);            /* MODE=00 输入, CNF=01 浮空 */
}

void gpio_map_init(void)
{
	RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN;

	for (uint8_t i = 0; i < GPIO_PIN_COUNT; i++) {
		set_output(&kMap[i]);
		kMap[i].port->BRR = (uint32_t)1U << kMap[i].pin;   /* 默认低 */
	}
}

bool gpio_map_write(uint8_t pin, uint8_t value)
{
	if (!valid(pin)) {
		return false;
	}

	const pin_desc_t * d = &kMap[pin];

	if (value) {
		d->port->BSRR = (uint32_t)1U << d->pin;
	} else {
		d->port->BRR = (uint32_t)1U << d->pin;
	}
	return true;
}

bool gpio_map_mode(uint8_t pin, uint8_t output)
{
	if (!valid(pin)) {
		return false;
	}

	if (output) {
		set_output(&kMap[pin]);
	} else {
		set_input(&kMap[pin]);
	}
	return true;
}

bool gpio_map_read(uint8_t pin, uint8_t * value)
{
	if (!valid(pin) || value == 0) {
		return false;
	}

	*value = (kMap[pin].port->IDR & ((uint32_t)1U << kMap[pin].pin)) ? 1 : 0;
	return true;
}

void gpio_map_write_all(uint8_t value)
{
	for (uint8_t i = 0; i < GPIO_PIN_COUNT; i++) {
		gpio_map_write(i, value);
	}
}
