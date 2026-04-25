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
    (uint32_t)&_stack_top,        /*  0: Stack pointer */
    (uint32_t)&Reset_Handler,     /*  1: Reset */
    (uint32_t)&NMI_Handler,       /*  2: NMI */
    (uint32_t)&HardFault_Handler, /*  3: HardFault */
    0, 0, 0, 0, 0, 0, 0,         /*  4-10: Reserved */
    0, 0, 0, 0,                   /* 11-14: Reserved */
    0,                            /* 15: SysTick */
};
