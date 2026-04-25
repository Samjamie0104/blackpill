#include "clock.h"
#include "systick.h"
#include "uart.h"
#include "i2c.h"
#include "ssd1306.h"
#include "usb.h"

int main(void)
{
    clock_init();
    systick_init();
    uart_init();
    i2c_init();

    ssd1306_init();
    ssd1306_clear();
    ssd1306_set_cursor(0, 0);
    ssd1306_write_string("USB init...");

    usb_init();

    ssd1306_clear();
    ssd1306_set_cursor(0, 0);
    ssd1306_write_string("USB ready");

    while (1);
}