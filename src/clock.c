#include "clock.h"

#define FLASH_BASE 0x40023C00
#define FLASH_ACR (*(volatile unsigned int *)(FLASH_BASE + 0x00))

#define RCC_BASE 0x40023800
#define RCC_CR (*(volatile unsigned int *)(RCC_BASE + 0x00))
#define RCC_PLLCFGR (*(volatile unsigned int *)(RCC_BASE + 0x04))
#define RCC_CFGR (*(volatile unsigned int *)(RCC_BASE + 0x08))

#define FLASH_ACR_LATENCY_3WS  (3U << 0)
#define FLASH_ACR_PRFTEN      (1U << 8)
#define FLASH_ACR_ICEN        (1U << 9)
#define FLASH_ACR_DCEN        (1U << 10)

/* -------- RCC CR bits -------- */
#define RCC_CR_HSION            (1U << 0)   /* HSI on */
#define RCC_CR_HSIRDY           (1U << 1)   /* HSI ready */
#define RCC_CR_PLLON            (1U << 24)  /* PLL on */
#define RCC_CR_PLLRDY           (1U << 25)  /* PLL ready */

/* -------- RCC CFGR bits -------- */
#define RCC_CFGR_SW_PLL         (2U << 0)   /* PLL as system clock */
#define RCC_CFGR_SWS_PLL        (2U << 2)   /* PLL used as system clock status */
#define RCC_CFGR_HPRE_DIV1      (0U << 4)   /* AHB = SYSCLK */
#define RCC_CFGR_PPRE1_DIV2     (4U << 10)  /* APB1 = SYSCLK/2 = 48MHz */
#define RCC_CFGR_PPRE2_DIV1     (0U << 13)  /* APB2 = SYSCLK */

void clock_init(void)
{
    /* 1. Enable HSI and wait for it */
    RCC_CR |= RCC_CR_HSION;
    while (!(RCC_CR & RCC_CR_HSIRDY));

    /* 2. Set flash latency to 3 wait states + enable caches */
    FLASH_ACR = FLASH_ACR_LATENCY_3WS |
                FLASH_ACR_PRFTEN      |
                FLASH_ACR_ICEN        |
                FLASH_ACR_DCEN;

    /* 3. Configure PLL:
     *    PLLM = 16  → PLL input = 16MHz/16 = 1MHz
     *    PLLN = 192 → VCO = 1MHz * 192 = 192MHz
     *    PLLP = 0   → SYSCLK = 192MHz/2 = 96MHz
     *    PLLQ = 4   → USB = 192MHz/4 = 48MHz
     *    Source = HSI (bit 22 = 0)
     */
    RCC_PLLCFGR = (16U  <<  0) |  /* PLLM */
                  (192U <<  6) |  /* PLLN */
                  (0U   << 16) |  /* PLLP = /2 */
                  (0U   << 22) |  /* Source = HSI */
                  (4U   << 24);   /* PLLQ */

    /* 4. Set bus prescalers before switching clock
     *    APB1 max is 50MHz so we divide by 2 → 48MHz
     *    APB2 max is 100MHz so no divide → 96MHz
     */
    RCC_CFGR = RCC_CFGR_HPRE_DIV1  |
               RCC_CFGR_PPRE1_DIV2 |
               RCC_CFGR_PPRE2_DIV1;

    /* 5. Enable PLL and wait for it to lock */
    RCC_CR |= RCC_CR_PLLON;
    while (!(RCC_CR & RCC_CR_PLLRDY));

    /* 6. Switch system clock to PLL */
    RCC_CFGR |= RCC_CFGR_SW_PLL;
    while ((RCC_CFGR & (3U << 2)) != RCC_CFGR_SWS_PLL);
}

