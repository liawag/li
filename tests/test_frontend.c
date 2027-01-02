/* 中文：前端集成测试：词法→语法→语义、AST/IR 等价性与诊断。 */
/* English: Frontend integration tests: lex -> parse -> sema, AST/IR equivalence, and diagnostics. */
#include "li/base.h"
#include "li/ir.h"
#include "li/lexer.h"
#include "li/parser.h"
#include "li/sema.h"

#include <stdio.h>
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

typedef struct {
    const char *src;
    li_lex_result lex;
    li_arena arena;
    li_parse_result parse;
    li_sema_result sema;
    bool sema_ran;
} fixture;

static size_t run_source(fixture *f, const char *src)
{
    memset(f, 0, sizeof(*f));
    f->src = src;
    if (!li_lex(src, strlen(src), &f->lex)) {
        return (size_t)-1;
    }
    if (f->lex.diag_count != 0) {
        return f->lex.diag_count;
    }
    if (!li_arena_init(&f->arena, 4096)) {
        return (size_t)-1;
    }
    if (!li_parse(src, f->lex.tokens, f->lex.token_count, &f->arena,
                  &f->parse)) {
        return (size_t)-1;
    }
    if (f->parse.diag_count != 0) {
        return f->parse.diag_count;
    }
    if (!li_sema(&f->parse.program, &f->sema)) {
        return (size_t)-1;
    }
    f->sema_ran = true;
    return f->sema.diag_count;
}

static void fixture_free(fixture *f)
{
    if (f->sema_ran) {
        li_sema_result_free(&f->sema);
    }
    li_parse_result_free(&f->parse);
    if (f->arena.head != NULL) {
        li_arena_destroy(&f->arena);
    }
    li_lex_result_free(&f->lex);
}

static bool fixture_has_code(const fixture *f, const char *code)
{
    for (size_t i = 0; i < f->lex.diag_count; i++) {
        if (strcmp(f->lex.diags[i].code, code) == 0) {
            return true;
        }
    }
    for (size_t i = 0; i < f->parse.diag_count; i++) {
        if (strcmp(f->parse.diags[i].code, code) == 0) {
            return true;
        }
    }
    if (f->sema_ran) {
        for (size_t i = 0; i < f->sema.diag_count; i++) {
            if (strcmp(f->sema.diags[i].code, code) == 0) {
                return true;
            }
        }
    }
    return false;
}

static const char *SRC_EN =
    "@entry(main)\n"
    "pub fn main() -> i32 {\n"
    "    let mut i: i32 = 0;\n"
    "    loop {\n"
    "        i = i + 1;\n"
    "        if i == 3 { break; }\n"
    "    }\n"
    "    while i > 0 {\n"
    "        i = i - 1;\n"
    "        if i == 1 { continue; }\n"
    "    }\n"
    "    if i == 0 { return add(20, 22); } else if i == 1 { return 1; } else { return 2; }\n"
    "}\n"
    "priv fn add(a: i32, b: i32) -> i32 { return a + b; }\n";

static const char *SRC_ZH =
    "@entry(main)\n"
    "公开 函 main() -> i32 {\n"
    "    令 可变 i: i32 = 0;\n"
    "    循环 {\n"
    "        i = i + 1;\n"
    "        若 i == 3 { 跳出; }\n"
    "    }\n"
    "    当 i > 0 {\n"
    "        i = i - 1;\n"
    "        若 i == 1 { 继续; }\n"
    "    }\n"
    "    若 i == 0 { 返回 add(20, 22); } 否则 若 i == 1 { 返回 1; } 否则 { 返回 2; }\n"
    "}\n"
    "私有 函 add(a: i32, b: i32) -> i32 { 返回 a + b; }\n";

static const char *SRC_MIXED =
    "@entry(main)\n"
    "pub fn main() -> i32 {\n"
    "    令 mut i: i32 = 0;\n"
    "    循环 {\n"
    "        i = i + 1;\n"
    "        若 i == 3 { 跳出; }\n"
    "    }\n"
    "    while i > 0 {\n"
    "        i = i - 1;\n"
    "        if i == 1 { 继续; }\n"
    "    }\n"
    "    if i == 0 { return add(20, 22); } else 若 i == 1 { return 1; } else { 返回 2; }\n"
    "}\n"
    "priv 函 add(a: i32, b: i32) -> i32 { return a + b; }\n";

static void test_ast_ir_equivalence(void)
{
    tests_run++;
    fixture en;
    fixture zh;
    fixture mx;
    CHECK(run_source(&en, SRC_EN) == 0);
    CHECK(run_source(&zh, SRC_ZH) == 0);
    CHECK(run_source(&mx, SRC_MIXED) == 0);

    li_buf ast_en;
    li_buf ast_zh;
    li_buf ast_mx;
    li_buf_init(&ast_en);
    li_buf_init(&ast_zh);
    li_buf_init(&ast_mx);
    CHECK(li_ast_dump(&en.parse.program, &ast_en));
    CHECK(li_ast_dump(&zh.parse.program, &ast_zh));
    CHECK(li_ast_dump(&mx.parse.program, &ast_mx));
    CHECK(ast_en.len == ast_zh.len);
    CHECK(memcmp(ast_en.data, ast_zh.data, ast_en.len) == 0);
    CHECK(ast_en.len == ast_mx.len);
    CHECK(memcmp(ast_en.data, ast_mx.data, ast_en.len) == 0);
    CHECK(strstr((const char *)ast_en.data, "loop {") != NULL);
    CHECK(strstr((const char *)ast_en.data, "else {") != NULL);

    li_ir_module ir_en;
    li_ir_module ir_zh;
    li_ir_module ir_mx;
    CHECK(li_ir_lower(&en.parse.program, en.sema.entry_fn, &en.arena, &ir_en));
    CHECK(li_ir_lower(&zh.parse.program, zh.sema.entry_fn, &zh.arena, &ir_zh));
    CHECK(li_ir_lower(&mx.parse.program, mx.sema.entry_fn, &mx.arena, &ir_mx));
    li_buf dump_en;
    li_buf dump_zh;
    li_buf dump_mx;
    li_buf_init(&dump_en);
    li_buf_init(&dump_zh);
    li_buf_init(&dump_mx);
    CHECK(li_ir_dump(&ir_en, &dump_en));
    CHECK(li_ir_dump(&ir_zh, &dump_zh));
    CHECK(li_ir_dump(&ir_mx, &dump_mx));
    CHECK(dump_en.len == dump_zh.len);
    CHECK(memcmp(dump_en.data, dump_zh.data, dump_en.len) == 0);
    CHECK(dump_en.len == dump_mx.len);
    CHECK(memcmp(dump_en.data, dump_mx.data, dump_en.len) == 0);
    CHECK(strstr((const char *)dump_en.data, "jump_if_false") != NULL);
    CHECK(strstr((const char *)dump_en.data, "call add(") != NULL);

    li_buf_free(&ast_en);
    li_buf_free(&ast_zh);
    li_buf_free(&ast_mx);
    li_buf_free(&dump_en);
    li_buf_free(&dump_zh);
    li_buf_free(&dump_mx);
    fixture_free(&en);
    fixture_free(&zh);
    fixture_free(&mx);
}

static void test_diagnostics(void)
{
    tests_run++;
    fixture f;
    const char *src = "@entry(main)\npub fn main() -> i32 {\n    break;\n    return 0;\n}\n";
    CHECK(run_source(&f, src) > 0);
    CHECK(fixture_has_code(&f, "LI-TYPE-0006"));
    fixture_free(&f);

    tests_run++;
    const char *dup =
        "@entry(main)\npub fn main() -> i32 { return 0; }\npub fn main() -> i32 { return 1; }\n";
    CHECK(run_source(&f, dup) > 0);
    CHECK(fixture_has_code(&f, "LI-NAME-0004"));
    fixture_free(&f);

    tests_run++;
    const char *missing =
        "@entry(main)\npub fn main() -> i32 { return 0; }\npriv fn f() -> i32 { }\n";
    CHECK(run_source(&f, missing) > 0);
    CHECK(fixture_has_code(&f, "LI-TYPE-0003"));
    fixture_free(&f);

    tests_run++;
    const char *unsafe_const =
        "@entry(main)\npub const fn main() -> i32 { return 0; }\npriv unsafe fn helper() -> i32 { return 1; }\n";
    CHECK(run_source(&f, unsafe_const) == 0);
    CHECK(f.sema_ran && f.sema.entry_fn == 0);
    fixture_free(&f);

    tests_run++;
    const char *m2_pos =
        "@entry(main)\npub fn main() -> i32 {\n"
        "    let x: f64 = 1.5;\n"
        "    let c: char = 'a';\n"
        "    let t: (i32, bool) = (1, true);\n"
        "    let a: [i32; 3] = [1, 2, 3];\n"
        "    let y: i32 = a[0];\n"
        "    let z: i32 = t.0;\n"
        "    return y + z;\n}\n";
    CHECK(run_source(&f, m2_pos) == 0);
    fixture_free(&f);

    tests_run++;
    const char *m2_gen =
        "@entry(main)\npub fn main() -> i32 { return id(42); }\n"
        "priv fn id<T>(v: T) -> T { return v; }\n";
    CHECK(run_source(&f, m2_gen) == 0);
    fixture_free(&f);

    tests_run++;
    const char *m2_range =
        "@entry(main)\npub fn main() -> i32 {\n    let x: u8 = 300;\n    return 0;\n}\n";
    CHECK(run_source(&f, m2_range) > 0);
    CHECK(fixture_has_code(&f, "LI-TYPE-0010"));
    fixture_free(&f);

    tests_run++;
    const char *m2_cross =
        "@entry(main)\npub fn main() -> i32 {\n    let g: Gc<i32> = make();\n    let r: Rc<i32> = g;\n    return 0;\n}\n"
        "priv fn make() -> Gc<i32> { return 0; }\n";
    CHECK(run_source(&f, m2_cross) > 0);
    CHECK(fixture_has_code(&f, "LI-TYPE-0072"));
    fixture_free(&f);
}

int main(void)
{
    test_ast_ir_equivalence();
    test_diagnostics();
    printf("%d tests, %d failed\n", tests_run, tests_failed);
    return tests_failed == 0 ? 0 : 1;
}
