#include <stdint.h>
#include "uart.h"

void NMI_Handler(void)       { while (1); }
void HardFault_Handler(void)
{
    uart_send_string("HARDFAULT\r\n");
    while (1);
}

void dcd_int_handler(uint8_t rhport);

void OTG_FS_IRQHandler(void)
{
    uart_send_string("I\r\n");
    dcd_int_handler(0);
}

