#ifndef USART3_H
#define USART3_H

#include <stdbool.h>
#include <stdint.h>

/* 级联串口：USART3，PB10=TX / PB11=RX
 * pclk1_hz：APB1 频率（72MHz 主频时是 36MHz） */
void link_uart_init(uint32_t pclk1_hz, uint32_t baud);
void link_write(const char * text);
void link_write_byte(char c);
bool link_read_byte(char * c);

#endif
