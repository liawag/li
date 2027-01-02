/* 中文：M5 函数内联遍单元测试（语义等价、递归排除、多调用点、预算、确定性与非法输入）。 */
/* English: Unit tests for the M5 function-inlining pass (semantic equivalence, recursion exclusion, multiple call sites, budget, determinism, and invalid input). */
#include "li/base.h"
#include "li/inline.h"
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

typedef struct {
    li_interp_result before;
    li_interp_result after;
    bool before_return;
    bool after_return;
    li_inline_stats stats;
} inline_eval;

static bool eval_inline(const char *src, const li_inline_options *opts,
                        inline_eval *out)
{
    memset(out, 0, sizeof(*out));
    fixture f;
    if (!fixture_init(&f, src)) {
        fixture_free(&f);
        return false;
    }
    li_ir_module module;
    if (!li_ir_lower(&f.parse.program, f.sema.entry_fn, &f.arena,
                     &module)) {
        fixture_free(&f);
        return false;
    }
    out->before_return =
        li_ir_interp(&f.parse.program, &module, &out->before);
    li_ir_module optimized;
    if (!li_inline_module(&f.parse.program, &module, &f.arena, opts,
                          &optimized, &out->stats)) {
        fixture_free(&f);
        return false;
    }
    out->after_return =
        li_ir_interp(&f.parse.program, &optimized, &out->after);
    fixture_free(&f);
    return true;
}

static bool same_outcome(const inline_eval *e)
{
    return e->before_return == e->after_return &&
           e->before.status == e->after.status &&
           e->before.value == e->after.value &&
           strcmp(e->before.trap_code, e->after.trap_code) == 0;
}

static bool ok_value(const inline_eval *e, int64_t expected)
{
    return same_outcome(e) && e->after.status == LI_INTERP_OK &&
           e->after.value == expected;
}

static bool inline_dump_for(const char *src, const li_inline_options *opts,
                            li_buf *dump, li_inline_stats *stats)
{
    fixture f;
    if (!fixture_init(&f, src)) {
        fixture_free(&f);
        return false;
    }
    li_ir_module module;
    bool ok = li_ir_lower(&f.parse.program, f.sema.entry_fn, &f.arena,
                          &module);
    li_ir_module optimized;
    if (ok) {
        ok = li_inline_module(&f.parse.program, &module, &f.arena, opts,
                              &optimized, stats);
    }
    if (ok) {
        ok = li_ir_dump(&optimized, dump);
    }
    fixture_free(&f);
    return ok;
}

static bool stats_equal(const li_inline_stats *a,
                        const li_inline_stats *b)
{
    return a->call_sites_seen == b->call_sites_seen &&
           a->call_sites_inlined == b->call_sites_inlined &&
           a->call_sites_skipped_recursive ==
               b->call_sites_skipped_recursive &&
           a->call_sites_skipped_heuristic ==
               b->call_sites_skipped_heuristic &&
           a->call_sites_skipped_budget ==
               b->call_sites_skipped_budget &&
           a->insns_before == b->insns_before &&
           a->insns_after == b->insns_after &&
           a->local_slots_added == b->local_slots_added &&
           a->functions_changed == b->functions_changed &&
           a->budget_exhausted == b->budget_exhausted;
}

static void test_simple_inlining(void)
{
    tests_run++;
    inline_eval r;
    const char *src =
        "@entry(main)\n"
        "pub fn main() -> i32 {\n"
        "    let a: i32 = 20;\n"
        "    return add(a, 22);\n"
        "}\n"
        "priv fn add(x: i32, y: i32) -> i32 {\n"
        "    let s: i32 = x + y;\n"
        "    return s;\n"
        "}\n";
    CHECK(eval_inline(src, NULL, &r));
    CHECK(ok_value(&r, 42));
    CHECK(r.stats.call_sites_seen == 1);
    CHECK(r.stats.call_sites_inlined == 1);
    CHECK(r.stats.call_sites_skipped_recursive == 0);
    CHECK(r.stats.call_sites_skipped_heuristic == 0);
    CHECK(r.stats.call_sites_skipped_budget == 0);
    CHECK(r.stats.functions_changed == 1);
    CHECK(!r.stats.budget_exhausted);
    CHECK(r.stats.local_slots_added > 0);
}

static void test_unit_fallthrough(void)
{
    tests_run++;
    inline_eval r;
    const char *src =
        "@entry(main)\n"
        "pub fn main() -> i32 {\n"
        "    touch(5);\n"
        "    return 42;\n"
        "}\n"
        "priv fn touch(x: i32) -> () {\n"
        "    let y: i32 = x + 1;\n"
        "}\n";
    CHECK(eval_inline(src, NULL, &r));
    CHECK(ok_value(&r, 42));
    CHECK(r.stats.call_sites_inlined == 1);
}

static void test_multiple_returns(void)
{
    tests_run++;
    inline_eval r;
    const char *src =
        "@entry(main)\n"
        "pub fn main() -> i32 {\n"
        "    return classify(5) + classify(-5) + classify(0);\n"
        "}\n"
        "priv fn classify(x: i32) -> i32 {\n"
        "    if x > 0 { return 10; }\n"
        "    if x < 0 { return 20; }\n"
        "    return 30;\n"
        "}\n";
    CHECK(eval_inline(src, NULL, &r));
    CHECK(ok_value(&r, 60));
    CHECK(r.stats.call_sites_inlined == 3);
}

static void test_recursion_excluded(void)
{
    tests_run++;
    inline_eval r;
    const char *fact_src =
        "@entry(main)\n"
        "pub fn main() -> i32 { return fact(4); }\n"
        "priv fn fact(n: i32) -> i32 {\n"
        "    if n <= 1 { return 1; }\n"
        "    return n * fact(n - 1);\n"
        "}\n";
    CHECK(eval_inline(fact_src, NULL, &r));
    CHECK(ok_value(&r, 24));
    CHECK(r.stats.call_sites_inlined == 0);
    CHECK(r.stats.call_sites_skipped_recursive >= 2);

    tests_run++;
    const char *mutual_src =
        "@entry(main)\n"
        "pub fn main() -> i32 { return even(6); }\n"
        "priv fn even(n: i32) -> i32 {\n"
        "    if n == 0 { return 1; }\n"
        "    return odd(n - 1);\n"
        "}\n"
        "priv fn odd(n: i32) -> i32 {\n"
        "    if n == 0 { return 0; }\n"
        "    return even(n - 1);\n"
        "}\n";
    CHECK(eval_inline(mutual_src, NULL, &r));
    CHECK(ok_value(&r, 1));
    CHECK(r.stats.call_sites_inlined == 0);
    CHECK(r.stats.call_sites_skipped_recursive >= 3);
}

static void test_multiple_call_sites(void)
{
    tests_run++;
    inline_eval r;
    const char *src =
        "@entry(main)\n"
        "pub fn main() -> i32 {\n"
        "    return mix(mix(1, 2), mix(3, 4));\n"
        "}\n"
        "priv fn mix(a: i32, b: i32) -> i32 {\n"
        "    let mut acc: i32 = a;\n"
        "    acc = acc + b;\n"
        "    return acc * 2 - a;\n"
        "}\n";
    CHECK(eval_inline(src, NULL, &r));
    CHECK(ok_value(&r, 27));
    CHECK(r.stats.call_sites_seen == 3);
    CHECK(r.stats.call_sites_inlined == 3);
    CHECK(r.stats.functions_changed == 1);
}

static void test_budget(void)
{
    tests_run++;
    const char *src =
        "@entry(main)\n"
        "pub fn main() -> i32 {\n"
        "    return mix(mix(1, 2), mix(3, 4));\n"
        "}\n"
        "priv fn mix(a: i32, b: i32) -> i32 {\n"
        "    let mut acc: i32 = a;\n"
        "    acc = acc + b;\n"
        "    return acc * 2 - a;\n"
        "}\n";
    li_inline_options opts;
    li_inline_options_default(&opts);
    CHECK(opts.max_callee_insns == LI_INLINE_DEFAULT_MAX_CALLEE_INSNS);
    CHECK(opts.max_callee_locals == LI_INLINE_DEFAULT_MAX_CALLEE_LOCALS);
    CHECK(opts.max_inlined_call_sites ==
          LI_INLINE_DEFAULT_MAX_INLINED_CALL_SITES);
    CHECK(opts.max_added_insns == LI_INLINE_DEFAULT_MAX_ADDED_INSNS);
    CHECK(opts.max_added_local_slots ==
          LI_INLINE_DEFAULT_MAX_ADDED_LOCAL_SLOTS);

    inline_eval r;
    opts.max_inlined_call_sites = 1;
    CHECK(eval_inline(src, &opts, &r));
    CHECK(ok_value(&r, 27));
    CHECK(r.stats.call_sites_seen == 3);
    CHECK(r.stats.call_sites_inlined == 1);
    CHECK(r.stats.call_sites_skipped_budget == 2);
    CHECK(r.stats.budget_exhausted);

    tests_run++;
    li_inline_options_default(&opts);
    opts.max_added_insns = 0;
    CHECK(eval_inline(src, &opts, &r));
    CHECK(ok_value(&r, 27));
    CHECK(r.stats.call_sites_inlined == 0);
    CHECK(r.stats.call_sites_skipped_budget >= 1);
    CHECK(r.stats.budget_exhausted);

    tests_run++;
    li_inline_options_default(&opts);
    opts.max_added_local_slots = 0;
    CHECK(eval_inline(src, &opts, &r));
    CHECK(ok_value(&r, 27));
    CHECK(r.stats.call_sites_inlined == 0);
    CHECK(r.stats.call_sites_skipped_budget >= 1);
    CHECK(r.stats.budget_exhausted);
}

static void test_determinism(void)
{
    tests_run++;
    const char *src =
        "@entry(main)\n"
        "pub fn main() -> i32 {\n"
        "    return classify(5) + classify(-5) + classify(0);\n"
        "}\n"
        "priv fn classify(x: i32) -> i32 {\n"
        "    if x > 0 { return 10; }\n"
        "    if x < 0 { return 20; }\n"
        "    return 30;\n"
        "}\n";
    li_buf d1;
    li_buf d2;
    li_buf_init(&d1);
    li_buf_init(&d2);
    li_inline_stats s1;
    li_inline_stats s2;
    memset(&s1, 0, sizeof(s1));
    memset(&s2, 0, sizeof(s2));
    CHECK(inline_dump_for(src, NULL, &d1, &s1));
    CHECK(inline_dump_for(src, NULL, &d2, &s2));
    CHECK(d1.len == d2.len);
    CHECK(d1.len != 0);
    CHECK(d1.len == d2.len &&
          (d1.len == 0 || memcmp(d1.data, d2.data, d1.len) == 0));
    CHECK(stats_equal(&s1, &s2));
    li_buf_free(&d1);
    li_buf_free(&d2);
}

static void test_non_inlineable_fallback(void)
{
    tests_run++;
    const char *src =
        "@entry(main)\n"
        "pub fn main() -> i32 { return add(20, 22); }\n"
        "priv fn add(a: i32, b: i32) -> i32 { return a + b; }\n";
    li_inline_options opts;
    li_inline_options_default(&opts);
    opts.max_callee_insns = 1;
    inline_eval r;
    CHECK(eval_inline(src, &opts, &r));
    CHECK(ok_value(&r, 42));
    CHECK(r.stats.call_sites_seen == 1);
    CHECK(r.stats.call_sites_inlined == 0);
    CHECK(r.stats.call_sites_skipped_heuristic == 1);
    CHECK(r.stats.call_sites_skipped_budget == 0);
    CHECK(!r.stats.budget_exhausted);

    tests_run++;
    li_inline_options_default(&opts);
    opts.max_callee_locals = 0;
    CHECK(eval_inline(src, &opts, &r));
    CHECK(ok_value(&r, 42));
    CHECK(r.stats.call_sites_inlined == 0);
    CHECK(r.stats.call_sites_skipped_heuristic == 1);
}

static void test_invalid_input(void)
{
    tests_run++;
    const char *src =
        "@entry(main)\n"
        "pub fn main() -> i32 { return helper(1, 2); }\n"
        "priv fn helper(a: i32, b: i32) -> i32 { return a + b; }\n";
    fixture f;
    CHECK(fixture_init(&f, src));
    li_ir_module module;
    CHECK(li_ir_lower(&f.parse.program, f.sema.entry_fn, &f.arena,
                      &module));
    li_inline_options opts;
    li_inline_options_default(&opts);
    li_inline_stats stats;
    li_ir_module out;
    memset(&stats, 0, sizeof(stats));
    memset(&out, 0, sizeof(out));

    int local0 = f.parse.program.fns[0].local_count;
    int local1 = f.parse.program.fns[1].local_count;

    CHECK(!li_inline_module(NULL, &module, &f.arena, &opts, &out,
                            &stats));
    CHECK(out.fn_count == 0 && stats.call_sites_inlined == 0);
    CHECK(!li_inline_module(&f.parse.program, NULL, &f.arena, &opts,
                            &out, &stats));
    CHECK(!li_inline_module(&f.parse.program, &module, NULL, &opts, &out,
                            &stats));
    CHECK(!li_inline_module(&f.parse.program, &module, &f.arena, &opts,
                            NULL, &stats));

    module.unsupported = true;
    li_buf unsupported_before;
    li_buf unsupported_after;
    li_buf_init(&unsupported_before);
    li_buf_init(&unsupported_after);
    CHECK(li_ir_dump(&module, &unsupported_before));
    CHECK(!li_inline_module(&f.parse.program, &module, &f.arena, &opts,
                            &out, &stats));
    CHECK(out.fn_count == 0);
    CHECK(f.parse.program.fns[0].local_count == local0);
    CHECK(f.parse.program.fns[1].local_count == local1);
    CHECK(li_ir_dump(&module, &unsupported_after));
    CHECK(unsupported_before.len == unsupported_after.len &&
          (unsupported_before.len == 0 ||
           memcmp(unsupported_before.data, unsupported_after.data,
                  unsupported_before.len) == 0));
    li_buf_free(&unsupported_before);
    li_buf_free(&unsupported_after);

    li_buf alias_before;
    li_buf alias_after;
    li_buf_init(&alias_before);
    li_buf_init(&alias_after);
    CHECK(li_ir_dump(&module, &alias_before));
    CHECK(!li_inline_module(&f.parse.program, &module, &f.arena, &opts,
                            &module, &stats));
    CHECK(module.unsupported);
    CHECK(module.fn_count == f.parse.program.fn_count);
    CHECK(f.parse.program.fns[0].local_count == local0);
    CHECK(li_ir_dump(&module, &alias_after));
    CHECK(alias_before.len == alias_after.len &&
          (alias_before.len == 0 ||
           memcmp(alias_before.data, alias_after.data,
                  alias_before.len) == 0));
    li_buf_free(&alias_before);
    li_buf_free(&alias_after);
    module.unsupported = false;

    li_ir_module mismatch = module;
    mismatch.fn_count = 1;
    CHECK(!li_inline_module(&f.parse.program, &mismatch, &f.arena, &opts,
                            &out, &stats));
    CHECK(out.fn_count == 0);
    CHECK(f.parse.program.fns[0].local_count == local0);

    module.fns[0].insns[0].dst = module.fns[0].temp_count + 10;
    li_buf bad_before;
    li_buf bad_after;
    li_buf_init(&bad_before);
    li_buf_init(&bad_after);
    CHECK(li_ir_dump(&module, &bad_before));
    CHECK(!li_inline_module(&f.parse.program, &module, &f.arena, &opts,
                            &out, &stats));
    CHECK(out.fn_count == 0 && out.fns == NULL);
    CHECK(stats.call_sites_inlined == 0);
    CHECK(f.parse.program.fns[0].local_count == local0);
    CHECK(f.parse.program.fns[1].local_count == local1);
    CHECK(li_ir_dump(&module, &bad_after));
    CHECK(bad_before.len == bad_after.len &&
          (bad_before.len == 0 ||
           memcmp(bad_before.data, bad_after.data, bad_before.len) == 0));
    li_buf_free(&bad_before);
    li_buf_free(&bad_after);
    fixture_free(&f);
}

static void test_alias_output(void)
{
    tests_run++;
    const char *src =
        "@entry(main)\n"
        "pub fn main() -> i32 { return add(20, 22); }\n"
        "priv fn add(a: i32, b: i32) -> i32 { return a + b; }\n";
    fixture f;
    CHECK(fixture_init(&f, src));
    li_ir_module module;
    CHECK(li_ir_lower(&f.parse.program, f.sema.entry_fn, &f.arena,
                      &module));
    li_interp_result before;
    CHECK(li_ir_interp(&f.parse.program, &module, &before));
    li_inline_stats stats;
    CHECK(li_inline_module(&f.parse.program, &module, &f.arena, NULL,
                           &module, &stats));
    CHECK(stats.call_sites_inlined == 1);
    li_interp_result after;
    CHECK(li_ir_interp(&f.parse.program, &module, &after));
    CHECK(before.status == after.status && before.value == after.value &&
          after.value == 42);
    fixture_free(&f);
}

int main(void)
{
    test_simple_inlining();
    test_unit_fallthrough();
    test_multiple_returns();
    test_recursion_excluded();
    test_multiple_call_sites();
    test_budget();
    test_determinism();
    test_non_inlineable_fallback();
    test_invalid_input();
    test_alias_output();
    printf("%d tests, %d failed\n", tests_run, tests_failed);
    return tests_failed == 0 ? 0 : 1;
}
