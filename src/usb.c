#include "usb.h"
#include "uart.h"
#define NVIC_ISER2 (*(volatile uint32_t *)0xE000E108)
#include "systick.h"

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

    /* PA9 = VBUS sensing */
    GPIOA_MODER &= ~(3U << 18);  /* PA9 = input mode */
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

    /* 3. Select internal FS PHY */
    OTG_GUSBCFG |= (1U << 6);  /* PHYSEL */

    /* 4. Wait for AHB idle */
    while (!(OTG_GRSTCTL & GRSTCTL_AHBID));

    /* 5. Core soft reset */
    OTG_GRSTCTL |= GRSTCTL_CSRST;
    while (OTG_GRSTCTL & GRSTCTL_CSRST);

    /* 6. Enable VBUS sensing and power up PHY */
    OTG_GCCFG = (1U << 21) |  /* VBUSASEN */
                (1U << 20) |  /* VBUSBSEN */
                (1U << 19) |  /* SOFOUTEN */
                (1U << 16);   /* PWRDWN */

    /* 7. Clear soft disconnect */
    OTG_DCTL &= ~DCTL_SDIS;

    /* 8. Force device mode */
    /* Force device mode */
    OTG_GUSBCFG |= (1U << 30);

    /* Set TRDT = 6 for 96MHz */
    OTG_GUSBCFG &= ~(0xFU << 10);
    OTG_GUSBCFG |=  (6U << 10);

    /* Wait for mode switch — minimum 25ms */
    for (volatile uint32_t i = 0; i < 4800000; i++);

    /* 9. Clear ALL pending interrupts */
    OTG_GINTSTS = 0xFFFFFFFF;

    /* 10. Full speed device */
    OTG_DCFG |= DCFG_DSPD_FS;

    /* 11. Restart PHY clock */
    OTG_PCGCCTL = 0;

    /* 12. FIFO sizes */
    OTG_GRXFSIZ  = 128;
    OTG_DIEPTXF0 = (64U  << 16) | 128U;
    OTG_DIEPTXF1 = (128U << 16) | 192U;
    OTG_DIEPTXF2 = (16U  << 16) | 320U;

    /* 13. Enable global interrupt */
    OTG_GAHBCFG |= (1U << 0);

    /* 14. Unmask interrupts */
    OTG_GINTMSK = GINT_RXFLVL  |
                  GINT_USBRST  |
                  GINT_ENUMDNE |
                  GINT_IEPINT  |
                  GINT_OEPINT  |
                  (1U << 11)   |  /* USBSUSP */
                  (1U << 31);     /* WKUPINT */

    /* 15. Endpoint interrupt masks */
    OTG_DAINTMSK = 0x000F000F;
    OTG_DIEPMSK  = (1U << 0);   /* XFRC */
    OTG_DOEPMSK  = (1U << 0) |  /* XFRC */
                   (1U << 3);   /* STUPM */

    /* 16. Enable NVIC */
    NVIC_ISER2 |= (1U << 3);

    uart_send_string("USB connected\r\n");
    uart_send_string("GCCFG:   "); uart_send_hex32(OTG_GCCFG);   uart_send_string("\r\n");
    uart_send_string("GUSBCFG: "); uart_send_hex32(OTG_GUSBCFG); uart_send_string("\r\n");
    uart_send_string("DSTS:    "); uart_send_hex32(OTG_DSTS);     uart_send_string("\r\n");
    uart_send_string("GINTSTS: "); uart_send_hex32(OTG_GINTSTS);  uart_send_string("\r\n");
    uart_send_string("DCTL:    "); uart_send_hex32(OTG_DCTL);     uart_send_string("\r\n");
    uart_send_string("DAINTMSK="); uart_send_hex32(OTG_DAINTMSK); uart_send_string("\r\n");
    uart_send_string("DIEPMSK= "); uart_send_hex32(OTG_DIEPMSK);  uart_send_string("\r\n");
    uart_send_string("GINTMSK= "); uart_send_hex32(OTG_GINTMSK);  uart_send_string("\r\n");
}