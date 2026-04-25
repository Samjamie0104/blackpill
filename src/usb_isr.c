#include "usb.h"
#include "usb_isr.h"
#include "uart.h"

/* -------- Setup packet -------- */
typedef struct {
    uint8_t  bmRequestType;
    uint8_t  bRequest;
    uint16_t wValue;
    uint16_t wIndex;
    uint16_t wLength;
} usb_setup_t;

/* -------- Standard requests -------- */
#define REQ_GET_DESCRIPTOR    0x06
#define REQ_SET_ADDRESS       0x05
#define REQ_SET_CONFIGURATION 0x09

/* -------- CDC class requests -------- */
#define REQ_SET_LINE_CODING   0x20
#define REQ_GET_LINE_CODING   0x21
#define REQ_SET_CONTROL_LINE  0x22

/* -------- Descriptor types -------- */
#define DESC_DEVICE        0x01
#define DESC_CONFIGURATION 0x02
#define DESC_STRING        0x03

/* -------- Device descriptor -------- */
static const uint8_t device_descriptor[] = {
    0x12,       /* bLength */
    0x01,       /* bDescriptorType = Device */
    0x00, 0x02, /* bcdUSB = 2.0 */
    0x02,       /* bDeviceClass = CDC */
    0x00,       /* bDeviceSubClass */
    0x00,       /* bDeviceProtocol */
    0x40,       /* bMaxPacketSize0 = 64 */
    0x83, 0x04, /* idVendor = 0x0483 ST */
    0x40, 0x57, /* idProduct = 0x5740 */
    0x00, 0x02, /* bcdDevice = 2.00 */
    0x01,       /* iManufacturer */
    0x02,       /* iProduct */
    0x03,       /* iSerialNumber */
    0x01,       /* bNumConfigurations */
};

/* -------- Configuration descriptor -------- */
/* 9+8+9+5+5+4+5+7+9+7+7 = 75 bytes */
static const uint8_t config_descriptor[] = {
    /* Configuration */
    0x09, 0x02, 0x4B, 0x00, 0x02, 0x01, 0x00, 0xC0, 0x32,

    /* IAD */
    0x08, 0x0B, 0x00, 0x02, 0x02, 0x02, 0x01, 0x00,

    /* CDC Control Interface */
    0x09, 0x04, 0x00, 0x00, 0x01, 0x02, 0x02, 0x01, 0x00,

    /* CDC Header */
    0x05, 0x24, 0x00, 0x10, 0x01,

    /* CDC Call Management */
    0x05, 0x24, 0x01, 0x00, 0x01,

    /* CDC ACM */
    0x04, 0x24, 0x02, 0x02,

    /* CDC Union */
    0x05, 0x24, 0x03, 0x00, 0x01,

    /* EP2 IN interrupt - notification */
    0x07, 0x05, 0x82, 0x03, 0x08, 0x00, 0xFF,

    /* CDC Data Interface */
    0x09, 0x04, 0x01, 0x00, 0x02, 0x0A, 0x00, 0x00, 0x00,

    /* EP1 IN bulk */
    0x07, 0x05, 0x81, 0x02, 0x40, 0x00, 0x00,

    /* EP1 OUT bulk */
    0x07, 0x05, 0x01, 0x02, 0x40, 0x00, 0x00,
};

/* -------- String descriptors -------- */
static const uint8_t string_lang[] = {
    0x04, 0x03, 0x09, 0x04
};

static const uint8_t string_manufacturer[] = {
    0x10, 0x03,
    'B',0,'l',0,'a',0,'c',0,'k',0,'P',0,'i',0,'l',0
};

static const uint8_t string_product[] = {
    0x1A, 0x03,
    'B',0,'a',0,'r',0,'e',0,'m',0,'e',0,'t',0,'a',0,
    'l',0,' ',0,'C',0,'D',0,'C',0
};

static const uint8_t string_serial[] = {
    0x0A, 0x03,
    '0',0,'0',0,'0',0,'1',0
};

/* -------- State -------- */
static usb_setup_t pending_setup;
static volatile uint8_t pending_addr = 0;

/* -------- EP0 helpers -------- */

/* Write data to EP0 TX FIFO and arm EP0 IN */
static void ep0_send(const uint8_t *data, uint32_t len)
{
    uint32_t pktcnt = (len + 63) / 64;
    if (pktcnt == 0) pktcnt = 1;

    OTG_DIEPTSIZ0 = (pktcnt << 19) | len;
    OTG_DIEPCTL0  = (OTG_DIEPCTL0 & ~(1U << 30)) | (1U << 31) | (1U << 26);

    uint32_t words = (len + 3) / 4;
    for (uint32_t i = 0; i < words; i++)
    {
        while ((OTG_DTXFSTS0 & 0xFFFF) == 0);
        uint32_t word = 0;
        for (uint32_t b = 0; b < 4; b++)
        {
            uint32_t idx = i * 4 + b;
            if (idx < len)
                word |= ((uint32_t)data[idx]) << (b * 8);
        }
        OTG_DFIFO_EP0 = word;
    }
    /* No ep0_arm_out here — done in IEPINT */
}

/* Send zero length packet on EP0 IN (status stage) */
static void ep0_zlp(void)
{
    OTG_DIEPTSIZ0 = (1U << 19) | 0;
    OTG_DIEPCTL0  = (OTG_DIEPCTL0 & ~(1U << 30)) | (1U << 31) | (1U << 26);
    /* No ep0_arm_out here — done in IEPINT */
}

/* Stall EP0 IN and OUT */
static void ep0_stall(void)
{
    OTG_DIEPCTL0 |= (1U << 21);
    OTG_DOEPCTL0 |= (1U << 21);
}

/* Re-arm EP0 OUT to receive next setup or data packet */
static void ep0_arm_out(void)
{
    uart_send_string("arm_out\r\n");
    OTG_DOEPTSIZ0 = (3U << 29) | (1U << 19) | 64U;
    OTG_DOEPCTL0  = (OTG_DOEPCTL0 & ~(1U << 30)) | (1U << 31) | (1U << 26);
}

/* -------- Setup handler -------- */
static void handle_setup(usb_setup_t *s)
{
    uint8_t  desc_type = (s->wValue >> 8) & 0xFF;
    uint8_t  desc_idx  = s->wValue & 0xFF;
    uint32_t len;

    switch (s->bRequest)
    {
        /* ---- Standard device requests ---- */
        case REQ_GET_DESCRIPTOR:
            switch (desc_type)
            {
                case DESC_DEVICE:
                    uart_send_string("GET Device Desc wLen=");
                    uart_send_hex32(s->wLength);
                    uart_send_string("\r\n");
                    len = sizeof(device_descriptor);
                    if (s->wLength < len) len = s->wLength;
                    uart_send_string("sending len=");
                    uart_send_hex32(len);
                    uart_send_string("\r\n");
                    ep0_send(device_descriptor, len);
                    break;

                case DESC_CONFIGURATION:
                    uart_send_string("CFG[0-3]=");
                    uart_send_hex(config_descriptor[0]);
                    uart_send_hex(config_descriptor[1]);
                    uart_send_hex(config_descriptor[2]);
                    uart_send_hex(config_descriptor[3]);
                    uart_send_string("\r\n");
                    uart_send_string("GET Config Desc wLen=");
                    uart_send_hex32(s->wLength);
                    uart_send_string(" size=");
                    uart_send_hex32(sizeof(config_descriptor));
                    uart_send_string("\r\n");
                    len = sizeof(config_descriptor);
                    if (s->wLength < len) len = s->wLength;
                    uart_send_string("sending=");
                    uart_send_hex32(len);
                    uart_send_string("\r\n");
                    ep0_send(config_descriptor, len);
                    break;

                case DESC_STRING:
                    uart_send_string("GET String\r\n");
                    switch (desc_idx)
                    {
                        case 0:
                            len = sizeof(string_lang);
                            if (s->wLength < len) len = s->wLength;
                            ep0_send(string_lang, len);
                            break;
                        case 1:
                            len = sizeof(string_manufacturer);
                            if (s->wLength < len) len = s->wLength;
                            ep0_send(string_manufacturer, len);
                            break;
                        case 2:
                            len = sizeof(string_product);
                            if (s->wLength < len) len = s->wLength;
                            ep0_send(string_product, len);
                            break;
                        case 3:
                            len = sizeof(string_serial);
                            if (s->wLength < len) len = s->wLength;
                            ep0_send(string_serial, len);
                            break;
                        default:
                            ep0_stall();
                            break;
                    }
                    break;

                default:
                    ep0_stall();
                    break;
            }
            break;
        ;
            case REQ_SET_ADDRESS:
                uart_send_string("SET Address\r\n");
                pending_addr = s->wValue & 0x7F;
                ep0_zlp();
                break;

         

        case REQ_SET_CONFIGURATION:
            uart_send_string("SET Configuration\r\n");

            /* EP1 IN — bulk, TX FIFO 1, 64 byte max packet */
            OTG_DIEPCTL1 = (1U << 28) |  /* USBAEP */
                           (1U << 27) |  /* SNAK */
                           (2U << 18) |  /* EPTYP = bulk */
                           (1U << 22) |  /* TXFNUM = 1 */
                           64U;

            /* EP1 OUT — bulk, 64 byte max packet */
            OTG_DOEPCTL1 = (1U << 28) |  /* USBAEP */
                           (1U << 27) |  /* SNAK */
                           (2U << 18) |  /* EPTYP = bulk */
                           64U;

            /* Arm EP1 OUT to receive data */
            OTG_DOEPTSIZ1 = (1U << 19) | 64U;
            OTG_DOEPCTL1  |= (1U << 31) | (1U << 26);

            /* EP2 IN — interrupt, TX FIFO 2, 8 byte max packet */
            OTG_DIEPCTL2 = (1U << 28) |  /* USBAEP */
                           (1U << 27) |  /* SNAK */
                           (3U << 18) |  /* EPTYP = interrupt */
                           (2U << 22) |  /* TXFNUM = 2 */
                           8U;

            ep0_zlp();
            uart_send_string("USB enumerated!\r\n");
            break;

        /* ---- CDC class requests ---- */
        case REQ_SET_LINE_CODING:
            uart_send_string("SET Line Coding\r\n");
            /* Host sends 7 bytes of line coding data — just ACK it */
            ep0_zlp();
            break;

        case REQ_GET_LINE_CODING:
        {
            uart_send_string("GET Line Coding\r\n");
            static const uint8_t line_coding[] = {
                0x00, 0xC2, 0x01, 0x00, /* 115200 baud */
                0x00,                    /* 1 stop bit */
                0x00,                    /* no parity */
                0x08,                    /* 8 data bits */
            };
            len = sizeof(line_coding);
            if (s->wLength < len) len = s->wLength;
            ep0_send(line_coding, len);
            break;
        }

        case REQ_SET_CONTROL_LINE:
            uart_send_string("SET Control Line\r\n");
            ep0_zlp();
            break;

        default:
            uart_send_string("STALL unknown req\r\n");
            ep0_stall();
            break;
    }
}

/* -------- RX FIFO handler -------- */
static void handle_rxflvl(void)
{
    while (OTG_GINTSTS & GINT_RXFLVL)
    {
        uint32_t status = OTG_GRXSTSP;
        uint8_t  epnum  = (status >> 0) & 0xF;
        uint16_t bcnt   = (status >> 4) & 0x7FF;
        uint8_t  pktsts = (status >> 17) & 0xF;

        switch (pktsts)
        {
            case 0x6:  /* Setup data */
            {
                uart_send_string("pktsts=6 SETUP data\r\n");
                /* Flush TX FIFO if there's a stale packet */
                if (OTG_DIEPTSIZ0 & (1U << 19))
                {
                    /* Flush EP0 TX FIFO */
                    OTG_DIEPCTL0 |= (1U << 27);  /* SNAK */
                    while (!(OTG_DIEPINT0 & (1U << 6)));  /* wait INEPNE */
                    while (!(OTG_GRSTCTL & GRSTCTL_AHBID));
                    OTG_GRSTCTL = (0U << 6) | (1U << 5);  /* flush FIFO 0 */
                    while (OTG_GRSTCTL & (1U << 5));
                    OTG_DIEPTSIZ0 = 0;
                }

                uint32_t w0 = OTG_DFIFO_EP0;
                uint32_t w1 = OTG_DFIFO_EP0;
                pending_setup.bmRequestType = (w0 >>  0) & 0xFF;
                pending_setup.bRequest      = (w0 >>  8) & 0xFF;
                pending_setup.wValue        = (w0 >> 16) & 0xFFFF;
                pending_setup.wIndex        = (w1 >>  0) & 0xFFFF;
                pending_setup.wLength       = (w1 >> 16) & 0xFFFF;
                break;
            }

            case 0x4:  /* Setup complete */
                uart_send_string("pktsts=4 SETUP complete\r\n");
                handle_setup(&pending_setup);
                break;

            case 0x3:  /* OUT transfer complete — re-arm EP0 OUT */
                    uart_send_string("pktsts=3 OUT transfer complete\r\n");
                    break;
            case 0x1:  /* Global OUT NAK */
                uart_send_string("pktsts=1 Global OUT NAK\r\n");
                ep0_arm_out();
                break;

            case 0x2:  /* OUT data */
                    if (epnum == 0)
                {
                    /* EP0 OUT data — consume from FIFO (should be ZLP for status stage) */
                    uint32_t words = (bcnt + 3) / 4;
                    for (uint32_t i = 0; i < words; i++)
                    {
                        uint32_t w = OTG_DFIFO_EP0;
                        (void)w;
                    }
                }
                else if (epnum == 1 && bcnt > 0)
                {
                    uint32_t words = (bcnt + 3) / 4;
                    for (uint32_t i = 0; i < words; i++)
                    {
                        uint32_t w = OTG_DFIFO_EP1;
                        (void)w;
                    }
                    OTG_DOEPTSIZ1 = (1U << 19) | 64U;
                    OTG_DOEPCTL1  |= (1U << 31) | (1U << 26);
                }
                break;

            default:
                break;
        }
    }
}

/* -------- Reset handler -------- */
static void handle_reset(void)
{
    uart_send_string("USB Reset\r\n");
    
    ep0_arm_out();

    /* NAK all OUT endpoints */
    OTG_DOEPCTL0 |= (1U << 27);

    /* Clear device address */
    OTG_DCFG &= ~(0x7FU << 4);

    /* Unmask EP interrupts */
    OTG_DAINTMSK = (1U << 0)  |  /* EP0 IN */
                   (1U << 16);   /* EP0 OUT */

    OTG_DIEPMSK = (1U << 0);     /* IN xfer complete */
    OTG_DOEPMSK = (1U << 0) |    /* OUT xfer complete */
                  (1U << 3);     /* Setup done */

    /* Arm EP0 OUT for setup packets */
    

    pending_addr = 0;
}

/* -------- Enumeration done handler -------- */
static void handle_enumdne(void)
{
    uart_send_string("Enumeration done\r\n");
    OTG_DIEPCTL0 &= ~(3U << 0);  /* MPSIZ = 64 */
    OTG_DAINTMSK |= (1U << 0);   /* Unmask EP0 IN */
    OTG_DIEPMSK  |= (1U << 0);   /* Unmask xfer complete */
}

/* -------- Main ISR -------- */
void OTG_FS_IRQHandler(void)
{
    uint32_t gintsts = OTG_GINTSTS & OTG_GINTMSK;

    if (gintsts & GINT_USBRST)
    {
        OTG_GINTSTS = GINT_USBRST;
        handle_reset();
    }

    if (gintsts & GINT_ENUMDNE)
    {
        OTG_GINTSTS = GINT_ENUMDNE;
        handle_enumdne();
    }

    if (gintsts & GINT_RXFLVL)
    {
        /* Mask RXFLVL while processing — unmask after */
        OTG_GINTMSK &= ~GINT_RXFLVL;
        handle_rxflvl();
        OTG_GINTMSK |= GINT_RXFLVL;
    }

    if (gintsts & GINT_IEPINT)
    {
        uint32_t diepint = OTG_DIEPINT0;
        OTG_DIEPINT0 = diepint;
        uart_send_string("IEPINT\r\n");

        if (diepint & (1U << 0))  /* Transfer complete */
        {
            OTG_DIEPCTL0 |= (1U << 27);  /* SNAK */

            if (pending_addr)
            {
                OTG_DCFG &= ~(0x7FU << 4);
                OTG_DCFG |=  ((uint32_t)pending_addr << 4);
                uart_send_string("Addr set\r\n");
                pending_addr = 0;
            }

            ep0_arm_out();
        }

        OTG_GINTSTS = GINT_IEPINT;
    }

    if (gintsts & GINT_OEPINT)
    {
        uint32_t doepint = OTG_DOEPINT0;
        OTG_DOEPINT0 = doepint;
        OTG_GINTSTS  = GINT_OEPINT;
    }

    if (gintsts & (1U << 11))  /* USBSUSP */
        OTG_GINTSTS = (1U << 11);

    if (gintsts & (1U << 31))  /* WKUPINT */
        OTG_GINTSTS = (1U << 31);
}