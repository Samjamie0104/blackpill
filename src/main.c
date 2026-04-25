#include "clock.h"
#include "uart.h"
#include "i2c.h"
#include "ssd1306.h"

int main(void)
{
    clock_init();
    uart_init();
    i2c_init();

    ssd1306_init();
    ssd1306_clear();

    ssd1306_set_cursor(0, 0);
    ssd1306_write_string("96MHz PLL!");

    uart_send_string("Clock configured\r\n");

    while (1);
}