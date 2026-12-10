#ifndef USART1_H
#define USART1_H

#include <stdbool.h>
#include <stdint.h>

/* pclk2_hz：USART1 所在 APB2 总线频率（72MHz 主频时也是 72MHz） */
void usart1_init(uint32_t pclk2_hz, uint32_t baud);
void usart1_write(const char * text);
void usart1_write_byte(char c);
bool usart1_read_byte(char * c);

#endif
