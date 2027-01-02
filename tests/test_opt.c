/* 中文：M5 优化器单元测试：常量折叠/传播、分支化简、不可达/死代码消除、语义等价、确定性、非法输入与失败原子性。 */
/* English: M5 optimizer unit tests: constant folding/propagation, branch simplification, unreachable/dead-code elimination, semantic equivalence, determinism, invalid input, and failure atomicity. */
#include "li/base.h"
#include "li/interp.h"
#include "li/ir.h"
#include "li/lexer.h"
#include "li/opt.h"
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
    li_ir_module module;
    bool arena_ready;
    bool sema_ran;
    bool lowered;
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
    if (!li_sema(&f->parse.program, &f->sema) || f->sema.diag_count != 0) {
        f->sema_ran = true;
        return false;
    }
    f->sema_ran = true;
    if (!li_ir_lower(&f->parse.program, f->sema.entry_fn, &f->arena,
                     &f->module)) {
        return false;
    }
    f->lowered = true;
    return !f->module.oom && !f->module.unsupported;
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

static bool dump_module(const li_ir_module *module, li_buf *out)
{
    li_buf_init(out);
    return li_ir_dump(module, out);
}

static bool dump_equals(const li_ir_module *a, const li_ir_module *b)
{
    li_buf da;
    li_buf db;
    bool ok = dump_module(a, &da) && dump_module(b, &db);
    bool same = ok && da.len == db.len &&
                (da.len == 0 || memcmp(da.data, db.data, da.len) == 0);
    li_buf_free(&da);
    li_buf_free(&db);
    return same;
}

static bool dump_contains(const li_ir_module *module, const char *needle)
{
    li_buf d;
    if (!dump_module(module, &d)) {
        return false;
    }
    size_t nlen = strlen(needle);
    bool found = false;
    if (nlen <= d.len) {
        for (size_t i = 0; i + nlen <= d.len; i++) {
            if (memcmp(d.data + i, needle, nlen) == 0) {
                found = true;
                break;
            }
        }
    }
    li_buf_free(&d);
    return found;
}

static void check_equivalent(fixture *f, const li_ir_module *optimized)
{
    li_interp_result orig;
    li_interp_result opt;
    bool ok_orig = li_ir_interp(&f->parse.program, &f->module, &orig);
    bool ok_opt = li_ir_interp(&f->parse.program, optimized, &opt);
    CHECK(ok_orig == ok_opt);
    if (orig.status == LI_INTERP_TRAP) {
        CHECK(!ok_orig && !ok_opt);
    } else {
        CHECK(ok_orig && ok_opt);
    }
    CHECK(orig.status == opt.status);
    CHECK(orig.value == opt.value);
    if (orig.status == LI_INTERP_TRAP) {
        CHECK(strcmp(orig.trap_code, opt.trap_code) == 0);
    }
}

static void optimize_fixture(fixture *f)
{
    li_arena opt_arena;
    CHECK(li_arena_init(&opt_arena, 4096));
    li_ir_module opt;
    li_opt_stats stats;
    memset(&opt, 0, sizeof(opt));
    memset(&stats, 0, sizeof(stats));
    CHECK(li_opt_module(&f->module, &opt, &opt_arena, &stats));
    check_equivalent(f, &opt);
    CHECK(stats.insns_before >= stats.insns_after);
    li_arena_destroy(&opt_arena);
}

static void test_constant_folding_and_propagation(void)
{
    tests_run++;
    fixture f;
    CHECK(fixture_init(&f, "@entry(main)\n"
                           "pub fn main() -> i32 {\n"
                           "    let x: i32 = 2 + 3 * 4;\n"
                           "    return x - 14;\n"
                           "}\n"));
    if (f.lowered) {
        li_arena opt_arena;
        CHECK(li_arena_init(&opt_arena, 4096));
        li_ir_module opt;
        li_opt_stats stats;
        memset(&opt, 0, sizeof(opt));
        memset(&stats, 0, sizeof(stats));
        CHECK(li_opt_module(&f.module, &opt, &opt_arena, &stats));
        CHECK(stats.folded > 0);
        CHECK(stats.propagated > 0);
        CHECK(stats.dead_removed > 0);
        CHECK(stats.insns_after < stats.insns_before);
        CHECK(dump_contains(&opt, "const 0"));
        check_equivalent(&f, &opt);
        li_arena_destroy(&opt_arena);
    }
    fixture_free(&f);

    tests_run++;
    CHECK(fixture_init(&f, "@entry(main)\n"
                           "pub fn main() -> i32 {\n"
                           "    let x: i32 = 10;\n"
                           "    let y: i32 = x + 32;\n"
                           "    return y;\n"
                           "}\n"));
    if (f.lowered) {
        li_arena opt_arena;
        CHECK(li_arena_init(&opt_arena, 4096));
        li_ir_module opt;
        li_opt_stats stats;
        memset(&opt, 0, sizeof(opt));
        memset(&stats, 0, sizeof(stats));
        CHECK(li_opt_module(&f.module, &opt, &opt_arena, &stats));
        CHECK(stats.propagated > 0);
        CHECK(stats.folded > 0);
        CHECK(dump_contains(&opt, "const 42"));
        check_equivalent(&f, &opt);
        li_arena_destroy(&opt_arena);
    }
    fixture_free(&f);
}

static void test_branch_and_unreachable(void)
{
    tests_run++;
    fixture f;
    CHECK(fixture_init(&f, "@entry(main)\n"
                           "pub fn main() -> i32 {\n"
                           "    if true { return 7; } else { return 9; }\n"
                           "}\n"));
    if (f.lowered) {
        li_arena opt_arena;
        CHECK(li_arena_init(&opt_arena, 4096));
        li_ir_module opt;
        li_opt_stats stats;
        memset(&opt, 0, sizeof(opt));
        memset(&stats, 0, sizeof(stats));
        CHECK(li_opt_module(&f.module, &opt, &opt_arena, &stats));
        CHECK(stats.branches_simplified > 0);
        CHECK(stats.unreachable_removed > 0);
        CHECK(!dump_contains(&opt, "jump_if_false"));
        CHECK(!dump_contains(&opt, "jump_if_true"));
        check_equivalent(&f, &opt);
        li_arena_destroy(&opt_arena);
    }
    fixture_free(&f);

    tests_run++;
    CHECK(fixture_init(&f, "@entry(main)\n"
                           "pub fn main() -> i32 {\n"
                           "    if false { return 9; }\n"
                           "    return 5;\n"
                           "}\n"));
    if (f.lowered) {
        li_arena opt_arena;
        CHECK(li_arena_init(&opt_arena, 4096));
        li_ir_module opt;
        li_opt_stats stats;
        memset(&opt, 0, sizeof(opt));
        memset(&stats, 0, sizeof(stats));
        CHECK(li_opt_module(&f.module, &opt, &opt_arena, &stats));
        CHECK(stats.branches_simplified > 0);
        check_equivalent(&f, &opt);
        li_arena_destroy(&opt_arena);
    }
    fixture_free(&f);
}

static void test_no_unsafe_folding(void)
{
    tests_run++;
    fixture f;
    CHECK(fixture_init(&f, "@entry(main)\n"
                           "pub fn main() -> i32 {\n"
                           "    return 2147483647 + 1;\n"
                           "}\n"));
    if (f.lowered) {
        li_arena opt_arena;
        CHECK(li_arena_init(&opt_arena, 4096));
        li_ir_module opt;
        li_opt_stats stats;
        memset(&opt, 0, sizeof(opt));
        memset(&stats, 0, sizeof(stats));
        CHECK(li_opt_module(&f.module, &opt, &opt_arena, &stats));
        CHECK(stats.folded == 0);
        CHECK(dump_contains(&opt, "add"));
        check_equivalent(&f, &opt);
        li_interp_result r;
        CHECK(!li_ir_interp(&f.parse.program, &opt, &r));
        CHECK(r.status == LI_INTERP_TRAP);
        li_arena_destroy(&opt_arena);
    }
    fixture_free(&f);

    tests_run++;
    CHECK(fixture_init(&f, "@entry(main)\n"
                           "pub fn main() -> i32 {\n"
                           "    return 10 / 0;\n"
                           "}\n"));
    if (f.lowered) {
        li_arena opt_arena;
        CHECK(li_arena_init(&opt_arena, 4096));
        li_ir_module opt;
        li_opt_stats stats;
        memset(&opt, 0, sizeof(opt));
        memset(&stats, 0, sizeof(stats));
        CHECK(li_opt_module(&f.module, &opt, &opt_arena, &stats));
        CHECK(stats.folded == 0);
        CHECK(dump_contains(&opt, "sdiv"));
        check_equivalent(&f, &opt);
        li_interp_result r;
        CHECK(!li_ir_interp(&f.parse.program, &opt, &r));
        CHECK(r.status == LI_INTERP_TRAP);
        li_arena_destroy(&opt_arena);
    }
    fixture_free(&f);

    tests_run++;
    CHECK(fixture_init(&f, "@entry(main)\n"
                           "pub fn main() -> i32 {\n"
                           "    let a: i32 = -2147483647 - 1;\n"
                           "    return a / -1;\n"
                           "}\n"));
    if (f.lowered) {
        li_arena opt_arena;
        CHECK(li_arena_init(&opt_arena, 4096));
        li_ir_module opt;
        li_opt_stats stats;
        memset(&opt, 0, sizeof(opt));
        memset(&stats, 0, sizeof(stats));
        CHECK(li_opt_module(&f.module, &opt, &opt_arena, &stats));
        CHECK(dump_contains(&opt, "sdiv"));
        check_equivalent(&f, &opt);
        li_interp_result r;
        CHECK(!li_ir_interp(&f.parse.program, &opt, &r));
        CHECK(r.status == LI_INTERP_TRAP);
        li_arena_destroy(&opt_arena);
    }
    fixture_free(&f);
}

static void test_side_effects_preserved(void)
{
    tests_run++;
    fixture f;
    CHECK(fixture_init(&f, "@entry(main)\n"
                           "pub fn main() -> i32 {\n"
                           "    let unused: i32 = side();\n"
                           "    return 7;\n"
                           "}\n"
                           "priv fn side() -> i32 { return 1; }\n"));
    if (f.lowered) {
        li_arena opt_arena;
        CHECK(li_arena_init(&opt_arena, 4096));
        li_ir_module opt;
        li_opt_stats stats;
        memset(&opt, 0, sizeof(opt));
        memset(&stats, 0, sizeof(stats));
        CHECK(li_opt_module(&f.module, &opt, &opt_arena, &stats));
        CHECK(dump_contains(&opt, "call side"));
        check_equivalent(&f, &opt);
        li_arena_destroy(&opt_arena);
    }
    fixture_free(&f);

    tests_run++;
    CHECK(fixture_init(&f, "@entry(main)\n"
                           "pub fn main() -> i32 {\n"
                           "    let unused: i32 = 1 / 0;\n"
                           "    return 7;\n"
                           "}\n"));
    if (f.lowered) {
        li_arena opt_arena;
        CHECK(li_arena_init(&opt_arena, 4096));
        li_ir_module opt;
        li_opt_stats stats;
        memset(&opt, 0, sizeof(opt));
        memset(&stats, 0, sizeof(stats));
        CHECK(li_opt_module(&f.module, &opt, &opt_arena, &stats));
        CHECK(dump_contains(&opt, "sdiv"));
        check_equivalent(&f, &opt);
        li_interp_result r;
        CHECK(!li_ir_interp(&f.parse.program, &opt, &r));
        CHECK(r.status == LI_INTERP_TRAP);
        li_arena_destroy(&opt_arena);
    }
    fixture_free(&f);

    tests_run++;
    CHECK(fixture_init(&f, "@entry(main)\n"
                           "pub fn main() -> i32 {\n"
                           "    return add(20, 22);\n"
                           "}\n"
                           "priv fn add(a: i32, b: i32) -> i32 { return a + b; }\n"));
    if (f.lowered) {
        li_arena opt_arena;
        CHECK(li_arena_init(&opt_arena, 4096));
        li_ir_module opt;
        li_opt_stats stats;
        memset(&opt, 0, sizeof(opt));
        memset(&stats, 0, sizeof(stats));
        CHECK(li_opt_module(&f.module, &opt, &opt_arena, &stats));
        CHECK(dump_contains(&opt, "call add"));
        check_equivalent(&f, &opt);
        li_interp_result r;
        CHECK(li_ir_interp(&f.parse.program, &opt, &r));
        CHECK(r.status == LI_INTERP_OK && r.value == 42);
        li_arena_destroy(&opt_arena);
    }
    fixture_free(&f);
}

static void test_control_flow_equivalence(void)
{
    tests_run++;
    fixture f;
    CHECK(fixture_init(&f, "@entry(main)\n"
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
                           "}\n"));
    if (f.lowered) {
        optimize_fixture(&f);
    }
    fixture_free(&f);

    tests_run++;
    CHECK(fixture_init(&f, "@entry(main)\n"
                           "pub fn main() -> i32 {\n"
                           "    let a: bool = true && false;\n"
                           "    let b: bool = false || true;\n"
                           "    if a { return 1; }\n"
                           "    if b { return 2; }\n"
                           "    return 3;\n"
                           "}\n"));
    if (f.lowered) {
        li_arena opt_arena;
        CHECK(li_arena_init(&opt_arena, 4096));
        li_ir_module opt;
        li_opt_stats stats;
        memset(&opt, 0, sizeof(opt));
        memset(&stats, 0, sizeof(stats));
        CHECK(li_opt_module(&f.module, &opt, &opt_arena, &stats));
        check_equivalent(&f, &opt);
        li_interp_result r;
        CHECK(li_ir_interp(&f.parse.program, &opt, &r));
        CHECK(r.status == LI_INTERP_OK && r.value == 2);
        li_arena_destroy(&opt_arena);
    }
    fixture_free(&f);
}

static void test_determinism_and_idempotence(void)
{
    tests_run++;
    fixture f;
    CHECK(fixture_init(&f, "@entry(main)\n"
                           "pub fn main() -> i32 {\n"
                           "    let x: i32 = 2 + 3 * 4;\n"
                           "    if x == 14 { return x - 14; }\n"
                           "    return 1;\n"
                           "}\n"));
    if (f.lowered) {
        li_buf before;
        CHECK(dump_module(&f.module, &before));
        li_arena a1;
        li_arena a2;
        li_arena a3;
        CHECK(li_arena_init(&a1, 4096));
        CHECK(li_arena_init(&a2, 4096));
        CHECK(li_arena_init(&a3, 4096));
        li_ir_module o1;
        li_ir_module o2;
        li_ir_module o3;
        li_opt_stats s1;
        li_opt_stats s2;
        li_opt_stats s3;
        memset(&o1, 0, sizeof(o1));
        memset(&o2, 0, sizeof(o2));
        memset(&o3, 0, sizeof(o3));
        memset(&s1, 0, sizeof(s1));
        memset(&s2, 0, sizeof(s2));
        memset(&s3, 0, sizeof(s3));
        CHECK(li_opt_module(&f.module, &o1, &a1, &s1));
        CHECK(li_opt_module(&f.module, &o2, &a2, &s2));
        CHECK(dump_equals(&o1, &o2));
        CHECK(memcmp(&s1, &s2, sizeof(s1)) == 0);
        CHECK(li_opt_module(&o1, &o3, &a3, &s3));
        CHECK(dump_equals(&o1, &o3));
        CHECK(s3.insns_before == s3.insns_after);
        li_buf after;
        CHECK(dump_module(&f.module, &after));
        CHECK(before.len == after.len &&
              (before.len == 0 ||
               memcmp(before.data, after.data, before.len) == 0));
        li_buf_free(&before);
        li_buf_free(&after);
        li_arena_destroy(&a1);
        li_arena_destroy(&a2);
        li_arena_destroy(&a3);
    }
    fixture_free(&f);
}

static void init_direct_module(li_ir_insn *insns, size_t count, int temp_count,
                               int label_count, li_ir_function *fn,
                               li_ir_module *mod)
{
    memset(fn, 0, sizeof(*fn));
    fn->name = "main";
    fn->name_len = 4;
    fn->return_type = li_ty_i32();
    fn->insns = insns;
    fn->insn_count = count;
    fn->temp_count = temp_count;
    fn->label_count = label_count;
    memset(mod, 0, sizeof(*mod));
    mod->entry_fn = 0;
    mod->fns = fn;
    mod->fn_count = 1;
}

static void init_return_const(li_ir_insn *insns, li_ir_function *fn,
                              li_ir_module *mod)
{
    memset(insns, 0, 2 * sizeof(li_ir_insn));
    for (int i = 0; i < 2; i++) {
        insns[i].dst = -1;
        insns[i].src1 = -1;
        insns[i].src2 = -1;
    }
    insns[0].op = LI_IR_CONST;
    insns[0].dst = 0;
    insns[0].imm = 5;
    insns[1].op = LI_IR_RETURN;
    insns[1].src1 = 0;
    init_direct_module(insns, 2, 1, 0, fn, mod);
}

static void check_invalid_atomic(const li_ir_module *bad)
{
    li_arena arena;
    CHECK(li_arena_init(&arena, 4096));
    li_ir_module out;
    li_opt_stats stats;
    li_ir_module out_sentinel;
    li_opt_stats stats_sentinel;
    memset(&out_sentinel, 0xA5, sizeof(out_sentinel));
    memset(&stats_sentinel, 0x5A, sizeof(stats_sentinel));
    out = out_sentinel;
    stats = stats_sentinel;
    CHECK(!li_opt_module(bad, &out, &arena, &stats));
    CHECK(memcmp(&out, &out_sentinel, sizeof(out)) == 0);
    CHECK(memcmp(&stats, &stats_sentinel, sizeof(stats)) == 0);
    li_arena_destroy(&arena);
}

static void test_invalid_input_and_atomicity(void)
{
    tests_run++;
    li_ir_insn insns[4];
    li_ir_function fn;
    li_ir_module mod;
    init_return_const(insns, &fn, &mod);

    li_arena arena;
    CHECK(li_arena_init(&arena, 4096));
    li_ir_module ok_out;
    li_opt_stats ok_stats;
    memset(&ok_out, 0, sizeof(ok_out));
    memset(&ok_stats, 0, sizeof(ok_stats));
    CHECK(!li_opt_module(NULL, &ok_out, &arena, &ok_stats));
    CHECK(!li_opt_module(&mod, NULL, &arena, &ok_stats));
    CHECK(!li_opt_module(&mod, &ok_out, NULL, &ok_stats));
    CHECK(li_opt_module(&mod, &ok_out, &arena, NULL));

    li_ir_module bad = mod;
    bad.oom = true;
    check_invalid_atomic(&bad);
    bad = mod;
    bad.unsupported = true;
    check_invalid_atomic(&bad);
    bad = mod;
    bad.fn_count = 0;
    check_invalid_atomic(&bad);
    bad = mod;
    bad.entry_fn = -1;
    check_invalid_atomic(&bad);
    bad = mod;
    bad.entry_fn = 1;
    check_invalid_atomic(&bad);
    bad = mod;
    bad.fns = NULL;
    check_invalid_atomic(&bad);

    /* 中文：非法返回类型与函数名。 / English: invalid return type and function name. */
    li_ir_function bad_fn = fn;
    bad_fn.return_type = li_ty_i8();
    bad = mod;
    bad.fns = &bad_fn;
    check_invalid_atomic(&bad);
    bad_fn = fn;
    bad_fn.name = NULL;
    bad = mod;
    bad.fns = &bad_fn;
    check_invalid_atomic(&bad);

    /* 中文：非法指令操作码与操作数编号。 / English: invalid instruction opcode and operand ids. */
    li_ir_insn bad_insns[4];
    memcpy(bad_insns, insns, sizeof(insns));
    bad_insns[0].op = 0xFF; /* 中文：越界操作码，仍应被校验拒绝。 / English: out-of-range opcode, still rejected by validation. */
    li_ir_function bad_fn2 = fn;
    bad_fn2.insns = bad_insns;
    bad = mod;
    bad.fns = &bad_fn2;
    check_invalid_atomic(&bad);

    memcpy(bad_insns, insns, sizeof(insns));
    bad_insns[0].dst = 1;
    bad_fn2 = fn;
    bad_fn2.insns = bad_insns;
    check_invalid_atomic(&bad);

    memcpy(bad_insns, insns, sizeof(insns));
    bad_insns[1].src1 = 1;
    bad_fn2 = fn;
    bad_fn2.insns = bad_insns;
    check_invalid_atomic(&bad);

    memcpy(bad_insns, insns, sizeof(insns));
    memset(&bad_insns[0], 0, sizeof(bad_insns[0]));
    bad_insns[0].op = LI_IR_LOAD;
    bad_insns[0].dst = 0;
    bad_insns[0].src1 = -1;
    bad_insns[1].op = LI_IR_RETURN;
    bad_insns[1].dst = -1;
    bad_insns[1].src1 = 0;
    bad_insns[1].src2 = -1;
    bad_fn2 = fn;
    bad_fn2.insns = bad_insns;
    check_invalid_atomic(&bad);

    memcpy(bad_insns, insns, sizeof(insns));
    memset(&bad_insns[0], 0, sizeof(bad_insns[0]));
    bad_insns[0].op = LI_IR_UNARY;
    bad_insns[0].dst = 0;
    bad_insns[0].src1 = 0;
    bad_insns[0].imm = LI_TT_PLUS;
    bad_fn2 = fn;
    bad_fn2.insns = bad_insns;
    check_invalid_atomic(&bad);

    memcpy(bad_insns, insns, sizeof(insns));
    memset(&bad_insns[0], 0, sizeof(bad_insns[0]));
    bad_insns[0].op = LI_IR_BINARY;
    bad_insns[0].dst = 0;
    bad_insns[0].src1 = 0;
    bad_insns[0].src2 = 0;
    bad_insns[0].imm = LI_TT_AMPAMP;
    bad_fn2 = fn;
    bad_fn2.insns = bad_insns;
    check_invalid_atomic(&bad);

    /* 中文：未定义/重复标签与非法跳转目标。 / English: undefined/duplicate labels and invalid jump targets. */
    memcpy(bad_insns, insns, sizeof(insns));
    memset(&bad_insns[0], 0, sizeof(bad_insns[0]));
    bad_insns[0].op = LI_IR_JUMP;
    bad_insns[0].dst = 1;
    bad_insns[0].src1 = -1;
    bad_insns[0].src2 = -1;
    bad_fn2 = fn;
    bad_fn2.insns = bad_insns;
    bad_fn2.label_count = 2;
    check_invalid_atomic(&bad);

    memcpy(bad_insns, insns, sizeof(insns));
    memset(&bad_insns[0], 0, sizeof(bad_insns[0]));
    memset(&bad_insns[1], 0, sizeof(bad_insns[1]));
    bad_insns[0].op = LI_IR_LABEL;
    bad_insns[0].dst = 0;
    bad_insns[0].src1 = -1;
    bad_insns[0].src2 = -1;
    bad_insns[1].op = LI_IR_LABEL;
    bad_insns[1].dst = 0;
    bad_insns[1].src1 = -1;
    bad_insns[1].src2 = -1;
    bad_insns[2].op = LI_IR_RETURN;
    bad_insns[2].dst = -1;
    bad_insns[2].src1 = -1;
    bad_insns[2].src2 = -1;
    bad_fn2 = fn;
    bad_fn2.insns = bad_insns;
    bad_fn2.insn_count = 3;
    bad_fn2.temp_count = 0;
    bad_fn2.label_count = 1;
    check_invalid_atomic(&bad);

    /* 中文：不存在被调函数、非法参数数量与参数临时编号。 / English: missing callee, invalid argument count and argument temp ids. */
    memcpy(bad_insns, insns, sizeof(insns));
    memset(&bad_insns[0], 0, sizeof(bad_insns[0]));
    bad_insns[0].op = LI_IR_CALL;
    bad_insns[0].dst = 0;
    bad_insns[0].src1 = -1;
    bad_insns[0].src2 = -1;
    bad_insns[0].callee = "missing";
    bad_insns[0].callee_len = 7;
    bad_fn2 = fn;
    bad_fn2.insns = bad_insns;
    check_invalid_atomic(&bad);

    bad_insns[0].callee = "main";
    bad_insns[0].callee_len = 4;
    bad_insns[0].arg_count = 9;
    int arg9[9] = {0, 0, 0, 0, 0, 0, 0, 0, 0};
    bad_insns[0].args = arg9;
    check_invalid_atomic(&bad);

    bad_insns[0].arg_count = 1;
    int bad_arg = 1;
    bad_insns[0].args = &bad_arg;
    check_invalid_atomic(&bad);

    /* 中文：原地优化失败保持模块不变，成功时更新模块。 / English: in-place optimization leaves module unchanged on failure and updates it on success. */
    li_ir_module inplace;
    init_return_const(insns, &fn, &inplace);
    li_ir_module bad_inplace = inplace;
    bad_inplace.oom = true;
    li_ir_module snapshot = bad_inplace;
    li_opt_stats inplace_stats;
    memset(&inplace_stats, 0, sizeof(inplace_stats));
    CHECK(!li_opt_module_inplace(&bad_inplace, &arena, &inplace_stats));
    CHECK(memcmp(&bad_inplace, &snapshot, sizeof(bad_inplace)) == 0);
    li_buf before;
    CHECK(dump_module(&inplace, &before));
    CHECK(li_opt_module_inplace(&inplace, &arena, &inplace_stats));
    CHECK(inplace_stats.insns_before == 2);
    li_buf after;
    CHECK(dump_module(&inplace, &after));
    CHECK(before.len == after.len &&
          (before.len == 0 ||
           memcmp(before.data, after.data, before.len) == 0));
    li_buf_free(&before);
    li_buf_free(&after);
    li_arena_destroy(&arena);
}

int main(void)
{
    test_constant_folding_and_propagation();
    test_branch_and_unreachable();
    test_no_unsafe_folding();
    test_side_effects_preserved();
    test_control_flow_equivalence();
    test_determinism_and_idempotence();
    test_invalid_input_and_atomicity();
    if (tests_failed == 0) {
        printf("test_opt: %d tests passed\n", tests_run);
        return 0;
    }
    printf("test_opt: %d tests failed out of %d\n", tests_failed, tests_run);
    return 1;
}
