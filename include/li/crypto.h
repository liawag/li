/* 中文：工具链密码学辅助（SHA-256、SHA-512、Ed25519 签名）。 */
/* English: Toolchain cryptography helpers (SHA-256, SHA-512, Ed25519 signatures). */
#ifndef LI_CRYPTO_H
#define LI_CRYPTO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void li_sha256(const void *data, size_t len, uint8_t out[32]);
void li_sha512(const void *data, size_t len, uint8_t out[64]);
bool li_ed25519_pubkey(const uint8_t seed[32], uint8_t pk_out[32]);
bool li_ed25519_sign(const uint8_t seed[32], const void *msg, size_t len,
                     uint8_t sig_out[64]);
bool li_ed25519_verify(const uint8_t pk[32], const void *msg, size_t len,
                       const uint8_t sig[64]);
void li_hex_encode(const uint8_t *data, size_t len, char *out);
bool li_hex_decode(const char *hex, uint8_t *out, size_t len);

#endif
