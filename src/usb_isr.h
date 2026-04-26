#ifndef USB_ISR_H
#define USB_ISR_H

#include <stdint.h>

#define EVT_RESET    (1U << 0)
#define EVT_ENUMDNE  (1U << 1)
#define EVT_ADDR     (1U << 2)
#define EVT_DEV_DESC (1U << 3)
#define EVT_CFG_DESC (1U << 4)
#define EVT_SET_CFG  (1U << 5)
#define EVT_ENUMD    (1U << 6)
#define EVT_STALL    (1U << 7)
#define EVT_PKTSTS3  (1U << 8)
#define EVT_PKTSTS6  (1U << 9)
#define EVT_CRASH    (1U << 10)

void OTG_FS_IRQHandler(void);
// in usb_isr.h add:
extern volatile uint32_t usb_events;


#endif /* USB_ISR_H */