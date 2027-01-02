/* 中文：开发期 IR 解释器单元测试（语义、控制流、陷阱与不支持边界）。 */
/* English: Unit tests for the development-time IR interpreter (semantics, control flow, traps, and unsupported boundaries). */
#include "li/base.h"
#include "li/interp.h"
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
    bool arena_ready;
    bool sema_ran;
} fixture;

static bool fixture_init(fixture *f, const char *src)
{
    memset(f, 0, sizeof(*f));
    f->src = src;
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
    if (!li_sema(&f->parse.program, &f->sema)) {
        return false;
    }
    f->sema_ran = true;
    return f->sema.diag_count == 0;
}

static void fixture_free(fixture *f)
{
    if (f->sema_ran) {
        li_sema_result_free(&f->sema);
    }
    li_parse_result_free(&f->parse);
    if (f->arena_ready) {
        li_arena_destroy(&f->arena);
    }
    li_lex_result_free(&f->lex);
}

static bool eval_source(const char *src, li_interp_result *result,
                        bool *lowered_unsupported)
{
    fixture f;
    bool ok = false;
    *lowered_unsupported = false;
    memset(result, 0, sizeof(*result));
    if (!fixture_init(&f, src)) {
        fixture_free(&f);
        return false;
    }
    li_ir_module module;
    if (!li_ir_lower(&f.parse.program, f.sema.entry_fn, &f.arena, &module)) {
        fixture_free(&f);
        return false;
    }
    if (module.unsupported) {
        *lowered_unsupported = true;
        bool supported = li_ir_interp(&f.parse.program, &module, result);
        ok = !supported && result->status == LI_INTERP_UNSUPPORTED;
        fixture_free(&f);
        return ok;
    }
    ok = li_ir_interp(&f.parse.program, &module, result);
    fixture_free(&f);
    return ok;
}

static void test_basic_programs(void)
{
    tests_run++;
    li_interp_result r;
    bool unsupported = false;
    CHECK(eval_source("@entry(main)\n"
                      "pub fn main() -> i32 { return 42; }\n",
                      &r, &unsupported));
    CHECK(!unsupported && r.status == LI_INTERP_OK && r.value == 42);

    tests_run++;
    const char *control =
        "@entry(main)\n"
        "pub fn main() -> i32 {\n"
        "    let mut i: i32 = 0;\n"
        "    let mut sum: i32 = 0;\n"
        "    while i < 10 {\n"
        "        i = i + 1;\n"
        "        if i % 2 == 0 { continue; }\n"
        "        if i > 7 { break; }\n"
        "        sum = sum + i;\n"
        "    }\n"
        "    return sum + fact(4);\n"
        "}\n"
        "priv fn fact(n: i32) -> i32 {\n"
        "    if n <= 1 { return 1; }\n"
        "    return n * fact(n - 1);\n"
        "}\n";
    CHECK(eval_source(control, &r, &unsupported));
    CHECK(!unsupported && r.status == LI_INTERP_OK && r.value == 40);

    tests_run++;
    const char *neg =
        "@entry(main)\n"
        "pub fn main() -> i32 {\n"
        "    let a: i32 = -7 / 2;\n"
        "    let b: i32 = -7 % 2;\n"
        "    if a == -3 && b == -1 { return 42; }\n"
        "    return 1;\n"
        "}\n";
    CHECK(eval_source(neg, &r, &unsupported));
    CHECK(!unsupported && r.status == LI_INTERP_OK && r.value == 42);
}

static void test_short_circuit(void)
{
    tests_run++;
    const char *src =
        "@entry(main)\n"
        "pub fn main() -> i32 {\n"
        "    if false && (1 / 0 == 0) { return 1; }\n"
        "    if true || (1 / 0 == 0) { return 42; }\n"
        "    return 0;\n"
        "}\n";
    li_interp_result r;
    bool unsupported = false;
    CHECK(eval_source(src, &r, &unsupported));
    CHECK(!unsupported && r.status == LI_INTERP_OK && r.value == 42);
}

static void test_traps(void)
{
    tests_run++;
    li_interp_result r;
    bool unsupported = false;
    const char *overflow =
        "@entry(main)\n"
        "pub fn main() -> i32 {\n"
        "    let x: i32 = 2147483647;\n"
        "    return x + 1;\n"
        "}\n";
    CHECK(!eval_source(overflow, &r, &unsupported));
    CHECK(!unsupported && r.status == LI_INTERP_TRAP);
    CHECK(strcmp(r.trap_code, "LI-PANIC-0001") == 0);

    tests_run++;
    const char *divzero =
        "@entry(main)\n"
        "pub fn main() -> i32 {\n"
        "    let d: i32 = 0;\n"
        "    return 10 / d;\n"
        "}\n";
    CHECK(!eval_source(divzero, &r, &unsupported));
    CHECK(!unsupported && r.status == LI_INTERP_TRAP);
    CHECK(strcmp(r.trap_code, "LI-PANIC-0002") == 0);

    tests_run++;
    const char *recurse =
        "@entry(main)\n"
        "pub fn main() -> i32 { return recurse(); }\n"
        "priv fn recurse() -> i32 { return recurse(); }\n";
    CHECK(!eval_source(recurse, &r, &unsupported));
    CHECK(!unsupported && r.status == LI_INTERP_LIMIT);
}

static void test_unsupported(void)
{
    tests_run++;
    li_interp_result r;
    bool unsupported = false;
    const char *float_src =
        "@entry(main)\n"
        "pub fn main() -> i32 {\n"
        "    let x: f64 = 1.5;\n"
        "    let y: f64 = x * 2.0 + 0.25;\n"
        "    if y == 3.25 { return 42; }\n"
        "    return 0;\n"
        "}\n";
    CHECK(eval_source(float_src, &r, &unsupported));
    CHECK(!unsupported && r.status == LI_INTERP_OK && r.value == 42);

    tests_run++;
    const char *generic_src =
        "@entry(main)\n"
        "pub fn main() -> i32 { return id(42); }\n"
        "priv fn id<T>(v: T) -> T { return v; }\n";
    CHECK(eval_source(generic_src, &r, &unsupported));
    CHECK(unsupported);
}

int main(void)
{
    test_basic_programs();
    test_short_circuit();
    test_traps();
    test_unsupported();
    printf("%d tests, %d failed\n", tests_run, tests_failed);
    return tests_failed == 0 ? 0 : 1;
}
