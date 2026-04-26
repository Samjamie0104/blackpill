#include "systick.h"

/* SysTick registers — fixed ARM Cortex-M addresses */
#define SYSTICK_BASE        0xE000E010
#define SYSTICK_CTRL   (*(volatile uint32_t *)(SYSTICK_BASE + 0x00))
#define SYSTICK_LOAD   (*(volatile uint32_t *)(SYSTICK_BASE + 0x04))
#define SYSTICK_VAL    (*(volatile uint32_t *)(SYSTICK_BASE + 0x08))

#define SYSTICK_CTRL_ENABLE    (1U << 0)
#define SYSTICK_CTRL_TICKINT   (1U << 1)
#define SYSTICK_CTRL_CLKSRC    (1U << 2)  /* Use processor clock */

volatile uint32_t tick_ms = 0;

uint32_t SystemCoreClock = 96000000U;

void systick_init(void)
{
    /* 96MHz / 96000 = 1000Hz = 1ms per tick */
    SYSTICK_LOAD = 96000 - 1;
    SYSTICK_VAL  = 0;
    SYSTICK_CTRL = SYSTICK_CTRL_ENABLE  |
                   SYSTICK_CTRL_TICKINT |
                   SYSTICK_CTRL_CLKSRC;
}

uint32_t millis(void)
{
    return tick_ms;
}

void delay_ms(uint32_t ms)
{
    uint32_t start = tick_ms;
    while ((tick_ms - start) < ms);
}

/* SysTick interrupt handler — fires every 1ms */
void SysTick_Handler(void)
{
    tick_ms++;
}

uint32_t tusb_time_millis_api(void)
{
    return tick_ms;
}