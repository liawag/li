/* 中文：开发期 IR 解释器实现（仅用于语义冒烟与测试，不属于交付运行时）。 */
/* English: Development-time IR interpreter implementation (semantic smoke tests and testing only; not part of any delivered runtime). */
#include "li/interp.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "li/lexer.h"

#define INTERP_STEP_LIMIT 10000000u
#define INTERP_DEPTH_LIMIT 512

typedef struct {
    const li_program *program;
    const li_ir_module *module;
    li_interp_result *out;
    int depth;
} interp_ctx;

static bool name_eq(const char *a, size_t alen, const char *b, size_t blen)
{
    return alen == blen && memcmp(a, b, alen) == 0;
}

static bool trap(interp_ctx *ctx, const char *code)
{
    ctx->out->status = LI_INTERP_TRAP;
    snprintf(ctx->out->trap_code, sizeof(ctx->out->trap_code), "%s", code);
    return false;
}

static bool fail_status(interp_ctx *ctx, li_interp_status status)
{
    ctx->out->status = status;
    return false;
}

static bool is_basic_type(const li_type *t)
{
    if (t == NULL) {
        return false;
    }
    return t->kind == LI_TK_UNIT || t->kind == LI_TK_I32 ||
           t->kind == LI_TK_BOOL || t->kind == LI_TK_F64 ||
           t->kind == LI_TK_F32;
}

static double bits_to_double(int64_t bits)
{
    double d = 0.0;
    memcpy(&d, &bits, sizeof(d));
    return d;
}

static int64_t double_to_bits(double d)
{
    int64_t bits = 0;
    memcpy(&bits, &d, sizeof(bits));
    return bits;
}

static float bits_to_float(int64_t bits)
{
    uint32_t u = (uint32_t)(bits & 0xFFFFFFFFu);
    float f = 0.0f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

static int64_t float_to_bits(float f)
{
    uint32_t u = 0;
    memcpy(&u, &f, sizeof(u));
    return (int64_t)(uint64_t)u;
}

static bool validate_module(interp_ctx *ctx)
{
    const li_program *program = ctx->program;
    const li_ir_module *module = ctx->module;
    if (module->unsupported || module->entry_fn < 0 ||
        (size_t)module->entry_fn >= program->fn_count ||
        module->fn_count != program->fn_count) {
        return fail_status(ctx, LI_INTERP_UNSUPPORTED);
    }
    for (size_t i = 0; i < program->fn_count; i++) {
        const li_fn *fn = &program->fns[i];
        if (fn->type_param_count != 0 || !is_basic_type(fn->return_type)) {
            return fail_status(ctx, LI_INTERP_UNSUPPORTED);
        }
        for (size_t j = 0; j < fn->param_count; j++) {
            if (!is_basic_type(fn->params[j].type)) {
                return fail_status(ctx, LI_INTERP_UNSUPPORTED);
            }
        }
    }
    return true;
}

static int find_function(const li_ir_module *module, const char *name,
                         size_t len)
{
    for (size_t i = 0; i < module->fn_count; i++) {
        if (name_eq(module->fns[i].name, module->fns[i].name_len, name,
                    len)) {
            return (int)i;
        }
    }
    return -1;
}

static bool find_label(const li_ir_function *fn, int label, size_t *pc_out)
{
    for (size_t i = 0; i < fn->insn_count; i++) {
        if (fn->insns[i].op == LI_IR_LABEL && fn->insns[i].dst == label) {
            *pc_out = i;
            return true;
        }
    }
    return false;
}

static bool i32_fits(int64_t v)
{
    return v >= (int64_t)INT32_MIN && v <= (int64_t)INT32_MAX;
}

static bool exec_binary(interp_ctx *ctx, uint32_t op, int64_t lhs, int64_t rhs,
                        int64_t *result)
{
    switch (op) {
    case LI_TT_PLUS:
        *result = lhs + rhs;
        return i32_fits(*result) ? true : trap(ctx, "LI-PANIC-0001");
    case LI_TT_MINUS:
        *result = lhs - rhs;
        return i32_fits(*result) ? true : trap(ctx, "LI-PANIC-0001");
    case LI_TT_STAR:
        *result = lhs * rhs;
        return i32_fits(*result) ? true : trap(ctx, "LI-PANIC-0001");
    case LI_TT_SLASH:
        if (rhs == 0) {
            return trap(ctx, "LI-PANIC-0002");
        }
        if (lhs == (int64_t)INT32_MIN && rhs == -1) {
            return trap(ctx, "LI-PANIC-0001");
        }
        *result = lhs / rhs;
        return true;
    case LI_TT_PERCENT:
        if (rhs == 0) {
            return trap(ctx, "LI-PANIC-0002");
        }
        if (lhs == (int64_t)INT32_MIN && rhs == -1) {
            return trap(ctx, "LI-PANIC-0002");
        }
        *result = lhs % rhs;
        return true;
    case LI_TT_EQEQ: *result = lhs == rhs ? 1 : 0; return true;
    case LI_TT_NE: *result = lhs != rhs ? 1 : 0; return true;
    case LI_TT_LT: *result = lhs < rhs ? 1 : 0; return true;
    case LI_TT_LE: *result = lhs <= rhs ? 1 : 0; return true;
    case LI_TT_GT: *result = lhs > rhs ? 1 : 0; return true;
    case LI_TT_GE: *result = lhs >= rhs ? 1 : 0; return true;
    default:
        return fail_status(ctx, LI_INTERP_UNSUPPORTED);
    }
}

static bool exec_function(interp_ctx *ctx, int fn_index,
                          const int64_t *args, size_t arg_count,
                          int64_t *ret_out);

static bool exec_insn(interp_ctx *ctx, int fn_index, int *pc, int64_t *temps,
                      int64_t *locals, bool *returned, int64_t *ret_out)
{
    const li_ir_function *fn = &ctx->module->fns[fn_index];
    const li_ir_insn *in = &fn->insns[*pc];
    switch (in->op) {
    case LI_IR_CONST:
        temps[in->dst] = (int64_t)(int32_t)in->imm;
        break;
    case LI_IR_FCONST:
        temps[in->dst] = (in->flags & LI_IR_FLAG_F32) != 0
                             ? (int64_t)(in->fimm & 0xFFFFFFFFu)
                             : (int64_t)in->fimm;
        break;
    case LI_IR_LOAD:
        temps[in->dst] = locals[in->src1];
        break;
    case LI_IR_STORE:
        locals[in->src1] = temps[in->src2];
        break;
    case LI_IR_MOVE:
        temps[in->dst] = temps[in->src1];
        break;
    case LI_IR_UNARY: {
        int64_t v = temps[in->src1];
        if ((in->flags & LI_IR_FLAG_FLOAT) != 0) {
            if (in->imm != LI_TT_MINUS) {
                return fail_status(ctx, LI_INTERP_UNSUPPORTED);
            }
            if ((in->flags & LI_IR_FLAG_F32) != 0) {
                temps[in->dst] = float_to_bits(-bits_to_float(v));
            } else {
                temps[in->dst] = double_to_bits(-bits_to_double(v));
            }
        } else if (in->imm == LI_TT_MINUS) {
            if (v == (int64_t)INT32_MIN) {
                return trap(ctx, "LI-PANIC-0001");
            }
            temps[in->dst] = -v;
        } else if (in->imm == LI_TT_BANG) {
            temps[in->dst] = v == 0 ? 1 : 0;
        } else {
            return fail_status(ctx, LI_INTERP_UNSUPPORTED);
        }
        break;
    }
    case LI_IR_BINARY: {
        if ((in->flags & LI_IR_FLAG_FLOAT) != 0 &&
            (in->flags & LI_IR_FLAG_F32) != 0) {
            float a = bits_to_float(temps[in->src1]);
            float b = bits_to_float(temps[in->src2]);
            switch (in->imm) {
            case LI_TT_PLUS: temps[in->dst] = float_to_bits(a + b); break;
            case LI_TT_MINUS: temps[in->dst] = float_to_bits(a - b); break;
            case LI_TT_STAR: temps[in->dst] = float_to_bits(a * b); break;
            case LI_TT_SLASH: temps[in->dst] = float_to_bits(a / b); break;
            case LI_TT_EQEQ: temps[in->dst] = a == b ? 1 : 0; break;
            case LI_TT_NE: temps[in->dst] = a != b ? 1 : 0; break;
            case LI_TT_LT: temps[in->dst] = a < b ? 1 : 0; break;
            case LI_TT_LE: temps[in->dst] = a <= b ? 1 : 0; break;
            case LI_TT_GT: temps[in->dst] = a > b ? 1 : 0; break;
            case LI_TT_GE: temps[in->dst] = a >= b ? 1 : 0; break;
            default:
                return fail_status(ctx, LI_INTERP_UNSUPPORTED);
            }
            break;
        }
        if ((in->flags & LI_IR_FLAG_FLOAT) != 0) {
            double a = bits_to_double(temps[in->src1]);
            double b = bits_to_double(temps[in->src2]);
            switch (in->imm) {
            case LI_TT_PLUS:
                temps[in->dst] = double_to_bits(a + b);
                break;
            case LI_TT_MINUS:
                temps[in->dst] = double_to_bits(a - b);
                break;
            case LI_TT_STAR:
                temps[in->dst] = double_to_bits(a * b);
                break;
            case LI_TT_SLASH:
                temps[in->dst] = double_to_bits(a / b);
                break;
            case LI_TT_EQEQ:
                temps[in->dst] = a == b ? 1 : 0;
                break;
            case LI_TT_NE:
                temps[in->dst] = a != b ? 1 : 0;
                break;
            case LI_TT_LT:
                temps[in->dst] = a < b ? 1 : 0;
                break;
            case LI_TT_LE:
                temps[in->dst] = a <= b ? 1 : 0;
                break;
            case LI_TT_GT:
                temps[in->dst] = a > b ? 1 : 0;
                break;
            case LI_TT_GE:
                temps[in->dst] = a >= b ? 1 : 0;
                break;
            default:
                return fail_status(ctx, LI_INTERP_UNSUPPORTED);
            }
            break;
        }
        int64_t result = 0;
        if (!exec_binary(ctx, in->imm, temps[in->src1], temps[in->src2],
                         &result)) {
            return false;
        }
        temps[in->dst] = result;
        break;
    }
    case LI_IR_CALL: {
        int callee = find_function(ctx->module, in->callee, in->callee_len);
        if (callee < 0) {
            return fail_status(ctx, LI_INTERP_UNSUPPORTED);
        }
        size_t expected =
            ctx->program->fns[callee].param_count;
        if ((size_t)in->arg_count != expected || expected > 8) {
            return fail_status(ctx, LI_INTERP_UNSUPPORTED);
        }
        int64_t call_args[8];
        for (int a = 0; a < in->arg_count; a++) {
            call_args[a] = temps[in->args[a]];
        }
        int64_t ret = 0;
        if (!exec_function(ctx, callee, call_args, expected, &ret)) {
            return false;
        }
        temps[in->dst] = ret;
        break;
    }
    case LI_IR_LABEL:
        break;
    case LI_IR_JUMP: {
        size_t target = 0;
        if (!find_label(fn, in->dst, &target)) {
            return fail_status(ctx, LI_INTERP_UNSUPPORTED);
        }
        *pc = (int)target;
        return true;
    }
    case LI_IR_JUMP_IF_FALSE:
    case LI_IR_JUMP_IF_TRUE: {
        int64_t cond = temps[in->src1];
        bool take = (in->op == LI_IR_JUMP_IF_FALSE) ? (cond == 0)
                                                    : (cond != 0);
        if (take) {
            size_t target = 0;
            if (!find_label(fn, in->dst, &target)) {
                return fail_status(ctx, LI_INTERP_UNSUPPORTED);
            }
            *pc = (int)target;
            return true;
        }
        break;
    }
    case LI_IR_RETURN:
        *ret_out = in->src1 < 0 ? 0 : temps[in->src1];
        *returned = true;
        return true;
    }
    (*pc)++;
    return true;
}

static bool exec_function(interp_ctx *ctx, int fn_index,
                          const int64_t *args, size_t arg_count,
                          int64_t *ret_out)
{
    if (ctx->depth >= INTERP_DEPTH_LIMIT) {
        return fail_status(ctx, LI_INTERP_LIMIT);
    }
    const li_ir_function *dfn = &ctx->module->fns[fn_index];
    const li_fn *src = &ctx->program->fns[fn_index];
    if (arg_count != src->param_count) {
        return fail_status(ctx, LI_INTERP_UNSUPPORTED);
    }
    size_t local_count = src->local_count < 0 ? 0u : (size_t)src->local_count;
    size_t temp_count = dfn->temp_count < 0 ? 0u : (size_t)dfn->temp_count;
    int64_t *locals = NULL;
    int64_t *temps = NULL;
    if (local_count != 0) {
        locals = (int64_t *)calloc(local_count, sizeof(int64_t));
        if (locals == NULL) {
            return fail_status(ctx, LI_INTERP_OOM);
        }
    }
    if (temp_count != 0) {
        temps = (int64_t *)calloc(temp_count, sizeof(int64_t));
        if (temps == NULL) {
            free(locals);
            return fail_status(ctx, LI_INTERP_OOM);
        }
    }
    for (size_t i = 0; i < arg_count; i++) {
        int slot = src->params[i].slot;
        if (slot < 0 || (size_t)slot >= local_count) {
            free(locals);
            free(temps);
            return fail_status(ctx, LI_INTERP_UNSUPPORTED);
        }
        locals[slot] = args[i];
    }

    ctx->depth++;
    bool ok = true;
    bool returned = false;
    int pc = 0;
    while (ok && !returned) {
        if (pc < 0 || (size_t)pc >= dfn->insn_count) {
            /* 中文：函数体末尾隐式返回 0（unit）。 / English: Implicit return 0 (unit) at function end. */
            *ret_out = 0;
            returned = true;
            break;
        }
        ctx->out->steps++;
        if (ctx->out->steps > INTERP_STEP_LIMIT) {
            ok = fail_status(ctx, LI_INTERP_LIMIT);
            break;
        }
        ok = exec_insn(ctx, fn_index, &pc, temps, locals, &returned, ret_out);
    }
    ctx->depth--;
    free(locals);
    free(temps);
    return ok;
}

bool li_ir_interp(const li_program *program, const li_ir_module *module,
                  li_interp_result *out)
{
    if (program == NULL || module == NULL || out == NULL) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    out->status = LI_INTERP_OK;
    interp_ctx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.program = program;
    ctx.module = module;
    ctx.out = out;
    if (!validate_module(&ctx)) {
        return false;
    }
    int64_t value = 0;
    if (!exec_function(&ctx, module->entry_fn, NULL, 0, &value)) {
        return false;
    }
    const li_type *rt = program->fns[module->entry_fn].return_type;
    if (rt != NULL && rt->kind == LI_TK_UNIT) {
        value = 0;
    }
    if (!i32_fits(value)) {
        out->status = LI_INTERP_TRAP;
        snprintf(out->trap_code, sizeof(out->trap_code), "%s",
                 "LI-PANIC-0001");
        return false;
    }
    out->value = value;
    return true;
}
