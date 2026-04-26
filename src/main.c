#include "clock.h"
#include "systick.h"
#include "uart.h"
#include "i2c.h"
#include "ssd1306.h"
#include "tinyusb/tusb.h"
#include "tinyusb/device/usbd.h"

#define RCC_AHB2ENR  (*(volatile uint32_t *)(0x40023800 + 0x34))
#define OTG_GUSBCFG  (*(volatile uint32_t *)(0x50000000 + 0x00C))
#define OTG_GINTSTS  (*(volatile uint32_t *)(0x50000000 + 0x014))

#define NVIC_ICER2 (*(volatile uint32_t *)0xE000E188)
#define NVIC_ISER2 (*(volatile uint32_t *)0xE000E108)

/* GPIOA registers for USB pin configuration */
#define GPIOA_MODER   (*(volatile uint32_t *)0x40020000)
#define GPIOA_OSPEEDR (*(volatile uint32_t *)(0x40020000 + 0x08))
#define GPIOA_AFRH    (*(volatile uint32_t *)(0x40020000 + 0x24))

int main(void)
{
    clock_init();
    systick_init();
    uart_init();
    i2c_init();

    ssd1306_init();
    ssd1306_clear();
    ssd1306_set_cursor(0, 0);
    ssd1306_write_string("USB starting...");

    uart_send_string("BOOT\r\n");

    /* Enable OTG_FS clock */
    RCC_AHB2ENR |= (1U << 7);
    for (volatile int i = 0; i < 1000; i++);

    /* Configure PA11 (DM) and PA12 (DP) as AF10 (OTG_FS)
     * GPIOA clock is already on from uart_init(). */
    GPIOA_MODER   &= ~((3U << 22) | (3U << 24));
    GPIOA_MODER   |=  ((2U << 22) | (2U << 24));   /* Alternate Function */
    GPIOA_OSPEEDR |=  ((3U << 22) | (3U << 24));   /* Very high speed */
    GPIOA_AFRH    &= ~((0xFU << 12) | (0xFU << 16));
    GPIOA_AFRH    |=  ((10U << 12) | (10U << 16)); /* AF10 = OTG_FS */

    /* Force device mode and wait */
    OTG_GUSBCFG &= ~(1U << 29);
    OTG_GUSBCFG |=  (1U << 30);
    delay_ms(50);
    OTG_GINTSTS = (1U << 1);  /* clear MMIS */

    /* Configure TinyUSB */
    tud_configure_param_t cfg = {
        .dwc2 = { .vbus_sensing = false }
    };
    tud_configure(0, TUD_CFGID_DWC2, &cfg);

    tusb_rhport_init_t dev_init = {
        .role  = TUSB_ROLE_DEVICE,
        .speed = TUSB_SPEED_AUTO
    };

    /* Disable OTG interrupt during init */
    NVIC_ICER2 = (1U << 3);
    tusb_init(0, &dev_init);

    /* Re-enable OTG interrupt */
    NVIC_ISER2 = (1U << 3);
    uart_send_string("USB init done\r\n");
    while (1)
    {
        tud_task();

        if (tud_cdc_connected())
        {
            if (tud_cdc_write_available())
            {
                tud_cdc_write_str("Hello from BlackPill!\r\n");
                tud_cdc_write_flush();
            }
        }
    }
}

void tud_cdc_rx_cb(uint8_t itf)
{
    (void)itf;
    uint8_t buf[64];
    uint32_t count = tud_cdc_read(buf, sizeof(buf));
    tud_cdc_write(buf, count);
    tud_cdc_write_flush();
}

void tud_mount_cb(void)
{
    uart_send_string("USB mounted!\r\n");
    ssd1306_clear();
    ssd1306_set_cursor(0, 0);
    ssd1306_write_string("USB Ready!");
}

void tud_umount_cb(void)
{
    uart_send_string("USB unmounted\r\n");
}

void tud_suspend_cb(bool remote_wakeup_en)
{
    (void)remote_wakeup_en;
    uart_send_string("USB suspended\r\n");
}

void tud_resume_cb(void)
{
    uart_send_string("USB resumed\r\n");
}