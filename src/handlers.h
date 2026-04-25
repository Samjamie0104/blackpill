#ifndef HANDLERS_H
#define HANDLERS_H

void NMI_Handler(void);
void HardFault_Handler(void);
void TIM2_IRQHandler(void);
void DMA1_Stream1_IRQHandler (void);
void SysTick_Handler(void);
void OTG_FS_IRQHandler(void);

#endif
