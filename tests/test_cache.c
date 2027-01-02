/* 中文：增量编译缓存单元测试：哈希确定性、保存/加载往返、按名+IR哈希查找、
 *      损坏文件拒绝与整图快速路径字段。
 * English: Unit tests for the incremental-compile cache: hash determinism,
 *      save/load round-trip, lookup by name plus IR hash, corrupt-file
 *      rejection, and whole-image fast-path fields. */
#include "li/cache.h"
#include "li/object.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int tests_run = 0;
static int tests_failed = 0;

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
            tests_failed++;                                                    \
        }                                                                      \
    } while (0)

static void test_fnv1a64_known_vectors(void)
{
    tests_run++;
    /* 中文：FNV-1a 64 标准测试向量（空串与 "a"）。 */
    /* English: standard FNV-1a 64 test vectors (empty string and "a"). */
    CHECK(li_fnv1a64(NULL, 0) == (uint64_t)0xcbf29ce484222325ULL);
    CHECK(li_fnv1a64((const uint8_t *)"a", 1) ==
          (uint64_t)0xaf63dc4c8601ec8cULL);
    /* 中文：确定性：同输入同输出。 */
    /* English: determinism: same input yields the same output. */
    CHECK(li_fnv1a64((const uint8_t *)"li", 2) ==
          li_fnv1a64((const uint8_t *)"li", 2));
}

static void make_test_ir(li_ir_function *fn, li_ir_insn *insns, int *args,
                         const char *name)
{
    insns[0].callee = NULL;
    insns[0].args = NULL;
    insns[0].dst = 0;
    insns[0].src1 = -1;
    insns[0].src2 = -1;
    insns[0].imm = 42;
    insns[0].callee_len = 0;
    insns[0].arg_count = 0;
    insns[0].op = LI_IR_CONST;
    insns[0].reserved = 0;
    args[0] = 0;
    insns[1].callee = name;
    insns[1].args = args;
    insns[1].dst = -1;
    insns[1].src1 = 0;
    insns[1].src2 = -1;
    insns[1].imm = 0;
    insns[1].callee_len = strlen(name);
    insns[1].arg_count = 1;
    insns[1].op = LI_IR_RETURN;
    insns[1].reserved = 0;
    fn->name = name;
    fn->name_len = strlen(name);
    fn->return_type = NULL;
    fn->insns = insns;
    fn->insn_count = 2;
    fn->temp_count = 1;
    fn->label_count = 0;
}

static void test_hash_ir_function_changes_with_body(void)
{
    tests_run++;
    li_ir_insn insns[2];
    int args[1];
    li_ir_function fn;
    make_test_ir(&fn, insns, args, "f");
    uint64_t h1 = li_hash_ir_function(&fn);
    CHECK(h1 != 0);
    CHECK(h1 == li_hash_ir_function(&fn));
    /* 中文：常量值变化必须改变哈希（增量命中键的正确性）。 */
    /* English: a changed constant must change the hash (correctness of the incremental hit key). */
    insns[0].imm = 43;
    CHECK(li_hash_ir_function(&fn) != h1);
    insns[0].imm = 42;
    /* 中文：被调名变化必须改变哈希。 */
    /* English: a changed callee name must change the hash. */
    insns[1].callee = "g";
    insns[1].callee_len = 1;
    CHECK(li_hash_ir_function(&fn) != h1);
}

static void test_save_load_roundtrip(void)
{
    tests_run++;
    const char *path = "/tmp/li-test-cache.liinc";
    remove(path);

    li_ir_insn insns[2];
    int args[1];
    li_ir_function fn;
    make_test_ir(&fn, insns, args, "myfn");

    li_ir_module module;
    memset(&module, 0, sizeof(module));
    module.entry_fn = 0;
    module.fn_count = 1;
    module.fns = &fn;

    li_object obj;
    li_object_init(&obj, LI_OBJ_ARCH_X86_64);
    CHECK(li_object_add_symbol(&obj, "myfn", 4, LI_OBJ_BIND_GLOBAL,
                               LI_OBJ_SEC_TEXT, 0) == 0);
    const uint8_t code[] = {0xB8, 0x2A, 0x00, 0x00, 0x00, 0xC3};
    CHECK(li_object_append_text(&obj, code, sizeof(code)));
    CHECK(li_object_add_reloc(&obj, 1, 0, LI_RELOC_X86_64_PC32, -4) >= 0);

    const uint8_t image[] = {0x7F, 'E', 'L', 'F', 1, 2, 3};
    uint64_t ir_hash = li_hash_ir_function(&fn);
    CHECK(li_cache_save(path, (uint64_t)0x1234, (uint64_t)0x5678, image,
                        sizeof(image), &module, &obj));
    li_object_free(&obj);

    li_cache cache;
    CHECK(li_cache_load(path, &cache));
    CHECK(cache.source_hash == (uint64_t)0x1234);
    CHECK(cache.options_hash == (uint64_t)0x5678);
    CHECK(cache.image_len == sizeof(image));
    CHECK(memcmp(cache.image, image, sizeof(image)) == 0);
    CHECK(cache.entry_count == 1);

    li_object decoded;
    CHECK(li_cache_find(&cache, "myfn", 4, ir_hash, &decoded));
    CHECK(decoded.text.len == sizeof(code));
    CHECK(memcmp(decoded.text.data, code, sizeof(code)) == 0);
    CHECK(decoded.symbol_count == 1);
    CHECK(decoded.reloc_count == 1);
    li_object_free(&decoded);

    /* 中文：IR 哈希不匹配必须未命中。 */
    /* English: an IR-hash mismatch must be a miss. */
    CHECK(!li_cache_find(&cache, "myfn", 4, ir_hash + 1, &decoded));
    /* 中文：函数名不匹配必须未命中。 */
    /* English: a name mismatch must be a miss. */
    CHECK(!li_cache_find(&cache, "other", 5, ir_hash, &decoded));
    li_cache_free(&cache);
    remove(path);
}

static void test_corrupt_files_rejected(void)
{
    tests_run++;
    const char *path = "/tmp/li-test-cache-bad.liinc";
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    fputs("NOT A CACHE FILE AT ALL........", f);
    fclose(f);
    li_cache cache;
    CHECK(!li_cache_load(path, &cache));
    remove(path);

    /* 中文：截断文件必须被拒绝。 */
    /* English: a truncated file must be rejected. */
    f = fopen(path, "wb");
    CHECK(f != NULL);
    fwrite("LIINC", 1, 5, f);
    fclose(f);
    CHECK(!li_cache_load(path, &cache));
    remove(path);

    /* 中文：缺席文件返回 false 而不是崩溃。 */
    /* English: a missing file returns false instead of crashing. */
    CHECK(!li_cache_load("/tmp/li-no-such-cache.liinc", &cache));
}

static void test_save_without_objects_image_only(void)
{
    tests_run++;
    const char *path = "/tmp/li-test-cache-img.liinc";
    remove(path);
    const uint8_t image[] = {1, 2, 3, 4};
    CHECK(li_cache_save(path, 7, 9, image, sizeof(image), NULL, NULL));
    li_cache cache;
    CHECK(li_cache_load(path, &cache));
    CHECK(cache.entry_count == 0);
    CHECK(cache.image_len == sizeof(image));
    CHECK(cache.source_hash == 7);
    CHECK(cache.options_hash == 9);
    li_cache_free(&cache);
    remove(path);
}

int main(void)
{
    test_fnv1a64_known_vectors();
    test_hash_ir_function_changes_with_body();
    test_save_load_roundtrip();
    test_corrupt_files_rejected();
    test_save_without_objects_image_only();
    fprintf(stderr, "%d/%d passed\n", tests_run - tests_failed, tests_run);
    return tests_failed == 0 ? 0 : 1;
}
