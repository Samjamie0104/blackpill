#include <stdint.h>
#include "handlers.h"

extern uint32_t _stack_top;
extern uint32_t _data_load;
extern uint32_t _data_start;
extern uint32_t _data_end;
extern uint32_t _bss_start;
extern uint32_t _bss_end;


void NMI_Handler(void);
void HardFault_Handler(void);
void SysTick_Handler(void);
extern void OTG_FS_IRQHandler(void);

void Reset_Handler(void)
{
    /* Copy .data from Flash to RAM */
    uint32_t *src = &_data_load;
    uint32_t *dst = &_data_start;
    while (dst < &_data_end)
        *dst++ = *src++;

    /* Zero .bss */
    dst = &_bss_start;
    while (dst < &_bss_end)
        *dst++ = 0;

    main();
    while (1);
}

__attribute__((section(".vectors")))
const uint32_t vector_table[] = {
    (uint32_t)&_stack_top,          /* 0x000: Stack pointer */
    (uint32_t)&Reset_Handler,       /* 0x004: Reset */
    (uint32_t)&NMI_Handler,         /* 0x008: NMI */
    (uint32_t)&HardFault_Handler,   /* 0x00C: HardFault */
    0,                              /* 0x010: MemManage */
    0,                              /* 0x014: BusFault */
    0,                              /* 0x018: UsageFault */
    0, 0, 0, 0,                     /* 0x01C-0x028: Reserved */
    0,                              /* 0x02C: SVCall */
    0,                              /* 0x030: DebugMon */
    0,                              /* 0x034: Reserved */
    0,                              /* 0x038: PendSV */
    (uint32_t)&SysTick_Handler,     /* 0x03C: SysTick */
    /* External interrupts IRQ0-IRQ66 */
    0, 0, 0, 0, 0, 0, 0, 0,        /* IRQ0-7 */
    0, 0, 0, 0, 0, 0, 0, 0,        /* IRQ8-15 */
    0, 0, 0, 0, 0, 0, 0, 0,        /* IRQ16-23 */
    0, 0, 0, 0, 0, 0, 0, 0,        /* IRQ24-31 */
    0, 0, 0, 0, 0, 0, 0, 0,        /* IRQ32-39 */
    0, 0, 0, 0, 0, 0, 0, 0,        /* IRQ40-47 */
    0, 0, 0, 0, 0, 0, 0, 0,        /* IRQ48-55 */
    0, 0, 0, 0, 0, 0, 0, 0,        /* IRQ56-63 */
    0, 0, 0,                        /* IRQ64-66 */
    (uint32_t)&OTG_FS_IRQHandler,   /* IRQ67: OTG_FS */
};