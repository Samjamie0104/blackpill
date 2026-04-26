#ifndef SYSTICK_H
#define SYSTICK_H

#include <stdint.h>

extern uint32_t SystemCoreClock;
void     systick_init(void);
uint32_t millis(void);
void     delay_ms(uint32_t ms);
uint32_t tusb_time_millis_api(void);

#endif /* SYSTICK_H */