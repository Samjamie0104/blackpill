#include <stdint.h>
#include "handlers.h"


/* Symbols from linker script */
extern uint32_t _data_load;
extern uint32_t _data_start;
extern uint32_t _data_end;
extern uint32_t _bss_start;
extern uint32_t _bss_end;
extern uint32_t _stack_top;


/* Forward declaration of main */
int main(void);

/* Reset handler — first thing that runs */
void Reset_Handler(void)
{
    /* Copy .data from Flash to RAM */
    uint32_t *src = &_data_load;
    uint32_t *dst = &_data_start;
    while (dst < &_data_end)
        *dst++ = *src++;

    /* Zero out .bss */
    dst = &_bss_start;
    while (dst < &_bss_end)
        *dst++ = 0;

    /* Call main */
    main();

    /* If main returns, hang */
    while (1);
}

/* Minimal fault handlers */
void NMI_Handler(void)        { while (1); }
void HardFault_Handler(void)  { while (1); }

__attribute__((section(".vectors")))
const uint32_t vector_table[] = {
    (uint32_t)&_stack_top,
    (uint32_t)&Reset_Handler,
    (uint32_t)&NMI_Handler,
    (uint32_t)&HardFault_Handler,
    0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0,
    (uint32_t)&SysTick_Handler,   /* 15 */
    0, 0, 0, 0, 0, 0, 0, 0,      /* IRQ0-7   */
    0, 0, 0, 0, 0, 0, 0, 0,      /* IRQ8-15  */
    0, 0, 0, 0, 0, 0, 0, 0,      /* IRQ16-23 */
    0, 0, 0, 0, 0, 0, 0, 0,      /* IRQ24-31 */
    0, 0, 0, 0, 0, 0, 0, 0,      /* IRQ32-39 */
    0, 0, 0, 0, 0, 0, 0, 0,      /* IRQ40-47 */
    0, 0, 0, 0, 0, 0, 0, 0,      /* IRQ48-55 */
    0, 0, 0, 0, 0, 0, 0, 0,      /* IRQ56-63 */
    0, 0, 0,                      /* IRQ64-66 */
    (uint32_t)&OTG_FS_IRQHandler, /* IRQ67    */
};