#ifndef UART_H
#define UART_H

#include <stdint.h>

void uart_init(void);
void uart_send_byte(uint8_t b);
void uart_send_string(const char *s);
void uart_send_hex(uint8_t val);
void uart_send_hex32(uint32_t val);


#endif