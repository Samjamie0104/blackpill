#include "usb.h"
#include "uart.h"

static void usb_gpio_init(void)
{
    /* PA11 = DM, PA12 = DP — Alternate Function 10 */
    #define RCC_AHB1ENR (*(volatile uint32_t *)(0x40023800 + 0x30))
    #define GPIOA_MODER  (*(volatile uint32_t *)(0x40020000 + 0x00))
    #define GPIOA_AFRH   (*(volatile uint32_t *)(0x40020000 + 0x24))
    #define GPIOA_OSPEEDR (*(volatile uint32_t *)(0x40020000 + 0x08))

    RCC_AHB1ENR |= (1U << 0);  /* GPIOAEN */

    /* PA11, PA12 = Alternate Function mode */
    GPIOA_MODER &= ~((3U << 22) | (3U << 24));
    GPIOA_MODER |=  ((2U << 22) | (2U << 24));

    /* High speed */
    GPIOA_OSPEEDR |= (3U << 22) | (3U << 24);

    /* AF10 = OTG_FS for PA11, PA12 */
    GPIOA_AFRH &= ~((0xFU << 12) | (0xFU << 16));
    GPIOA_AFRH |=  ((10U << 12)  | (10U << 16));
}

static void usb_core_reset(void)
{
    /* Wait for AHB master idle */
    while (!(OTG_GRSTCTL & GRSTCTL_AHBID));

    /* Core soft reset */
    OTG_GRSTCTL |= GRSTCTL_CSRST;
    while (OTG_GRSTCTL & GRSTCTL_CSRST);
}

void usb_init(void)
{
    uart_send_string("USB init...\r\n");

    /* 1. Enable OTG_FS clock */
    RCC_AHB2ENR |= RCC_AHB2ENR_OTGFSEN;

    /* 2. Configure PA11/PA12 */
    usb_gpio_init();

    /* 3. Force device mode, disable HNP/SRP */
    OTG_GUSBCFG |=  (1U << 6);   /* PHYSEL — use internal FS PHY */
    OTG_GUSBCFG &= ~(1U << 29);  /* FDMOD = 0 */
    OTG_GUSBCFG |=  (1U << 30);  /* FDMOD = force device mode */

    /* Wait for mode switch */
    for (volatile int i = 0; i < 200000; i++);

    /* 4. Core reset */
    usb_core_reset();

    /* 5. Configure USB turnaround time
     *    TRDT = 6 for AHB at 96MHz (see RM0383 Table 133)
     */
    OTG_GUSBCFG &= ~(0xFU << 10);
    OTG_GUSBCFG |=  (6U << 10);

    /* 6. Configure FIFO sizes (in 32-bit words)
     *    Total FIFO = 320 words
     *    RX FIFO    = 128 words (offset 0)
     *    TX0 FIFO   = 64 words  (EP0 control)
     *    TX1 FIFO   = 128 words (EP1 bulk IN)
     */
    OTG_GRXFSIZ  = 128;
    OTG_DIEPTXF0 = (64U << 16)  | 128U;  /* size | start */
    OTG_DIEPTXF1 = (128U << 16) | 192U;  /* size | start */

    /* 7. Enable global interrupts in AHB config */
    OTG_GAHBCFG |= (1U << 0);  /* GINTMSK */

    /* 8. Unmask interrupts we care about */
    OTG_GINTMSK = GINT_USBRST  |
                  GINT_ENUMDNE |
                  GINT_RXFLVL  |
                  GINT_IEPINT  |
                  GINT_OEPINT;

    /* 9. Device config — full speed */
    OTG_DCFG |= DCFG_DSPD_FS;

    /* 10. Unmask EP0 interrupts */
    OTG_DIEPMSK = (1U << 0);   /* Transfer complete */
    OTG_DOEPMSK = (1U << 0);   /* Transfer complete */
    OTG_DAINTMSK = (1U << 0) | (1U << 16); /* EP0 IN and OUT */

    /* 11. Connect — clear soft disconnect */
    OTG_DCTL &= ~DCTL_SDIS;

    uart_send_string("USB connected\r\n");
}