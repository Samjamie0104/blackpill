#include "clock.h"
#include "systick.h"
#include "uart.h"
#include "i2c.h"
#include "ssd1306.h"
#include "tinyusb/tusb.h"
#include "tinyusb/device/usbd.h"
#include "crypto.h"

#define RCC_AHB2ENR  (*(volatile uint32_t *)(0x40023800 + 0x34))

#define OTG_BASE     0x50000000U
#define OTG_GAHBCFG  (*(volatile uint32_t *)(OTG_BASE + 0x008))
#define OTG_GUSBCFG  (*(volatile uint32_t *)(OTG_BASE + 0x00C))
#define OTG_GRSTCTL  (*(volatile uint32_t *)(OTG_BASE + 0x010))
#define OTG_GINTSTS  (*(volatile uint32_t *)(OTG_BASE + 0x014))
#define OTG_GINTMSK  (*(volatile uint32_t *)(OTG_BASE + 0x018))
#define OTG_GRXFSIZ  (*(volatile uint32_t *)(OTG_BASE + 0x024))
#define OTG_GCCFG    (*(volatile uint32_t *)(OTG_BASE + 0x038))
#define OTG_DCFG     (*(volatile uint32_t *)(OTG_BASE + 0x800))
#define OTG_DSTS     (*(volatile uint32_t *)(OTG_BASE + 0x808))
#define OTG_DIEPMSK  (*(volatile uint32_t *)(OTG_BASE + 0x810))

#define NVIC_ICER2 (*(volatile uint32_t *)0xE000E188)
#define NVIC_ISER2 (*(volatile uint32_t *)0xE000E108)

/* GPIOA registers for USB pin configuration */
#define GPIOA_MODER   (*(volatile uint32_t *)0x40020000)
#define GPIOA_OSPEEDR (*(volatile uint32_t *)(0x40020000 + 0x08))
#define GPIOA_AFRH    (*(volatile uint32_t *)(0x40020000 + 0x24))

int main(void)
{
    clock_init();
    systick_init();
    uart_init();
    i2c_init();

    ssd1306_init();
    ssd1306_clear();
    ssd1306_set_cursor(0, 0);
    ssd1306_write_string("USB starting...");

    uart_send_string("BOOT\r\n");

    /* Enable OTG_FS clock */
    RCC_AHB2ENR |= (1U << 7);
    for (volatile int i = 0; i < 1000; i++);

    /* Configure PA11 (DM) and PA12 (DP) as AF10 (OTG_FS)
     * GPIOA clock is already on from uart_init(). */
    GPIOA_MODER   &= ~((3U << 22) | (3U << 24));
    GPIOA_MODER   |=  ((2U << 22) | (2U << 24));   /* Alternate Function */
    GPIOA_OSPEEDR |=  ((3U << 22) | (3U << 24));   /* Very high speed */
    GPIOA_AFRH    &= ~((0xFU << 12) | (0xFU << 16));
    GPIOA_AFRH    |=  ((10U << 12) | (10U << 16)); /* AF10 = OTG_FS */

    /* Force device mode and wait */
    OTG_GUSBCFG &= ~(1U << 29);
    OTG_GUSBCFG |=  (1U << 30);
    delay_ms(50);
    OTG_GINTSTS = (1U << 1);  /* clear MMIS */

    /* Configure TinyUSB */
    tud_configure_param_t cfg = {
        .dwc2 = { .vbus_sensing = false }
    };
    tud_configure(0, TUD_CFGID_DWC2, &cfg);

    tusb_rhport_init_t dev_init = {
        .role  = TUSB_ROLE_DEVICE,
        .speed = TUSB_SPEED_AUTO
    };

    /* Disable OTG interrupt during init */
    NVIC_ICER2 = (1U << 3);
    tusb_init(0, &dev_init);

    /* Re-enable OTG interrupt */
    NVIC_ISER2 = (1U << 3);
    uart_send_string("USB init done\r\n");
    while (1)
        tud_task();
}

static void cdc_write_reg(const char *name, uint32_t val)
{
    char line[24];
    uint8_t len = 0;
    while (*name) line[len++] = *name++;
    line[len++] = '='; line[len++] = '0'; line[len++] = 'x';
    for (int i = 28; i >= 0; i -= 4)
        line[len++] = "0123456789ABCDEF"[(val >> i) & 0xF];
    line[len++] = '\r'; line[len++] = '\n';
    tud_cdc_write(line, len);
}

static void cdc_send_reg_dump(void)
{
    cdc_write_reg("GAHBCFG", OTG_GAHBCFG);
    cdc_write_reg("GUSBCFG", OTG_GUSBCFG);
    cdc_write_reg("GRSTCTL", OTG_GRSTCTL);
    cdc_write_reg("GINTSTS", OTG_GINTSTS);
    cdc_write_reg("GINTMSK", OTG_GINTMSK);
    cdc_write_reg("GRXFSIZ", OTG_GRXFSIZ);
    cdc_write_reg("GCCFG",   OTG_GCCFG);
    cdc_write_reg("DCFG",    OTG_DCFG);
    cdc_write_reg("DSTS",    OTG_DSTS);
    cdc_write_reg("DIEPMSK", OTG_DIEPMSK);
    cdc_write_reg("AHB2ENR", RCC_AHB2ENR);
    tud_cdc_write_flush();
}

/* -------- Hex helpers -------- */
static int hex_nibble(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int parse_hex(const char *s, uint8_t *out, uint32_t nbytes)
{
    for (uint32_t i = 0; i < nbytes; i++) {
        int hi = hex_nibble(s[2 * i]);
        int lo = hex_nibble(s[2 * i + 1]);
        if (hi < 0 || lo < 0) return 0;
        out[i] = (uint8_t)((hi << 4) | lo);
    }
    return 1;
}

static void bytes_to_hex(const uint8_t *in, char *out, uint32_t nbytes)
{
    static const char h[] = "0123456789abcdef";
    for (uint32_t i = 0; i < nbytes; i++) {
        out[2 * i]     = h[in[i] >> 4];
        out[2 * i + 1] = h[in[i] & 0xf];
    }
}

/* -------- Signing key (set via 'setkey' command) -------- */
static uint8_t _sign_key[32];  /* zero-initialised = all-zero default key */
static uint8_t _key_locked;    /* set by 'lockkey'; cleared only by reset */

/* Volatile zero — prevents compiler erasure of sensitive data */
static void _zero_key(void)
{
    volatile uint8_t *p = _sign_key;
    for (int i = 0; i < 32; i++) p[i] = 0;
}

/* -------- Constant-time 32-byte compare -------- */
static int ct_eq32(const uint8_t *a, const uint8_t *b)
{
    uint8_t diff = 0;
    for (int i = 0; i < 32; i++) diff |= a[i] ^ b[i];
    return diff == 0;
}

/* -------- Command dispatcher -------- */
/* enc      <32hex-key> <32hex-data>  →  32hex ciphertext
 * dec      <32hex-key> <32hex-data>  →  32hex plaintext
 * hash     <hex-data>                →  64hex SHA-256
 * sign     <hex-data>                →  64hex HMAC-SHA256 (device key)
 * verify   <64hex-tag> <hex-data>    →  ok / fail
 * setkey   <64hex-key>               →  ok  (destructive: zeros old key first)
 * lockkey                            →  ok  (disables setkey until reset)
 * clearkey                           →  ok  (zeros key; rejected if locked)
 * reg                                →  register dump  */
static void process_command(const char *cmd, uint32_t len)
{
    if (len == 3 && cmd[0] == 'r' && cmd[1] == 'e' && cmd[2] == 'g') {
        cdc_send_reg_dump();
        return;
    }

    if (len == 69 && cmd[3] == ' ' && cmd[36] == ' ' &&
        ((cmd[0]=='e' && cmd[1]=='n' && cmd[2]=='c') ||
         (cmd[0]=='d' && cmd[1]=='e' && cmd[2]=='c')))
    {
        uint8_t key[16], data[16], result[16];
        char    out[34];

        if (!parse_hex(cmd + 4,  key,  16) ||
            !parse_hex(cmd + 37, data, 16)) {
            tud_cdc_write_str("ERR: bad hex\r\n");
            tud_cdc_write_flush();
            return;
        }

        if (cmd[0] == 'e')
            aes128_encrypt(key, data, result);
        else
            aes128_decrypt(key, data, result);

        bytes_to_hex(result, out, 16);
        out[32] = '\r'; out[33] = '\n';
        tud_cdc_write(out, 34);
        tud_cdc_write_flush();
        return;
    }

    /* hash <hex-data>  (1–32 bytes, i.e. 2–64 hex chars) */
    if (len >= 7 && len <= 69 && (len - 5) % 2 == 0 &&
        cmd[0]=='h' && cmd[1]=='a' && cmd[2]=='s' && cmd[3]=='h' && cmd[4]==' ')
    {
        uint32_t nbytes = (len - 5) / 2;
        uint8_t  data[32], digest[32];
        char     out[66];
        if (!parse_hex(cmd + 5, data, nbytes)) { tud_cdc_write_str("ERR: bad hex\r\n"); tud_cdc_write_flush(); return; }
        sha256(data, nbytes, digest);
        bytes_to_hex(digest, out, 32);
        out[64] = '\r'; out[65] = '\n';
        tud_cdc_write(out, 66);
        tud_cdc_write_flush();
        return;
    }

    /* setkey <64hex-key>  (exactly 32 bytes) — destructive: zeros old key first */
    if (len == 71 &&
        cmd[0]=='s' && cmd[1]=='e' && cmd[2]=='t' &&
        cmd[3]=='k' && cmd[4]=='e' && cmd[5]=='y' && cmd[6]==' ')
    {
        if (_key_locked) { tud_cdc_write_str("ERR: locked\r\n"); tud_cdc_write_flush(); return; }
        _zero_key();
        if (!parse_hex(cmd + 7, _sign_key, 32)) { tud_cdc_write_str("ERR: bad hex\r\n"); tud_cdc_write_flush(); return; }
        tud_cdc_write_str("ok\r\n");
        tud_cdc_write_flush();
        return;
    }

    /* lockkey — prevents further setkey/clearkey until reset */
    if (len == 7 &&
        cmd[0]=='l' && cmd[1]=='o' && cmd[2]=='c' && cmd[3]=='k' &&
        cmd[4]=='k' && cmd[5]=='e' && cmd[6]=='y')
    {
        _key_locked = 1;
        tud_cdc_write_str("ok\r\n");
        tud_cdc_write_flush();
        return;
    }

    /* clearkey — zeros the key; rejected if locked */
    if (len == 8 &&
        cmd[0]=='c' && cmd[1]=='l' && cmd[2]=='e' && cmd[3]=='a' &&
        cmd[4]=='r' && cmd[5]=='k' && cmd[6]=='e' && cmd[7]=='y')
    {
        if (_key_locked) { tud_cdc_write_str("ERR: locked\r\n"); tud_cdc_write_flush(); return; }
        _zero_key();
        tud_cdc_write_str("ok\r\n");
        tud_cdc_write_flush();
        return;
    }

    /* sign <hex-data>  (1–32 bytes) */
    if (len >= 7 && len <= 69 && (len - 5) % 2 == 0 &&
        cmd[0]=='s' && cmd[1]=='i' && cmd[2]=='g' && cmd[3]=='n' && cmd[4]==' ')
    {
        uint32_t nbytes = (len - 5) / 2;
        uint8_t  data[32], tag[32];
        char     out[66];
        if (!parse_hex(cmd + 5, data, nbytes)) { tud_cdc_write_str("ERR: bad hex\r\n"); tud_cdc_write_flush(); return; }
        hmac_sha256(_sign_key, 32, data, nbytes, tag);
        bytes_to_hex(tag, out, 32);
        out[64] = '\r'; out[65] = '\n';
        tud_cdc_write(out, 66);
        tud_cdc_write_flush();
        return;
    }

    /* verify <64hex-tag> <hex-data>  (tag=32 bytes, data=1–32 bytes) */
    if (len >= 73 && len <= 137 && (len - 72) % 2 == 0 &&
        cmd[0]=='v' && cmd[1]=='e' && cmd[2]=='r' &&
        cmd[3]=='i' && cmd[4]=='f' && cmd[5]=='y' &&
        cmd[6]==' ' && cmd[71]==' ')
    {
        uint32_t nbytes = (len - 72) / 2;
        uint8_t  expected[32], data[32], computed[32];
        if (!parse_hex(cmd + 7,  expected, 32) ||
            !parse_hex(cmd + 72, data,     nbytes))
        {
            tud_cdc_write_str("ERR: bad hex\r\n"); tud_cdc_write_flush(); return;
        }
        hmac_sha256(_sign_key, 32, data, nbytes, computed);
        tud_cdc_write_str(ct_eq32(computed, expected) ? "ok\r\n" : "fail\r\n");
        tud_cdc_write_flush();
        return;
    }

    tud_cdc_write_str("?\r\n");
    tud_cdc_write_flush();
}

/* -------- Line-buffered RX -------- */
static char    _linebuf[160];
static uint8_t _linelen;

void tud_cdc_rx_cb(uint8_t itf)
{
    (void)itf;
    uint8_t buf[64];
    uint32_t count = tud_cdc_read(buf, sizeof(buf));

    for (uint32_t i = 0; i < count; i++) {
        char c = (char)buf[i];
        if (c == '\r' || c == '\n') {
            if (_linelen > 0) {
                process_command(_linebuf, _linelen);
                _linelen = 0;
            }
        } else if (_linelen < (uint8_t)(sizeof(_linebuf) - 1)) {
            _linebuf[_linelen++] = c;
        }
    }
}

void tud_mount_cb(void)
{
    uart_send_string("USB mounted!\r\n");
    ssd1306_clear();
    ssd1306_set_cursor(0, 0);
    ssd1306_write_string("USB Ready!");
}

void tud_umount_cb(void)
{
    uart_send_string("USB unmounted\r\n");
}

void tud_suspend_cb(bool remote_wakeup_en)
{
    (void)remote_wakeup_en;
    uart_send_string("USB suspended\r\n");
}

void tud_resume_cb(void)
{
    uart_send_string("USB resumed\r\n");
}