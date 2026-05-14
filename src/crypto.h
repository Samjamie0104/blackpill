#ifndef CRYPTO_H
#define CRYPTO_H

#include <stdint.h>

/* AES-128 ECB */
void aes128_encrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]);
void aes128_decrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]);

/* SHA-256 */
typedef struct {
    uint32_t h[8];
    uint8_t  buf[64];
    uint32_t len_lo;
    uint32_t len_hi;
    uint8_t  buflen;
} sha256_ctx;

void sha256_init(sha256_ctx *ctx);
void sha256_update(sha256_ctx *ctx, const uint8_t *data, uint32_t len);
void sha256_final(sha256_ctx *ctx, uint8_t out[32]);
void sha256(const uint8_t *data, uint32_t len, uint8_t out[32]);

/* HMAC-SHA256 */
void hmac_sha256(const uint8_t *key, uint32_t keylen,
                 const uint8_t *msg, uint32_t msglen,
                 uint8_t out[32]);

#endif
