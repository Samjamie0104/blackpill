#include "i2c.h"
#include "uart.h"

#define RCC_BASE         0x40023800
#define RCC_AHB1ENR (*(volatile uint32_t *)(RCC_BASE + 0x30))
#define RCC_APB1ENR (*(volatile uint32_t *)(RCC_BASE + 0x40))

#define GPIOB_BASE        0x40020400
#define GPIOB_MODER  (*(volatile uint32_t *)(GPIOB_BASE + 0x00))
#define GPIOB_OTYPER (*(volatile uint32_t *)(GPIOB_BASE + 0x04))
#define GPIOB_OSPEEDR (*(volatile uint32_t *)(GPIOB_BASE + 0x08))
#define GPIOB_PUPDR  (*(volatile uint32_t *)(GPIOB_BASE + 0x0C))
#define GPIOB_AFRL   (*(volatile uint32_t *)(GPIOB_BASE + 0x20))

#define I2C1_BASE        0x40005400
#define I2C1_CR1    (*(volatile uint32_t *)(I2C1_BASE + 0x00))
#define I2C1_CR2    (*(volatile uint32_t *)(I2C1_BASE + 0x04))
#define I2C1_DR     (*(volatile uint32_t *)(I2C1_BASE + 0x10))
#define I2C1_SR1    (*(volatile uint32_t *)(I2C1_BASE + 0x14))
#define I2C1_SR2    (*(volatile uint32_t *)(I2C1_BASE + 0x18))
#define I2C1_CCR    (*(volatile uint32_t *)(I2C1_BASE + 0x1C))
#define I2C1_TRISE  (*(volatile uint32_t *)(I2C1_BASE + 0x20))

#define RCC_AHB1ENR_GPIOBEN (1U << 1)
#define RCC_APB1ENR_I2C1EN  (1U << 21)

#define I2C_SR1_SB    (1U << 0)
#define I2C_SR1_ADDR  (1U << 1)
#define I2C_SR1_BTF   (1U << 2)
#define I2C_SR1_TXE   (1U << 7)
#define I2C_SR1_AF    (1U << 10)
#define I2C_CR1_PE    (1U << 0)
#define I2C_CR1_START (1U << 8)
#define I2C_CR1_STOP  (1U << 9)

void i2c_init(void)
{
    RCC_AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    RCC_APB1ENR |= RCC_APB1ENR_I2C1EN;

    GPIOB_MODER   &= ~((3U << 12) | (3U << 14));
    GPIOB_MODER   |=  ((2U << 12) | (2U << 14));
    GPIOB_OTYPER  |=  (1U << 6) | (1U << 7);
    GPIOB_OSPEEDR |=  (3U << 12) | (3U << 14);
    GPIOB_PUPDR   &= ~((3U << 12) | (3U << 14));
    GPIOB_AFRL    &= ~((0xFU << 24) | (0xFU << 28));
    GPIOB_AFRL    |=  ((4U << 24)   | (4U << 28));

    I2C1_CR1 |=  (1U << 15);
    I2C1_CR1 &= ~(1U << 15);

    I2C1_CR2  = 48;
    I2C1_CCR  = 240;
    I2C1_TRISE = 49;

    I2C1_CR1 |= I2C_CR1_PE;
}

uint8_t i2c_start(uint8_t addr, uint8_t rw)
{
    I2C1_CR1 |= I2C_CR1_START;
    while (!(I2C1_SR1 & I2C_SR1_SB));

    I2C1_DR = (addr << 1) | rw;
    while (!(I2C1_SR1 & I2C_SR1_ADDR) && !(I2C1_SR1 & I2C_SR1_AF));

    if (I2C1_SR1 & I2C_SR1_AF)
    {
        I2C1_SR1 &= ~I2C_SR1_AF;
        I2C1_CR1 |= I2C_CR1_STOP;
        return 0;
    }

    (void)I2C1_SR1;
    (void)I2C1_SR2;
    return 1;
}

void i2c_stop(void)
{
    I2C1_CR1 |= I2C_CR1_STOP;
}

void i2c_write_byte(uint8_t byte)
{
    while (!(I2C1_SR1 & I2C_SR1_TXE));
    I2C1_DR = byte;
    while (!(I2C1_SR1 & I2C_SR1_BTF));
}

void i2c_scan(void)
{
    uart_send_string("Scanning I2C bus...\r\n");
    uint8_t found = 0;
    for (uint8_t addr = 0x08; addr < 0x78; addr++)
    {
        if (i2c_start(addr, 0))
        {
            uart_send_string("Found device at ");
            uart_send_hex(addr);
            uart_send_string("\r\n");
            i2c_stop();
            found++;
        }
    }
    if (!found)
        uart_send_string("No devices found\r\n");
    else
        uart_send_string("Scan complete\r\n");
}