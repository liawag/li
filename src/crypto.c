/* 中文：工具链密码学实现（自研 SHA-256/SHA-512 与 Ed25519，无外部密码库依赖）。 */
/* English: Toolchain cryptography implementation (own SHA-256/SHA-512 and Ed25519, no external crypto library). */
#include "li/crypto.h"

#include <stdlib.h>
#include <string.h>

/* 中文：可移植 128 位无符号算术（替代 __int128，兼容 32 位与交叉目标）。 */
/* English: Portable 128-bit unsigned arithmetic (replaces __int128, works on 32-bit and cross targets). */
typedef struct { uint64_t lo, hi; } u128;

static u128 u128_from(uint64_t v)
{
    u128 r;
    r.lo = v;
    r.hi = 0;
    return r;
}

static u128 u128_mul64(uint64_t a, uint64_t b)
{
    uint64_t a0 = (uint32_t)a, a1 = a >> 32;
    uint64_t b0 = (uint32_t)b, b1 = b >> 32;
    uint64_t p00 = a0 * b0;
    uint64_t p01 = a0 * b1;
    uint64_t p10 = a1 * b0;
    uint64_t p11 = a1 * b1;
    uint64_t mid = (p00 >> 32) + (uint32_t)p01 + (uint32_t)p10;
    u128 r;
    r.lo = (p00 & 0xffffffffULL) | (mid << 32);
    r.hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
    return r;
}

static u128 u128_add(u128 a, u128 b)
{
    u128 r;
    r.lo = a.lo + b.lo;
    r.hi = a.hi + b.hi + (r.lo < a.lo ? 1 : 0);
    return r;
}

static u128 u128_mul_small(u128 a, uint64_t m)
{
    u128 low = u128_mul64(a.lo, m);
    u128 high = u128_mul64(a.hi, m);
    u128 r;
    r.lo = low.lo;
    r.hi = low.hi + high.lo;
    return r;
}

static u128 u128_shr(u128 x, unsigned n)
{
    u128 r;
    if (n == 0) {
        return x;
    }
    if (n >= 64) {
        r.lo = x.hi >> (n - 64);
        r.hi = 0;
    } else {
        r.lo = (x.lo >> n) | (x.hi << (64 - n));
        r.hi = x.hi >> n;
    }
    return r;
}

static bool u128_zero(u128 x) { return x.lo == 0 && x.hi == 0; }

static const uint64_t SHA512_K[80] = {
    0x428a2f98d728ae22ULL, 0x7137449123ef65cdULL, 0xb5c0fbcfec4d3b2fULL, 0xe9b5dba58189dbbcULL,
    0x3956c25bf348b538ULL, 0x59f111f1b605d019ULL, 0x923f82a4af194f9bULL, 0xab1c5ed5da6d8118ULL,
    0xd807aa98a3030242ULL, 0x12835b0145706fbeULL, 0x243185be4ee4b28cULL, 0x550c7dc3d5ffb4e2ULL,
    0x72be5d74f27b896fULL, 0x80deb1fe3b1696b1ULL, 0x9bdc06a725c71235ULL, 0xc19bf174cf692694ULL,
    0xe49b69c19ef14ad2ULL, 0xefbe4786384f25e3ULL, 0x0fc19dc68b8cd5b5ULL, 0x240ca1cc77ac9c65ULL,
    0x2de92c6f592b0275ULL, 0x4a7484aa6ea6e483ULL, 0x5cb0a9dcbd41fbd4ULL, 0x76f988da831153b5ULL,
    0x983e5152ee66dfabULL, 0xa831c66d2db43210ULL, 0xb00327c898fb213fULL, 0xbf597fc7beef0ee4ULL,
    0xc6e00bf33da88fc2ULL, 0xd5a79147930aa725ULL, 0x06ca6351e003826fULL, 0x142929670a0e6e70ULL,
    0x27b70a8546d22ffcULL, 0x2e1b21385c26c926ULL, 0x4d2c6dfc5ac42aedULL, 0x53380d139d95b3dfULL,
    0x650a73548baf63deULL, 0x766a0abb3c77b2a8ULL, 0x81c2c92e47edaee6ULL, 0x92722c851482353bULL,
    0xa2bfe8a14cf10364ULL, 0xa81a664bbc423001ULL, 0xc24b8b70d0f89791ULL, 0xc76c51a30654be30ULL,
    0xd192e819d6ef5218ULL, 0xd69906245565a910ULL, 0xf40e35855771202aULL, 0x106aa07032bbd1b8ULL,
    0x19a4c116b8d2d0c8ULL, 0x1e376c085141ab53ULL, 0x2748774cdf8eeb99ULL, 0x34b0bcb5e19b48a8ULL,
    0x391c0cb3c5c95a63ULL, 0x4ed8aa4ae3418acbULL, 0x5b9cca4f7763e373ULL, 0x682e6ff3d6b2b8a3ULL,
    0x748f82ee5defb2fcULL, 0x78a5636f43172f60ULL, 0x84c87814a1f0ab72ULL, 0x8cc702081a6439ecULL,
    0x90befffa23631e28ULL, 0xa4506cebde82bde9ULL, 0xbef9a3f7b2c67915ULL, 0xc67178f2e372532bULL,
    0xca273eceea26619cULL, 0xd186b8c721c0c207ULL, 0xeada7dd6cde0eb1eULL, 0xf57d4f7fee6ed178ULL,
    0x06f067aa72176fbaULL, 0x0a637dc5a2c898a6ULL, 0x113f9804bef90daeULL, 0x1b710b35131c471bULL,
    0x28db77f523047d84ULL, 0x32caab7b40c72493ULL, 0x3c9ebe0a15c9bebcULL, 0x431d67c49c100d4cULL,
    0x4cc5d4becb3e42b6ULL, 0x597f299cfc657e2aULL, 0x5fcb6fab3ad6faecULL, 0x6c44198c4a475817ULL,
};
static const uint64_t SHA512_H0[8] = {
    0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL, 0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL, 0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL, 0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL
};
static const uint32_t SHA256_K[64] = {
    0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U,
    0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
    0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U,
    0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
    0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU,
    0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
    0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U,
    0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
    0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U,
    0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
    0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U,
    0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
    0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U,
    0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
    0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U,
    0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U,
};
static const uint32_t SHA256_H0[8] = {
    0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU, 0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U
};


static uint32_t rotr32(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
static uint64_t rotr64(uint64_t x, int n) { return (x >> n) | (x << (64 - n)); }

static void sha256_block(uint32_t h[8], const uint8_t block[64])
{
    uint32_t w[64];
    for (int i = 0; i < 16; i++) {
        w[i] = ((uint32_t)block[i * 4] << 24) |
               ((uint32_t)block[i * 4 + 1] << 16) |
               ((uint32_t)block[i * 4 + 2] << 8) |
               (uint32_t)block[i * 4 + 3];
    }
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = rotr32(w[i - 15], 7) ^ rotr32(w[i - 15], 18) ^
                      (w[i - 15] >> 3);
        uint32_t s1 = rotr32(w[i - 2], 17) ^ rotr32(w[i - 2], 19) ^
                      (w[i - 2] >> 10);
        w[i] = s0 + w[i - 16] + s1 + w[i - 7];
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
    uint32_t e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; i++) {
        uint32_t S1 = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
        uint32_t ch = (e & f) ^ (~e & g);
        uint32_t t1 = hh + S1 + ch + SHA256_K[i] + w[i];
        uint32_t S0 = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = S0 + maj;
        hh = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d;
    h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}

void li_sha256(const void *data, size_t len, uint8_t out[32])
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t h[8];
    memcpy(h, SHA256_H0, sizeof(h));
    size_t off = 0;
    while (len - off >= 64) {
        sha256_block(h, p + off);
        off += 64;
    }
    size_t rem = len - off;
    uint8_t tail[128];
    memset(tail, 0, sizeof(tail));
    if (rem > 0) {
        memcpy(tail, p + off, rem);
    }
    tail[rem] = 0x80;
    size_t tail_len = rem + 1 + 8 <= 64 ? 64 : 128;
    uint64_t bits = (uint64_t)len * 8;
    for (int i = 0; i < 8; i++) {
        tail[tail_len - 1 - i] = (uint8_t)(bits >> (8 * i));
    }
    sha256_block(h, tail);
    if (tail_len == 128) {
        sha256_block(h, tail + 64);
    }
    for (int i = 0; i < 8; i++) {
        out[i * 4] = (uint8_t)(h[i] >> 24);
        out[i * 4 + 1] = (uint8_t)(h[i] >> 16);
        out[i * 4 + 2] = (uint8_t)(h[i] >> 8);
        out[i * 4 + 3] = (uint8_t)h[i];
    }
}

static void sha512_block(uint64_t h[8], const uint8_t block[128])
{
    uint64_t w[80];
    for (int i = 0; i < 16; i++) {
        uint64_t v = 0;
        for (int k = 0; k < 8; k++) {
            v = (v << 8) | block[i * 8 + k];
        }
        w[i] = v;
    }
    for (int i = 16; i < 80; i++) {
        uint64_t s0 = rotr64(w[i - 15], 1) ^ rotr64(w[i - 15], 8) ^
                      (w[i - 15] >> 7);
        uint64_t s1 = rotr64(w[i - 2], 19) ^ rotr64(w[i - 2], 61) ^
                      (w[i - 2] >> 6);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint64_t a = h[0], b = h[1], c = h[2], d = h[3];
    uint64_t e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 80; i++) {
        uint64_t S1 = rotr64(e, 14) ^ rotr64(e, 18) ^ rotr64(e, 41);
        uint64_t ch = (e & f) ^ (~e & g);
        uint64_t t1 = hh + S1 + ch + SHA512_K[i] + w[i];
        uint64_t S0 = rotr64(a, 28) ^ rotr64(a, 34) ^ rotr64(a, 39);
        uint64_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint64_t t2 = S0 + maj;
        hh = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d;
    h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}

void li_sha512(const void *data, size_t len, uint8_t out[64])
{
    const uint8_t *p = (const uint8_t *)data;
    uint64_t h[8];
    memcpy(h, SHA512_H0, sizeof(h));
    size_t off = 0;
    while (len - off >= 128) {
        sha512_block(h, p + off);
        off += 128;
    }
    size_t rem = len - off;
    uint8_t tail[256];
    memset(tail, 0, sizeof(tail));
    if (rem > 0) {
        memcpy(tail, p + off, rem);
    }
    tail[rem] = 0x80;
    size_t tail_len = rem + 1 + 16 <= 128 ? 128 : 256;
    uint64_t bits_hi = (uint64_t)((uint64_t)len >> 61);
    uint64_t bits_lo = (uint64_t)len << 3;
    for (int i = 0; i < 8; i++) {
        tail[tail_len - 1 - i] = (uint8_t)(bits_lo >> (8 * i));
        tail[tail_len - 9 - i] = (uint8_t)(bits_hi >> (8 * i));
    }
    sha512_block(h, tail);
    if (tail_len == 256) {
        sha512_block(h, tail + 128);
    }
    for (int i = 0; i < 8; i++) {
        for (int k = 0; k < 8; k++) {
            out[i * 8 + k] = (uint8_t)(h[i] >> (56 - 8 * k));
        }
    }
}

/* 中文：Ed25519 域运算（GF(2^255-19)，5×51 位肢体）。 */
typedef struct {
    uint64_t v[5];
} fe;

static const fe ED_D = {{0x34dca135978a3ULL, 0x1a8283b156ebdULL, 0x5e7a26001c029ULL, 0x739c663a03cbbULL, 0x52036cee2b6ffULL}};
static const fe ED_D2 = {{0x69b9426b2f159ULL, 0x35050762add7aULL, 0x3cf44c0038052ULL, 0x6738cc7407977ULL, 0x2406d9dc56dffULL}};
static const fe ED_SQRTM1 = {{0x61b274a0ea0b0ULL, 0xd5a5fc8f189dULL, 0x7ef5e9cbd0c60ULL, 0x78595a6804c9eULL, 0x2b8324804fc1dULL}};
static const uint8_t ED_P_MINUS_2[32] = {0xeb, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x7f};
static const uint8_t ED_P58[32] = {0xfd, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x0f};
static const uint64_t ED_L[4] = {0x5812631a5cf5d3edULL, 0x14def9dea2f79cd6ULL, 0x0000000000000000ULL, 0x1000000000000000ULL};

#define FE_MASK ((1ULL << 51) - 1)

static const fe FE_ZERO = {{0, 0, 0, 0, 0}};
static const fe FE_ONE = {{1, 0, 0, 0, 0}};
static const fe FE_P = {{(1ULL << 51) - 19, FE_MASK, FE_MASK, FE_MASK,
                         FE_MASK}};

static void fe_carry(fe *o)
{
    uint64_t c = 0;
    for (int i = 0; i < 5; i++) {
        uint64_t x = o->v[i] + c;
        o->v[i] = x & FE_MASK;
        c = x >> 51;
    }
    o->v[0] += c * 19;
    c = o->v[0] >> 51;
    o->v[0] &= FE_MASK;
    o->v[1] += c;
}

static void fe_add(fe *o, const fe *a, const fe *b)
{
    fe t;
    for (int i = 0; i < 5; i++) {
        t.v[i] = a->v[i] + b->v[i];
    }
    fe_carry(&t);
    *o = t;
}

static void fe_sub(fe *o, const fe *a, const fe *b)
{
    static const uint64_t twop[5] = {2 * ((1ULL << 51) - 19),
                                     2 * FE_MASK, 2 * FE_MASK, 2 * FE_MASK,
                                     2 * FE_MASK};
    fe t;
    for (int i = 0; i < 5; i++) {
        t.v[i] = a->v[i] + twop[i] - b->v[i];
    }
    fe_carry(&t);
    fe_carry(&t);
    *o = t;
}

static void fe_mul(fe *o, const fe *a, const fe *b)
{
    u128 t[5] = {{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}};
    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 5; j++) {
            u128 prod = u128_mul64(a->v[i], b->v[j]);
            int k = i + j;
            if (k >= 5) {
                t[k - 5] = u128_add(t[k - 5], u128_mul_small(prod, 19));
            } else {
                t[k] = u128_add(t[k], prod);
            }
        }
    }
    uint64_t r[5];
    u128 c = u128_from(0);
    for (int i = 0; i < 5; i++) {
        u128 x = u128_add(t[i], c);
        r[i] = x.lo & FE_MASK;
        c = u128_shr(x, 51);
    }
    for (int it = 0; it < 3 && !u128_zero(c); it++) {
        u128 x = u128_add(u128_from(r[0]), u128_mul_small(c, 19));
        r[0] = x.lo & FE_MASK;
        c = u128_shr(x, 51);
        for (int i = 1; i < 5 && !u128_zero(c); i++) {
            x = u128_add(u128_from(r[i]), c);
            r[i] = x.lo & FE_MASK;
            c = u128_shr(x, 51);
        }
    }
    for (int i = 0; i < 5; i++) {
        o->v[i] = r[i];
    }
}

static void fe_sq(fe *o, const fe *a) { fe_mul(o, a, a); }

static void fe_pow(fe *o, const fe *a, const uint8_t exp[32])
{
    fe res = FE_ONE;
    fe base = *a;
    for (int bit = 0; bit < 256; bit++) {
        if ((exp[bit / 8] >> (bit % 8)) & 1) {
            fe_mul(&res, &res, &base);
        }
        fe_sq(&base, &base);
    }
    *o = res;
}

static void fe_inv(fe *o, const fe *a)
{
    fe_pow(o, a, ED_P_MINUS_2);
}

static void fe_tobytes(fe *f, uint8_t out[32]);

static bool fe_gte_p(const fe *a)
{
    for (int i = 4; i >= 0; i--) {
        if (a->v[i] > FE_P.v[i]) {
            return true;
        }
        if (a->v[i] < FE_P.v[i]) {
            return false;
        }
    }
    return true;
}

static void fe_canon(fe *a)
{
    fe_carry(a);
    if (fe_gte_p(a)) {
        uint64_t borrow = 0;
        for (int i = 0; i < 5; i++) {
            uint64_t pi = FE_P.v[i];
            if (a->v[i] < pi + borrow) {
                a->v[i] = a->v[i] + (1ULL << 51) - pi - borrow;
                borrow = 1;
            } else {
                a->v[i] = a->v[i] - pi - borrow;
                borrow = 0;
            }
        }
    }
}

static bool fe_eq(const fe *a, const fe *b)
{
    fe x = *a;
    fe y = *b;
    uint8_t bx[32];
    uint8_t by[32];
    fe_tobytes(&x, bx);
    fe_tobytes(&y, by);
    return memcmp(bx, by, 32) == 0;
}

static void fe_tobytes(fe *f, uint8_t out[32])
{
    fe_canon(f);
    memset(out, 0, 32);
    for (int bit = 0; bit < 255; bit++) {
        if ((f->v[bit / 51] >> (bit % 51)) & 1) {
            out[bit / 8] |= (uint8_t)(1 << (bit % 8));
        }
    }
}

static bool fe_frombytes(fe *o, const uint8_t in[32])
{
    memset(o, 0, sizeof(*o));
    for (int bit = 0; bit < 255; bit++) {
        if ((in[bit / 8] >> (bit % 8)) & 1) {
            o->v[bit / 51] |= 1ULL << (bit % 51);
        }
    }
    /* 中文：检查 y < p。 */
    for (int i = 4; i >= 0; i--) {
        if (o->v[i] < FE_P.v[i]) {
            return true;
        }
        if (o->v[i] > FE_P.v[i]) {
            return false;
        }
    }
    return false;
}

static bool fe_isneg(const fe *a)
{
    fe t = *a;
    uint8_t b[32];
    fe_tobytes(&t, b);
    return (b[0] & 1) != 0;
}

typedef struct {
    fe X, Y, Z, T;
} pt;

static void pt_identity(pt *r)
{
    r->X = FE_ZERO;
    r->Y = FE_ONE;
    r->Z = FE_ONE;
    r->T = FE_ZERO;
}

static void pt_add(pt *o, const pt *p, const pt *q)
{
    fe A, B, C, D, E, F, G, H, t1, t2;
    fe_sub(&t1, &p->Y, &p->X);
    fe_sub(&t2, &q->Y, &q->X);
    fe_mul(&A, &t1, &t2);
    fe_add(&t1, &p->Y, &p->X);
    fe_add(&t2, &q->Y, &q->X);
    fe_mul(&B, &t1, &t2);
    fe_mul(&C, &p->T, &ED_D2);
    fe_mul(&C, &C, &q->T);
    fe_mul(&D, &p->Z, &q->Z);
    fe_add(&D, &D, &D);
    fe_sub(&E, &B, &A);
    fe_sub(&F, &D, &C);
    fe_add(&G, &D, &C);
    fe_add(&H, &B, &A);
    fe_mul(&o->X, &E, &F);
    fe_mul(&o->Y, &G, &H);
    fe_mul(&o->T, &E, &H);
    fe_mul(&o->Z, &F, &G);
}

static void pt_scalarmult(pt *r, const pt *base, const uint8_t s[32])
{
    pt acc;
    pt b = *base;
    pt_identity(&acc);
    for (int i = 0; i < 256; i++) {
        if ((s[i / 8] >> (i % 8)) & 1) {
            pt_add(&acc, &acc, &b);
        }
        pt_add(&b, &b, &b);
    }
    *r = acc;
}

static bool pt_decode(pt *r, const uint8_t enc[32])
{
    fe y;
    if (!fe_frombytes(&y, enc)) {
        return false;
    }
    bool sign = (enc[31] >> 7) & 1;
    fe y2, u, v, v3, v7, uv3, uv7, powr, x, check;
    fe_sq(&y2, &y);
    fe_sub(&u, &y2, &FE_ONE);
    fe_mul(&v, &ED_D, &y2);
    fe_add(&v, &v, &FE_ONE);
    fe_sq(&v3, &v);
    fe_mul(&v3, &v3, &v);
    fe_sq(&v7, &v3);
    fe_mul(&v7, &v7, &v);
    fe_mul(&uv3, &u, &v3);
    fe_mul(&uv7, &u, &v7);
    fe_pow(&powr, &uv7, ED_P58);
    fe_mul(&x, &uv3, &powr);
    fe_sq(&check, &x);
    fe_mul(&check, &check, &v);
    fe negu;
    fe_sub(&negu, &FE_ZERO, &u);
    if (fe_eq(&check, &u)) {
        /* ok */
    } else if (fe_eq(&check, &negu)) {
        fe_mul(&x, &x, &ED_SQRTM1);
        fe_sq(&check, &x);
        fe_mul(&check, &check, &v);
        if (!fe_eq(&check, &u)) {
            return false;
        }
    } else {
        return false;
    }
    if (fe_isneg(&x) != sign) {
        fe_sub(&x, &FE_ZERO, &x);
    }
    r->X = x;
    r->Y = y;
    r->Z = FE_ONE;
    fe_mul(&r->T, &x, &y);
    return true;
}

static void pt_encode(const pt *p, uint8_t out[32])
{
    fe zinv, x, y;
    fe_inv(&zinv, &p->Z);
    fe_mul(&x, &p->X, &zinv);
    fe_mul(&y, &p->Y, &zinv);
    fe_tobytes(&y, out);
    if (fe_isneg(&x)) {
        out[31] |= 0x80;
    }
}

static bool pt_eq(const pt *a, const pt *b)
{
    uint8_t ea[32];
    uint8_t eb[32];
    pt_encode(a, ea);
    pt_encode(b, eb);
    return memcmp(ea, eb, 32) == 0;
}

/* 中文：Ed25519 标量模 L 约简（512 位输入）。 */
static void sc_reduce_limbs(const uint64_t in[8], uint64_t out[4])
{
    uint64_t rem[4] = {0, 0, 0, 0};
    const uint64_t L[4] = {ED_L[0], ED_L[1], ED_L[2], ED_L[3]};
    for (int bit = 511; bit >= 0; bit--) {
        uint64_t carry = (in[bit / 64] >> (bit % 64)) & 1;
        for (int i = 0; i < 4; i++) {
            uint64_t next = rem[i] >> 63;
            rem[i] = (rem[i] << 1) | carry;
            carry = next;
        }
        bool ge = false;
        for (int i = 3; i >= 0; i--) {
            if (rem[i] > L[i]) { ge = true; break; }
            if (rem[i] < L[i]) { ge = false; break; }
            if (i == 0) { ge = true; }
        }
        if (ge) {
            uint64_t borrow = 0;
            for (int i = 0; i < 4; i++) {
                uint64_t li = L[i];
                uint64_t prev = rem[i];
                rem[i] = prev - li - borrow;
                borrow = (prev < li) || (borrow != 0 && prev == li);
            }
        }
    }
    for (int i = 0; i < 4; i++) {
        out[i] = rem[i];
    }
}

static void load4(const uint8_t b[32], uint64_t w[4])
{
    for (int i = 0; i < 4; i++) {
        uint64_t v = 0;
        for (int k = 0; k < 8; k++) {
            v |= (uint64_t)b[i * 8 + k] << (8 * k);
        }
        w[i] = v;
    }
}

static void store4(const uint64_t w[4], uint8_t b[32])
{
    for (int i = 0; i < 4; i++) {
        for (int k = 0; k < 8; k++) {
            b[i * 8 + k] = (uint8_t)(w[i] >> (8 * k));
        }
    }
}

static void sc_reduce(const uint8_t in[64], uint8_t out[32])
{
    uint64_t w[8];
    uint64_t r[4];
    for (int i = 0; i < 8; i++) {
        uint64_t v = 0;
        for (int k = 0; k < 8; k++) {
            v |= (uint64_t)in[i * 8 + k] << (8 * k);
        }
        w[i] = v;
    }
    sc_reduce_limbs(w, r);
    store4(r, out);
}

static void sc_muladd(uint8_t out[32], const uint8_t a[32],
                      const uint8_t b[32], const uint8_t c[32])
{
    uint64_t aw[4], bw[4], cw[4];
    load4(a, aw);
    load4(b, bw);
    load4(c, cw);
    uint64_t prod[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    for (int i = 0; i < 4; i++) {
        u128 carry = u128_from(0);
        for (int j = 0; j < 4; j++) {
            u128 cur = u128_add(u128_add(u128_mul64(aw[i], bw[j]),
                                         u128_from(prod[i + j])), carry);
            prod[i + j] = cur.lo;
            carry = u128_shr(cur, 64);
        }
        u128 cur = u128_add(u128_from(prod[i + 4]), carry);
        prod[i + 4] = cur.lo;
        if (cur.hi != 0 && i + 5 < 8) {
            /* 中文：进位继续传播。 */
            uint64_t c2 = cur.hi;
            int k = i + 5;
            while (c2 != 0 && k < 8) {
                uint64_t s = prod[k] + c2;
                uint64_t nc = s < prod[k] ? 1 : 0;
                prod[k] = s;
                c2 = nc;
                k++;
            }
        }
    }
    u128 carry = u128_from(0);
    for (int i = 0; i < 4; i++) {
        u128 cur = u128_add(u128_add(u128_from(prod[i]), u128_from(cw[i])),
                            carry);
        prod[i] = cur.lo;
        carry = u128_shr(cur, 64);
    }
    for (int i = 4; i < 8 && !u128_zero(carry); i++) {
        u128 cur = u128_add(u128_from(prod[i]), carry);
        prod[i] = cur.lo;
        carry = u128_shr(cur, 64);
    }
    uint64_t r[4];
    sc_reduce_limbs(prod, r);
    store4(r, out);
}

static const uint8_t ED_BASE_ENC[32] = {
    0x58, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66,
    0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66,
    0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66,
    0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66
};

bool li_ed25519_pubkey(const uint8_t seed[32], uint8_t pk_out[32])
{
    uint8_t h[64];
    li_sha512(seed, 32, h);
    h[0] &= 248;
    h[31] &= 127;
    h[31] |= 64;
    pt base, r;
    if (!pt_decode(&base, ED_BASE_ENC)) {
        return false;
    }
    pt_scalarmult(&r, &base, h);
    pt_encode(&r, pk_out);
    return true;
}

bool li_ed25519_sign(const uint8_t seed[32], const void *msg, size_t len,
                     uint8_t sig_out[64])
{
    uint8_t h[64];
    li_sha512(seed, 32, h);
    h[0] &= 248;
    h[31] &= 127;
    h[31] |= 64;
    uint8_t pk[32];
    if (!li_ed25519_pubkey(seed, pk)) {
        return false;
    }
    /* 中文：r = SHA512(prefix || msg) mod L。 */
    uint8_t *buf = (uint8_t *)malloc(64 + len);
    if (buf == NULL) {
        return false;
    }
    memcpy(buf, h + 32, 32);
    if (len > 0) {
        memcpy(buf + 32, msg, len);
    }
    uint8_t rh[64];
    li_sha512(buf, 32 + len, rh);
    uint8_t r[32];
    sc_reduce(rh, r);
    pt base, R;
    if (!pt_decode(&base, ED_BASE_ENC)) {
        free(buf);
        return false;
    }
    pt_scalarmult(&R, &base, r);
    pt_encode(&R, sig_out);
    /* 中文：k = SHA512(R || pk || msg) mod L。 */
    uint8_t *buf2 = (uint8_t *)malloc(64 + len);
    if (buf2 == NULL) {
        free(buf);
        return false;
    }
    memcpy(buf2, sig_out, 32);
    memcpy(buf2 + 32, pk, 32);
    if (len > 0) {
        memcpy(buf2 + 64, msg, len);
    }
    uint8_t kh[64];
    li_sha512(buf2, 64 + len, kh);
    free(buf);
    free(buf2);
    uint8_t k[32];
    sc_reduce(kh, k);
    uint8_t a[32];
    memcpy(a, h, 32);
    sc_muladd(sig_out + 32, k, a, r);
    return true;
}

bool li_ed25519_verify(const uint8_t pk[32], const void *msg, size_t len,
                       const uint8_t sig[64])
{
    pt A, R;
    if (!pt_decode(&A, pk)) {
        return false;
    }
    if (!pt_decode(&R, sig)) {
        return false;
    }
    uint8_t *buf = (uint8_t *)malloc(64 + len);
    if (buf == NULL) {
        return false;
    }
    memcpy(buf, sig, 32);
    memcpy(buf + 32, pk, 32);
    if (len > 0) {
        memcpy(buf + 64, msg, len);
    }
    uint8_t kh[64];
    li_sha512(buf, 64 + len, kh);
    free(buf);
    uint8_t k[32];
    sc_reduce(kh, k);
    pt base;
    if (!pt_decode(&base, ED_BASE_ENC)) {
        return false;
    }
    uint8_t s[32];
    memcpy(s, sig + 32, 32);
    pt lhs, rhs1, rhs2, rhs;
    pt_scalarmult(&lhs, &base, s);
    pt_scalarmult(&rhs1, &A, k);
    pt_add(&rhs2, &R, &rhs1);
    rhs = rhs2;
    return pt_eq(&lhs, &rhs);
}

void li_hex_encode(const uint8_t *data, size_t len, char *out)
{
    static const char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < len; i++) {
        out[i * 2] = hex[data[i] >> 4];
        out[i * 2 + 1] = hex[data[i] & 15];
    }
    out[len * 2] = '\0';
}

bool li_hex_decode(const char *hex, uint8_t *out, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        int hi = -1;
        int lo = -1;
        char a = hex[i * 2];
        char b = hex[i * 2 + 1];
        if (a >= '0' && a <= '9') hi = a - '0';
        else if (a >= 'a' && a <= 'f') hi = a - 'a' + 10;
        else if (a >= 'A' && a <= 'F') hi = a - 'A' + 10;
        if (b >= '0' && b <= '9') lo = b - '0';
        else if (b >= 'a' && b <= 'f') lo = b - 'a' + 10;
        else if (b >= 'A' && b <= 'F') lo = b - 'A' + 10;
        if (hi < 0 || lo < 0) {
            return false;
        }
        out[i] = (uint8_t)((hi << 4) | lo);
    }
    return true;
}
