#include "uart.h"

#define RCC_BASE         0x40023800
#define RCC_AHB1ENR (*(volatile uint32_t *)(RCC_BASE + 0x30))
#define RCC_APB1ENR (*(volatile uint32_t *)(RCC_BASE + 0x40))

#define GPIOA_BASE       0x40020000
#define GPIOA_MODER (*(volatile uint32_t *)(GPIOA_BASE + 0x00))
#define GPIOA_AFRL  (*(volatile uint32_t *)(GPIOA_BASE + 0x20))

#define USART2_BASE      0x40004400
#define USART2_SR   (*(volatile uint32_t *)(USART2_BASE + 0x00))
#define USART2_DR   (*(volatile uint32_t *)(USART2_BASE + 0x04))
#define USART2_BRR  (*(volatile uint32_t *)(USART2_BASE + 0x08))
#define USART2_CR1  (*(volatile uint32_t *)(USART2_BASE + 0x0C))

#define RCC_AHB1ENR_GPIOAEN  (1U << 0)
#define RCC_APB1ENR_USART2EN (1U << 17)
#define USART2_SR_TXE        (1U << 7)
#define USART2_CR1_UE        (1U << 13)
#define USART2_CR1_TE        (1U << 3)

void uart_init(void)
{
    RCC_AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC_APB1ENR |= RCC_APB1ENR_USART2EN;

    GPIOA_MODER &= ~(3U << 4);
    GPIOA_MODER |=  (2U << 4);
    GPIOA_AFRL  &= ~(0xFU << 8);
    GPIOA_AFRL  |=  (7U << 8);

    USART2_BRR = 0x01A1; /* 115200 baud @ 48MHz APB1 */
    USART2_CR1 = USART2_CR1_UE | USART2_CR1_TE;
}

void uart_send_byte(uint8_t b)
{
    while (!(USART2_SR & USART2_SR_TXE));
    USART2_DR = b;
}

void uart_send_string(const char *s)
{
    while (*s) uart_send_byte((uint8_t)*s++);
}

void uart_send_hex(uint8_t val)
{
    const char hex[] = "0123456789ABCDEF";
    uart_send_byte('0');
    uart_send_byte('x');
    uart_send_byte(hex[val >> 4]);
    uart_send_byte(hex[val & 0xF]);
}
void uart_send_hex32(uint32_t val)
{
    uart_send_string("0x");
    const char hex[] = "0123456789ABCDEF";
    for (int i = 28; i >= 0; i -= 4)
        uart_send_byte(hex[(val >> i) & 0xF]);
}