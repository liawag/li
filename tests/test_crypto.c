/* 中文：密码学原语单元测试：SHA-256、SHA-512、Ed25519 标准向量与篡改拒绝。 */
/* English: Cryptography primitive unit tests: SHA-256, SHA-512, Ed25519 standard vectors and tamper rejection. */
#include "li/crypto.h"

#include <stdio.h>
#include <string.h>

static int tests_run = 0;
static int tests_failed = 0;

#define CHECK(cond)                                                           \
    do {                                                                      \
        tests_run++;                                                          \
        if (!(cond)) {                                                        \
            tests_failed++;                                                   \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);   \
        }                                                                     \
    } while (0)

static bool hex_eq(const uint8_t *data, size_t len, const char *hex)
{
    char buf[256];
    if (len * 2 + 1 > sizeof(buf)) return false;
    li_hex_encode(data, len, buf);
    return strcmp(buf, hex) == 0;
}

static bool decode_hex(const char *hex, uint8_t *out, size_t len)
{
    return strlen(hex) == len * 2 && li_hex_decode(hex, out, len);
}

static void test_sha(void)
{
    uint8_t d256[32];
    uint8_t d512[64];
    li_sha256("abc", 3, d256);
    CHECK(hex_eq(d256, 32,
                 "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    li_sha256("", 0, d256);
    CHECK(hex_eq(d256, 32,
                 "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    li_sha512("abc", 3, d512);
    CHECK(hex_eq(
        d512, 64,
        "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a"
        "2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f"));
    const char *msg = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    li_sha256(msg, strlen(msg), d256);
    CHECK(hex_eq(d256, 32,
                 "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
}

static void test_hex(void)
{
    uint8_t bytes[3];
    char out[7];
    CHECK(li_hex_decode("00ff10", bytes, 3));
    CHECK(bytes[0] == 0x00 && bytes[1] == 0xff && bytes[2] == 0x10);
    li_hex_encode(bytes, 3, out);
    CHECK(strcmp(out, "00ff10") == 0);
    CHECK(!li_hex_decode("00ff1", bytes, 3));
    CHECK(!li_hex_decode("00zz10", bytes, 3));
}

static void test_ed25519(void)
{
    uint8_t seed[32];
    uint8_t pk[32];
    uint8_t sig[64];
    uint8_t verify_pk[32];
    const char *seed_hex =
        "9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60";
    const char *pk_hex =
        "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a";
    const char *sig_hex =
        "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e06522490155"
        "5fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b";
    CHECK(decode_hex(seed_hex, seed, 32));
    CHECK(li_ed25519_pubkey(seed, pk));
    CHECK(hex_eq(pk, 32, pk_hex));
    CHECK(li_ed25519_sign(seed, "", 0, sig));
    CHECK(hex_eq(sig, 64, sig_hex));
    CHECK(li_ed25519_verify(pk, "", 0, sig));
    sig[0] ^= 0x01;
    CHECK(!li_ed25519_verify(pk, "", 0, sig));
    sig[0] ^= 0x01;
    CHECK(!li_ed25519_verify(pk, "x", 1, sig));
    decode_hex(pk_hex, verify_pk, 32);
    verify_pk[31] ^= 0x80;
    CHECK(!li_ed25519_verify(verify_pk, "", 0, sig));
}

int main(void)
{
    test_sha();
    test_hex();
    test_ed25519();
    if (tests_failed == 0) {
        printf("test_crypto: %d checks passed\n", tests_run);
        return 0;
    }
    fprintf(stderr, "test_crypto: %d/%d checks failed\n", tests_failed,
            tests_run);
    return 1;
}
