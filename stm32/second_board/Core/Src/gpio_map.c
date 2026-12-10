/*
 * gpio_map.c - 寄存器级 GPIO 映射实现（不依赖 HAL）
 */

#include "gpio_map.h"

#include "stm32f10x.h"

typedef struct {
	GPIO_TypeDef * port;
	uint8_t pin;
} pin_desc_t;

/* 逻辑号 → (端口, 位号)。0xFFFF 表示保留 */
static const pin_desc_t kMap[GPIO_PIN_COUNT] = {
	{ GPIOB, 8 },  { GPIOB, 9 },  { GPIOB, 10 }, { GPIOB, 11 },
	{ GPIOB, 12 }, { GPIOB, 13 }, { GPIOB, 14 }, { GPIOB, 15 },
	{ GPIOA, 0 },  { GPIOA, 1 },  { GPIOA, 2 },  { GPIOA, 3 },
	{ GPIOA, 4 },  { GPIOA, 5 },  { GPIOA, 6 },  { GPIOA, 7 },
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
