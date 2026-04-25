#ifndef USB_H
#define USB_H

#include <stdint.h>

/* -------- OTG_FS Base -------- */
#define USB_BASE          0x50000000

/* -------- Global registers -------- */
#define OTG_GOTGCTL  (*(volatile uint32_t *)(USB_BASE + 0x000))
#define OTG_GAHBCFG  (*(volatile uint32_t *)(USB_BASE + 0x008))
#define OTG_GUSBCFG  (*(volatile uint32_t *)(USB_BASE + 0x00C))
#define OTG_GRSTCTL  (*(volatile uint32_t *)(USB_BASE + 0x010))
#define OTG_GINTSTS  (*(volatile uint32_t *)(USB_BASE + 0x014))
#define OTG_GINTMSK  (*(volatile uint32_t *)(USB_BASE + 0x018))
#define OTG_GRXSTSP  (*(volatile uint32_t *)(USB_BASE + 0x020))
#define OTG_GRXFSIZ  (*(volatile uint32_t *)(USB_BASE + 0x024))
#define OTG_DIEPTXF0 (*(volatile uint32_t *)(USB_BASE + 0x028))
#define OTG_DIEPTXF1 (*(volatile uint32_t *)(USB_BASE + 0x104))

/* -------- Device registers -------- */
#define OTG_DCFG     (*(volatile uint32_t *)(USB_BASE + 0x800))
#define OTG_DCTL     (*(volatile uint32_t *)(USB_BASE + 0x804))
#define OTG_DSTS     (*(volatile uint32_t *)(USB_BASE + 0x808))
#define OTG_DIEPMSK  (*(volatile uint32_t *)(USB_BASE + 0x810))
#define OTG_DOEPMSK  (*(volatile uint32_t *)(USB_BASE + 0x814))
#define OTG_DAINTMSK (*(volatile uint32_t *)(USB_BASE + 0x81C))

/* -------- Endpoint registers -------- */
#define OTG_DIEPCTL0  (*(volatile uint32_t *)(USB_BASE + 0x900))
#define OTG_DIEPINT0  (*(volatile uint32_t *)(USB_BASE + 0x908))
#define OTG_DIEPTSIZ0 (*(volatile uint32_t *)(USB_BASE + 0x910))
#define OTG_DOEPCTL0  (*(volatile uint32_t *)(USB_BASE + 0xB00))
#define OTG_DOEPINT0  (*(volatile uint32_t *)(USB_BASE + 0xB08))
#define OTG_DOEPTSIZ0 (*(volatile uint32_t *)(USB_BASE + 0xB10))

/* -------- IN EP1 (bulk IN for CDC data) -------- */
#define OTG_DIEPCTL1  (*(volatile uint32_t *)(USB_BASE + 0x920))
#define OTG_DIEPINT1  (*(volatile uint32_t *)(USB_BASE + 0x928))
#define OTG_DIEPTSIZ1 (*(volatile uint32_t *)(USB_BASE + 0x930))

/* -------- OUT EP1 (bulk OUT for CDC data) -------- */
#define OTG_DOEPCTL1  (*(volatile uint32_t *)(USB_BASE + 0xB20))
#define OTG_DOEPINT1  (*(volatile uint32_t *)(USB_BASE + 0xB28))
#define OTG_DOEPTSIZ1 (*(volatile uint32_t *)(USB_BASE + 0xB30))

/* -------- FIFOs -------- */
#define OTG_DFIFO_EP0 (*(volatile uint32_t *)(USB_BASE + 0x1000))
#define OTG_DFIFO_EP1 (*(volatile uint32_t *)(USB_BASE + 0x2000))

/* -------- GINTSTS / GINTMSK bits -------- */
#define GINT_MMIS     (1U << 1)   /* Mode mismatch */
#define GINT_SOF      (1U << 3)   /* Start of frame */
#define GINT_RXFLVL   (1U << 4)   /* RX FIFO non-empty */
#define GINT_USBRST   (1U << 12)  /* USB reset */
#define GINT_ENUMDNE  (1U << 13)  /* Enumeration done */
#define GINT_IEPINT   (1U << 18)  /* IN endpoint interrupt */
#define GINT_OEPINT   (1U << 19)  /* OUT endpoint interrupt */

/* -------- DCFG bits -------- */
#define DCFG_DSPD_FS  (3U << 0)   /* Full speed */

/* -------- GRSTCTL bits -------- */
#define GRSTCTL_CSRST (1U << 0)   /* Core soft reset */
#define GRSTCTL_AHBID (1U << 31)  /* AHB master idle */

/* -------- DCTL bits -------- */
#define DCTL_SDIS     (1U << 1)   /* Soft disconnect */

/* -------- DIEPCTL bits -------- */
#define DIEPCTL_SNAK  (1U << 27)  /* Set NAK */
#define DIEPCTL_EPENA (1U << 31)  /* Endpoint enable */

/* -------- DOEPCTL bits -------- */
#define DOEPCTL_SNAK  (1U << 27)
#define DOEPCTL_EPENA (1U << 31)

/* -------- RCC for USB -------- */
#define RCC_AHB2ENR  (*(volatile uint32_t *)(0x40023800 + 0x34))
#define RCC_AHB2ENR_OTGFSEN (1U << 7)

#define OTG_GCCFG    (*(volatile uint32_t *)(USB_BASE + 0x038))

#define OTG_DIEPCTL2  (*(volatile uint32_t *)(USB_BASE + 0x940))
#define OTG_DIEPTXF2  (*(volatile uint32_t *)(USB_BASE + 0x108))

#define OTG_DTXFSTS0 (*(volatile uint32_t *)(USB_BASE + 0x918))

#define OTG_PCGCCTL  (*(volatile uint32_t *)(USB_BASE + 0xE00))

void usb_init(void);

#endif