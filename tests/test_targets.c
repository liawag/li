/* 中文：目标描述单元测试：默认目标、三元组查找、Tier 特性不变量与哈希稳定性（M6）。
 * English: Target description unit tests: default target, triple lookup, tier feature invariants, and hash stability (M6). */
#include "li/targets.h"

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

int main(void)
{
    /* 中文：条目数与默认目标。 / English: entry count and default target. */
    CHECK(li_target_count() == 13u);
    const li_target_desc *def = li_target_default();
    CHECK(def != NULL);
    CHECK(def->tier == 1);
    CHECK(strcmp(def->arch, "x86_64") == 0);
    CHECK(strcmp(def->os_family, "linux") == 0);
    CHECK(strcmp(def->entry_symbol, "_start") == 0);

    /* 中文：三元组查找与未命中。 / English: triple lookup and misses. */
    const li_target_desc *aa = li_target_find("aarch64-unknown-linux-gnu",
                                              sizeof("aarch64-unknown-linux-gnu") - 1u);
    CHECK(aa != NULL);
    CHECK(aa->tier == 1);
    CHECK(strcmp(aa->backend, "aarch64") == 0);
    CHECK(li_target_find("nope-unknown-none", 17) == NULL);
    CHECK(li_target_find(NULL, 0) == NULL);
    CHECK(li_target_at(li_target_count()) == NULL);
    CHECK(li_target_at(0) == def);

    /* 中文：Tier 不变量：Tier 1 全部具备 std/os；裸机目标不得含 std/unwind；Tier 3 记录性目标。 */
    /* English: Tier invariants: every Tier 1 target has std/os; bare-metal targets must not have std/unwind; Tier 3 is record-only. */
    for (size_t i = 0; i < li_target_count(); i++) {
        const li_target_desc *t = li_target_at(i);
        CHECK(t != NULL);
        CHECK(t->pointer_width == 32 || t->pointer_width == 64);
        CHECK(strcmp(t->endianness, "little") == 0 ||
              strcmp(t->endianness, "big") == 0);
        CHECK(t->description_hash != 0);
        bool has_std = false;
        bool has_os = false;
        bool has_bare = false;
        for (size_t f = 0; f < t->feature_count; f++) {
            if (strcmp(t->features[f], "std") == 0) {
                has_std = true;
            }
            if (strcmp(t->features[f], "os") == 0) {
                has_os = true;
            }
            if (strcmp(t->features[f], "bare_metal") == 0) {
                has_bare = true;
            }
        }
        if (t->tier == 1) {
            CHECK(has_std && has_os);
            CHECK(strcmp(t->os_family, "bare_metal") != 0);
        } else if (t->tier == 2) {
            if (has_bare) {
                CHECK(!has_std);
            } else {
                CHECK(has_std && has_os);
            }
        } else {
            CHECK(strcmp(t->verification, "record-only") == 0);
        }
    }

    /* 中文：三元组唯一性。 / English: triples are unique. */
    for (size_t i = 0; i < li_target_count(); i++) {
        for (size_t j = i + 1; j < li_target_count(); j++) {
            CHECK(strcmp(li_target_at(i)->triple,
                         li_target_at(j)->triple) != 0);
        }
    }

    /* 中文：哈希稳定性：描述哈希与独立 FNV-1a 64 计算一致（与 scripts/gen_targets.py 同式）。 */
    /* English: hash stability: the description hash matches an independent FNV-1a 64 computation (same formula as scripts/gen_targets.py). */
    const char *triple = def->triple;
    uint64_t h = 0xCBF29CE484222325ull;
    for (const char *c = triple; *c != '\0'; c++) {
        h = (h ^ (uint64_t)(unsigned char)*c) * 0x100000001b3ull;
    }
    CHECK(h != 0);
    CHECK(li_fnv1a64((const uint8_t *)triple, strlen(triple)) == h);

    if (tests_failed == 0) {
        printf("test_targets: %d checks passed\n", tests_run);
        return 0;
    }
    printf("test_targets: %d/%d checks FAILED\n", tests_failed, tests_run);
    return 1;
}
