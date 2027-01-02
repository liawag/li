/* 中文：M7 FFI 单元测试：符号修饰、接口描述确定性与哈希校验、边界诊断（LI-FFI-*）。 */
/* English: M7 FFI unit tests: symbol mangling, deterministic interface descriptions and hash checking, boundary diagnostics (LI-FFI-*). */
#include "li/ffi.h"
#include "li/lexer.h"
#include "li/parser.h"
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

typedef struct {
    li_lex_result lex;
    li_arena arena;
    li_parse_result parse;
    bool arena_ready;
} ffi_fixture;

static bool fixture_init(ffi_fixture *f, const char *src)
{
    memset(f, 0, sizeof(*f));
    if (!li_lex(src, strlen(src), &f->lex) || f->lex.diag_count != 0) {
        return false;
    }
    if (!li_arena_init(&f->arena, 4096)) {
        return false;
    }
    f->arena_ready = true;
    if (!li_parse(src, f->lex.tokens, f->lex.token_count, &f->arena,
                  &f->parse) ||
        f->parse.diag_count != 0) {
        return false;
    }
    return true;
}

static void fixture_free(ffi_fixture *f)
{
    li_parse_result_free(&f->parse);
    if (f->arena_ready) {
        li_arena_destroy(&f->arena);
    }
    li_lex_result_free(&f->lex);
}

static bool has_diag(const li_ffi_result *res, const char *code)
{
    for (size_t i = 0; i < res->diag_count; i++) {
        if (strcmp(res->diags[i].code, code) == 0) {
            return true;
        }
    }
    return false;
}

static void test_validate_and_descriptor(void)
{
    const char *src =
        "@entry(main)\n"
        "pub fn main() -> i32 { return add(1, 2); }\n"
        "pub fn add(a: i32, b: i32) -> i32 { return a + b; }\n"
        "@export(abi=\"C\", name=\"c_add\")\n"
        "pub fn add_c(a: i32, b: i32) -> i32 { return a + b; }\n"
        "extern \"C\" {\n"
        "    fn abs(x: i32) -> i32;\n"
        "    @link_name(\"c_add\")\n"
        "    fn call_add(x: i32, y: i32) -> i32;\n"
        "}\n";
    ffi_fixture f;
    CHECK(fixture_init(&f, src));
    if (!f.arena_ready || f.parse.program.fn_count == 0) {
        return;
    }
    const li_target_desc *target = li_target_default();
    li_ffi_result res;
    CHECK(li_ffi_validate(&f.parse.program, target, &res));
    CHECK(res.diag_count == 0);
    li_ffi_result_free(&res);
    CHECK(li_ffi_program_has_ffi(&f.parse.program));

    /* 中文：符号修饰：外部导入/导出用 C 名，内部项用版本化 _LI1_ 前缀且确定性。 */
    /* English: Symbol mangling: imports/exports use C names; internal items use the versioned _LI1_ prefix deterministically. */
    for (size_t i = 0; i < f.parse.program.fn_count; i++) {
        const li_fn *fn = &f.parse.program.fns[i];
        char sym1[128];
        char sym2[128];
        li_ffi_fn_symbol(fn, sym1, sizeof(sym1));
        li_ffi_fn_symbol(fn, sym2, sizeof(sym2));
        CHECK(strcmp(sym1, sym2) == 0);
        if (fn->ffi != NULL && fn->ffi->is_extern) {
            if (fn->ffi->link_name_len != 0) {
                CHECK(strlen(sym1) == fn->ffi->link_name_len &&
                      memcmp(sym1, fn->ffi->link_name,
                             fn->ffi->link_name_len) == 0);
            } else {
                CHECK(strlen(sym1) == fn->len &&
                      memcmp(sym1, fn->name, fn->len) == 0);
            }
        } else if (fn->ffi != NULL && fn->ffi->has_export) {
            CHECK(strcmp(sym1, fn->ffi->export_name) == 0);
        } else if (fn->len == 3 && memcmp(fn->name, "add", 3) == 0) {
            CHECK(strncmp(sym1, "_LI1_", 5) == 0);
            CHECK(strstr(sym1, "_add") != NULL);
            CHECK(strlen(sym1) == 5 + 16 + 1 + 3);
        }
    }

    char entry[128];
    li_ffi_entry_symbol(&f.parse.program.fns[0], entry, sizeof(entry));
    CHECK(strcmp(entry, "main") == 0);

    /* 中文：接口描述字段、确定性、哈希与篡改拒绝。 */
    /* English: Interface description fields, determinism, hash, and tamper rejection. */
    li_buf d1;
    li_buf d2;
    char h1[17];
    char h2[17];
    CHECK(li_ffi_descriptor(&f.parse.program, target, &d1, h1));
    CHECK(li_ffi_descriptor(&f.parse.program, target, &d2, h2));
    CHECK(d1.len == d2.len && memcmp(d1.data, d2.data, d1.len) == 0);
    CHECK(strcmp(h1, h2) == 0);
    CHECK(strlen(h1) == 16);
    CHECK(strstr((const char *)d1.data, "li-ffi-interface 1\n") != NULL);
    CHECK(strstr((const char *)d1.data, "abi-version 1\n") != NULL);
    CHECK(strstr((const char *)d1.data, "export c_add C (i32:4,i32:4)->i32") !=
          NULL);
    CHECK(strstr((const char *)d1.data,
                 "boundary=forbid-unwind link=static") != NULL);
    CHECK(strstr((const char *)d1.data, "import abs C (i32:4)->i32") != NULL);
    CHECK(strstr((const char *)d1.data, "import c_add C ") != NULL);

    li_ffi_result chk;
    CHECK(li_ffi_check_descriptor(&f.parse.program, target,
                                  (const char *)d1.data, &chk));
    CHECK(chk.diag_count == 0);
    li_ffi_result_free(&chk);

    char bad[2048];
    snprintf(bad, sizeof(bad), "%.*s",
             (int)(d1.len < sizeof(bad) - 1 ? d1.len : sizeof(bad) - 1),
             (const char *)d1.data);
    char *hline = strstr(bad, "\nhash ");
    CHECK(hline != NULL);
    if (hline != NULL) {
        memcpy(hline + 6, "0000000000000000", 16);
        CHECK(!li_ffi_check_descriptor(&f.parse.program, target, bad, &chk));
        CHECK(has_diag(&chk, "LI-FFI-0008"));
        li_ffi_result_free(&chk);
    }
    li_buf_free(&d1);
    li_buf_free(&d2);
    fixture_free(&f);
}

static void expect_diag(const char *name, const char *src, const char *code,
                        const char *target_triple, bool use_target)
{
    ffi_fixture f;
    CHECK(fixture_init(&f, src));
    if (!f.arena_ready) {
        fprintf(stderr, "fixture failed for %s\n", name);
        return;
    }
    const li_target_desc *target = li_target_default();
    if (use_target && target_triple != NULL) {
        target = li_target_find(target_triple, strlen(target_triple));
    }
    li_ffi_result res;
    CHECK(li_ffi_validate(&f.parse.program, target, &res));
    if (!has_diag(&res, code)) {
        fprintf(stderr, "FAIL %s: expected %s, got %zu diag(s)\n", name, code,
                res.diag_count);
        tests_failed++;
    }
    tests_run++;
    li_ffi_result_free(&res);
    fixture_free(&f);
}

int main(void)
{
    test_validate_and_descriptor();

    expect_diag("abi_stdcall",
                "@entry(main)\n"
                "pub fn main() -> i32 { return 0; }\n"
                "extern \"stdcall\" { fn foo(x: i32) -> i32; }\n",
                "LI-FFI-0001", NULL, false);
    expect_diag("abi_target",
                "@entry(main)\n"
                "pub fn main() -> i32 { return 0; }\n"
                "extern \"C\" { fn foo(x: i32) -> i32; }\n",
                "LI-FFI-0001", "aarch64-unknown-linux-gnu", true);
    expect_diag("symbol_ascii",
                "@entry(main)\n"
                "pub fn main() -> i32 { return 0; }\n"
                "extern \"C\" { @link_name(\"x-y\") fn foo(x: i32) -> i32; }\n",
                "LI-FFI-0002", NULL, false);
    expect_diag("symbol_dup",
                "@entry(main)\n"
                "pub fn main() -> i32 { return 0; }\n"
                "extern \"C\" {\n"
                "    @link_name(\"dup\") fn a(x: i32) -> i32;\n"
                "    @link_name(\"dup\") fn b(x: i32) -> i32;\n"
                "}\n",
                "LI-FFI-0002", NULL, false);
    expect_diag("unsafe_type",
                "@entry(main)\n"
                "pub fn main() -> i32 { return 0; }\n"
                "extern \"C\" { fn bad(s: str) -> i32; }\n",
                "LI-FFI-0003", NULL, false);
    expect_diag("layout_overflow",
                "@entry(main)\n"
                "pub fn main() -> i32 { return 0; }\n"
                "extern \"C\" { fn big(a: [i32; 4611686018427387904]) -> i32; }\n",
                "LI-FFI-0006", NULL, false);
    expect_diag("dynamic_link",
                "@entry(main)\n"
                "pub fn main() -> i32 { return 0; }\n"
                "@link(kind=\"dynamic\", name=\"libm.so\")\n"
                "extern \"C\" { fn foo(x: i32) -> i32; }\n",
                "LI-FFI-0010", NULL, false);
    expect_diag("unwind_boundary",
                "@entry(main)\n"
                "pub fn main() -> i32 { return 0; }\n"
                "@export(abi=\"C\", name=\"bad_exp\")\n"
                "pub fn exp(x: i32) -> i32 { return 100 / x; }\n",
                "LI-FFI-0020", NULL, false);

    if (tests_failed == 0) {
        printf("test_ffi: %d checks passed\n", tests_run);
        return 0;
    }
    fprintf(stderr, "test_ffi: %d/%d checks failed\n", tests_failed, tests_run);
    return 1;
}
