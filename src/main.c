#include "clock.h"
#include "systick.h"
#include "uart.h"
#include "i2c.h"
#include "ssd1306.h"
#include "usb.h"
#include "usb_isr.h"

extern volatile uint32_t usb_events;

int main(void)
{
    
    clock_init();
    systick_init();
    uart_init();
    uart_send_string("BOOT\r\n");
    /* Print first 4 bytes of device descriptor to verify */
    extern const uint8_t device_descriptor[];
    uart_send_string("DESC=");
    uart_send_hex(0x83);
    uart_send_hex(0x04);
    uart_send_hex(0x22);
    uart_send_hex(0x57);
    uart_send_string("\r\n");
    uart_send_string("\r\n");
    i2c_init();

    ssd1306_init();
    ssd1306_clear();
    ssd1306_set_cursor(0, 0);
    ssd1306_write_string("USB starting...");

    usb_init();

    uart_send_string("USB init done\r\n");

    while (1)
    {
        if (usb_events)
        {
            uint32_t ev = usb_events;
            usb_events = 0;

            uart_send_string("EV=");
            uart_send_hex32(ev);
            uart_send_string("\r\n");

            if (ev & EVT_RESET)    uart_send_string("RST\r\n");
            if (ev & EVT_ENUMDNE)  uart_send_string("ENUMDNE\r\n");
            if (ev & EVT_ADDR)     uart_send_string("ADDR\r\n");
            if (ev & EVT_DEV_DESC) 
            {
                uart_send_string("DEV_DESC\r\n");
                uart_send_string("DEV_DESC wLen=");
                uart_send_hex32((ev >> 16) & 0xFFFF);
                uart_send_string("\r\n");
            } 

            if (ev & EVT_CFG_DESC) uart_send_string("CFG_DESC\r\n");
            if (ev & EVT_SET_CFG)  uart_send_string("SET_CFG\r\n");
            if (ev & EVT_PKTSTS3)  uart_send_string("P3\r\n");
            if (ev & EVT_PKTSTS6)  uart_send_string("P6\r\n");
            if (ev & EVT_STALL)    uart_send_string("STALL\r\n");
            if (ev & EVT_ENUMD)
            {
                uart_send_string("ENUMERATED!\r\n");
                ssd1306_clear();
                ssd1306_set_cursor(0, 0);
                ssd1306_write_string("USB Ready!");
            }
        }
    }
}