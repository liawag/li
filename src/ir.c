/* 中文：统一 IR 降低与文本导出实现（M1 试点）。 */
/* English: Unified IR lowering and textual dump (M1 pilot). */
#include "li/ir.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "li/lexer.h"

#define IR_LOOP_MAX 64

typedef struct {
    int break_label;
    int continue_label;
} ir_loop_frame;

typedef struct {
    li_ir_function *fn;
    li_ir_insn *insns;
    size_t count;
    size_t cap;
    int next_temp;
    int next_label;
    ir_loop_frame loops[IR_LOOP_MAX];
    int loop_depth;
    li_arena *arena;
    const li_program *program;
    uint8_t *temp_float;
    size_t temp_float_cap;
    uint8_t *local_float;
    int local_count;
    bool oom;
    bool unsupported; /* 中文： lowered 程序含 M1 IR 无法表达的 M2 语法。 / English: lowered program contains M2 syntax the M1 IR cannot express. */
} ir_builder;

static li_ir_insn *push_insn(ir_builder *b)
{
    if (b->count == b->cap) {
        /* 中文：构建期用堆 realloc 增长，降低函数结束时再按精确大小复制进 arena，避免 arena 无法回收旧缓冲造成的约 2 倍浪费。 */
        /* English: Grow on the heap with realloc while building and copy the exact size into the arena at function end, avoiding ~2x waste because arena cannot reclaim old buffers. */
        size_t new_cap = b->cap == 0 ? 16 : b->cap * 2;
        if (new_cap < b->cap ||
            new_cap > SIZE_MAX / sizeof(li_ir_insn)) {
            b->oom = true;
            return NULL;
        }
        li_ir_insn *grown = (li_ir_insn *)realloc(
            b->insns, new_cap * sizeof(li_ir_insn));
        if (grown == NULL) {
            b->oom = true;
            return NULL;
        }
        b->insns = grown;
        b->cap = new_cap;
    }
    li_ir_insn *ins = &b->insns[b->count++];
    memset(ins, 0, sizeof(*ins));
    ins->dst = -1;
    ins->src1 = -1;
    ins->src2 = -1;
    return ins;
}

static int new_temp_typed(ir_builder *b, bool is_float)
{
    int t = b->next_temp++;
    if ((size_t)t >= b->temp_float_cap) {
        size_t new_cap = b->temp_float_cap == 0 ? 16 : b->temp_float_cap * 2;
        while (new_cap <= (size_t)t) {
            new_cap *= 2;
        }
        uint8_t *grown = (uint8_t *)realloc(b->temp_float, new_cap);
        if (grown == NULL) {
            b->oom = true;
            return t;
        }
        memset(grown + b->temp_float_cap, 0,
               new_cap - b->temp_float_cap);
        b->temp_float = grown;
        b->temp_float_cap = new_cap;
    }
    b->temp_float[t] = is_float ? 1u : 0u;
    return t;
}

static int new_temp(ir_builder *b)
{
    return new_temp_typed(b, false);
}

static const li_struct_def *find_struct_ir(const li_program *program,
                                           const char *name, size_t len)
{
    if (program == NULL || name == NULL) {
        return NULL;
    }
    for (size_t i = 0; i < program->struct_count; i++) {
        const li_struct_def *sd = &program->structs[i];
        if (sd->len == len && memcmp(sd->name, name, len) == 0) {
            return sd;
        }
    }
    return NULL;
}

static size_t ir_struct_flat_size_depth(const li_program *program,
                                        const li_struct_def *sd, int depth)
{
    if (sd == NULL || depth > 16) {
        return 0;
    }
    size_t total = 0;
    for (size_t i = 0; i < sd->field_count; i++) {
        const li_type *ft = sd->fields[i].type;
        if (ft != NULL && ft->kind == LI_TK_STRUCT) {
            size_t sub = ir_struct_flat_size_depth(
                program, find_struct_ir(program, ft->param_name, ft->param_len),
                depth + 1);
            if (sub == 0) {
                return 0;
            }
            total += sub;
        } else {
            total++;
        }
    }
    return total == 0 ? 1 : total;
}

static bool lower_field_slot(const ir_builder *b, const li_expr *e,
                             int *slot_out)
{
    if (e == NULL || slot_out == NULL) {
        return false;
    }
    if (e->kind == LI_EXPR_IDENT) {
        *slot_out = e->u.ident.slot;
        return true;
    }
    if (e->kind == LI_EXPR_FIELD && e->u.field.base != NULL) {
        int base_slot = 0;
        if (!lower_field_slot(b, e->u.field.base, &base_slot)) {
            return false;
        }
        const li_type *bt = e->u.field.base->type;
        if (bt == NULL || bt->kind != LI_TK_STRUCT) {
            return false;
        }
        const li_struct_def *sd = find_struct_ir(b->program, bt->param_name,
                                                bt->param_len);
        if (sd == NULL || e->u.field.field_index >= sd->field_count) {
            return false;
        }
        size_t off = 0;
        for (size_t i = 0; i < e->u.field.field_index; i++) {
            const li_type *ft = sd->fields[i].type;
            if (ft != NULL && ft->kind == LI_TK_STRUCT) {
                off += ir_struct_flat_size_depth(
                    b->program,
                    find_struct_ir(b->program, ft->param_name, ft->param_len),
                    1);
            } else {
                off++;
            }
        }
        *slot_out = base_slot + (int)off;
        return true;
    }
    return false;
}

static bool type_is_f64(const li_type *t)
{
    return t != NULL && t->kind == LI_TK_F64;
}

static bool type_is_f32(const li_type *t)
{
    return t != NULL && t->kind == LI_TK_F32;
}

static bool slot_is_float(const ir_builder *b, int slot)
{
    return b->local_float != NULL && slot >= 0 && slot < b->local_count &&
           b->local_float[slot] != 0;
}

static uint8_t type_flags(const li_type *t)
{
    if (t == NULL) {
        return 0;
    }
    if (t->kind == LI_TK_F64) {
        return LI_IR_FLAG_FLOAT;
    }
    if (t->kind == LI_TK_F32) {
        return LI_IR_FLAG_FLOAT | LI_IR_FLAG_F32;
    }
    return 0;
}

static int new_label(ir_builder *b)
{
    return b->next_label++;
}

static int emit_const(ir_builder *b, uint32_t value)
{
    int t = new_temp(b);
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_CONST;
        ins->dst = t;
        ins->imm = value;
    }
    return t;
}

static int emit_fconst(ir_builder *b, uint64_t bits, uint8_t flags)
{
    int t = new_temp_typed(b, true);
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_FCONST;
        ins->dst = t;
        ins->fimm = bits;
        ins->flags = flags;
    }
    return t;
}

static int emit_load(ir_builder *b, int slot, uint8_t flags)
{
    int t = new_temp_typed(b, (flags & LI_IR_FLAG_FLOAT) != 0);
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_LOAD;
        ins->dst = t;
        ins->src1 = slot;
        ins->flags = flags;
    }
    return t;
}

static void emit_store(ir_builder *b, int slot, int src, uint8_t flags)
{
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_STORE;
        ins->src1 = slot;
        ins->src2 = src;
        ins->flags = flags;
    }
}

static void emit_move_flags(ir_builder *b, int dst, int src, uint8_t flags)
{
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_MOVE;
        ins->dst = dst;
        ins->src1 = src;
        ins->flags = flags;
    }
}

static void emit_move(ir_builder *b, int dst, int src)
{
    emit_move_flags(b, dst, src, 0);
}

static int emit_unary(ir_builder *b, uint32_t op, int src, uint8_t flags,
                      bool result_float)
{
    int t = new_temp_typed(b, result_float);
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_UNARY;
        ins->dst = t;
        ins->src1 = src;
        ins->imm = op;
        ins->flags = flags;
    }
    return t;
}

static int emit_binary(ir_builder *b, uint32_t op, int lhs, int rhs,
                       uint8_t flags, bool result_float)
{
    int t = new_temp_typed(b, result_float);
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_BINARY;
        ins->dst = t;
        ins->src1 = lhs;
        ins->src2 = rhs;
        ins->imm = op;
        ins->flags = flags;
    }
    return t;
}

static void emit_label(ir_builder *b, int label)
{
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_LABEL;
        ins->dst = label;
    }
}

static void emit_jump(ir_builder *b, int label)
{
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_JUMP;
        ins->dst = label;
    }
}

static void emit_branch(ir_builder *b, li_ir_op op, int cond, int label)
{
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = op;
        ins->src1 = cond;
        ins->dst = label;
    }
}

static void emit_return(ir_builder *b, int value, uint8_t flags)
{
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_RETURN;
        ins->src1 = value;
        ins->flags = flags;
    }
}

/* 中文：标记该函数含 M1 IR 无法降低的语法；调用方必须显式失败，不得静默忽略。 */
/* English: mark that this function contains syntax the M1 IR cannot lower; callers MUST fail explicitly, never silently ignore. */
static void mark_unsupported(ir_builder *b)
{
    b->unsupported = true;
}

static int lower_expr(ir_builder *b, const li_expr *e);

static int lower_call(ir_builder *b, const li_expr *e)
{
    int *args = NULL;
    if (e->u.call.arg_count != 0) {
        args = (int *)li_arena_calloc(b->arena, e->u.call.arg_count,
                                      sizeof(int), _Alignof(int));
        if (args == NULL) {
            b->oom = true;
            return new_temp(b);
        }
    }
    for (size_t i = 0; i < e->u.call.arg_count; i++) {
        args[i] = lower_expr(b, e->u.call.args[i]);
    }
    bool ret_float = type_is_f64(e->type) || type_is_f32(e->type);
    if (!ret_float && e->u.call.fn_index >= 0 &&
        (size_t)e->u.call.fn_index < b->program->fn_count) {
        const li_type *crt =
            b->program->fns[e->u.call.fn_index].return_type;
        ret_float = type_is_f64(crt) || type_is_f32(crt);
    }
    int t = new_temp_typed(b, ret_float);
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_CALL;
        ins->dst = t;
        ins->flags = ret_float ? type_flags(e->type) : 0;
        if (ret_float && ins->flags == 0) {
            ins->flags = LI_IR_FLAG_FLOAT;
        }
        /* 中文：@bilingual 别名调用在 IR 中规范化为目标函数规范名，保证内联/优化按名解析一致。 */
        /* English: @bilingual alias calls are canonicalized to the callee's canonical name in IR so inlining/optimization name lookup stays consistent. */
        if (e->u.call.fn_index >= 0 &&
            (size_t)e->u.call.fn_index < b->program->fn_count) {
            const li_fn *callee = &b->program->fns[e->u.call.fn_index];
            ins->callee = callee->name;
            ins->callee_len = (uint32_t)callee->len;
        } else {
            ins->callee = e->u.call.name;
            ins->callee_len = e->u.call.len;
        }
        ins->arg_count = (int)e->u.call.arg_count;
        ins->args = args;
    }
    return t;
}

static int lower_expr(ir_builder *b, const li_expr *e)
{
    if (e == NULL) {
        return emit_const(b, 0);
    }
    switch (e->kind) {
    case LI_EXPR_INT:
        return emit_const(b, (uint32_t)e->u.int_value);
    case LI_EXPR_BOOL:
        return emit_const(b, e->u.bool_value ? 1u : 0u);
    case LI_EXPR_FLOAT: {
        uint8_t fl = type_flags(e->type);
        if ((fl & LI_IR_FLAG_F32) != 0) {
            float fv = (float)e->u.float_value;
            uint32_t fb = 0;
            memcpy(&fb, &fv, sizeof(fb));
            return emit_fconst(b, (uint64_t)fb, fl);
        }
        uint64_t bits = 0;
        memcpy(&bits, &e->u.float_value, sizeof(bits));
        return emit_fconst(b, bits, fl);
    }
    case LI_EXPR_IDENT:
        return emit_load(b, e->u.ident.slot,
                         slot_is_float(b, e->u.ident.slot)
                             ? type_flags(e->type)
                             : 0);
    case LI_EXPR_UNARY: {
        const li_type *ot = e->u.unary.operand->type;
        uint8_t fl = type_flags(ot);
        if ((fl & LI_IR_FLAG_FLOAT) != 0 &&
            e->u.unary.op != LI_TT_MINUS) {
            mark_unsupported(b);
        }
        int v = lower_expr(b, e->u.unary.operand);
        return emit_unary(b, (uint32_t)e->u.unary.op, v, fl,
                          type_is_f64(e->type) || type_is_f32(e->type));
    }
    case LI_EXPR_BINARY: {
        int op = e->u.binary.op;
        if (op == LI_TT_AMPAMP || op == LI_TT_PIPEPIPE) {
            int rhs_label = new_label(b);
            int end_label = new_label(b);
            int t = new_temp(b);
            int lhs = lower_expr(b, e->u.binary.lhs);
            if (op == LI_TT_AMPAMP) {
                emit_branch(b, LI_IR_JUMP_IF_FALSE, lhs, rhs_label);
            } else {
                emit_branch(b, LI_IR_JUMP_IF_TRUE, lhs, rhs_label);
            }
            int rhs = lower_expr(b, e->u.binary.rhs);
            emit_move(b, t, rhs);
            emit_jump(b, end_label);
            emit_label(b, rhs_label);
            int zero = emit_const(b, op == LI_TT_AMPAMP ? 0u : 1u);
            emit_move(b, t, zero);
            emit_label(b, end_label);
            return t;
        }
        uint8_t fl = type_flags(e->u.binary.lhs->type);
        if ((fl & LI_IR_FLAG_FLOAT) != 0 && op == LI_TT_PERCENT) {
            mark_unsupported(b);
        }
        int lhs = lower_expr(b, e->u.binary.lhs);
        int rhs = lower_expr(b, e->u.binary.rhs);
        return emit_binary(b, (uint32_t)op, lhs, rhs, fl,
                           type_is_f64(e->type) || type_is_f32(e->type));
    }
    case LI_EXPR_CALL:
        return lower_call(b, e);
    case LI_EXPR_ASSIGN: {
        uint8_t fl = type_flags(e->u.assign.value->type);
        int value = lower_expr(b, e->u.assign.value);
        if (e->u.assign.target->kind == LI_EXPR_IDENT) {
            emit_store(b, e->u.assign.target->u.ident.slot, value, fl);
        } else if (e->u.assign.target->kind == LI_EXPR_FIELD &&
                   e->u.assign.target->u.field.base != NULL &&
                   e->u.assign.target->u.field.base->kind == LI_EXPR_IDENT) {
            int slot = e->u.assign.target->u.field.base->u.ident.slot +
                       (int)e->u.assign.target->u.field.field_index;
            emit_store(b, slot, value, fl);
        } else if (e->u.assign.target->kind == LI_EXPR_INDEX &&
                   e->u.assign.target->u.index.base != NULL &&
                   e->u.assign.target->u.index.base->kind == LI_EXPR_IDENT &&
                   e->u.assign.target->u.index.index != NULL) {
            int base_slot = e->u.assign.target->u.index.base->u.ident.slot;
            const li_type *at = e->u.assign.target->u.index.base->type;
            if (at == NULL || at->kind != LI_TK_ARRAY) {
                mark_unsupported(b);
            } else if (e->u.assign.target->u.index.index->kind == LI_EXPR_INT) {
                int slot = base_slot +
                           (int)e->u.assign.target->u.index.index->u.int_value;
                emit_store(b, slot, value, fl);
            } else {
                int idx = lower_expr(b, e->u.assign.target->u.index.index);
                for (uint64_t k = 0; k < at->array_len; k++) {
                    int kv = emit_const(b, (uint32_t)k);
                    int cond = emit_binary(b, (uint32_t)LI_TT_EQEQ, idx, kv,
                                           0, false);
                    int next = new_label(b);
                    emit_branch(b, LI_IR_JUMP_IF_FALSE, cond, next);
                    emit_store(b, base_slot + (int)k, value, fl);
                    emit_label(b, next);
                }
            }
        }
        return value;
    }
    /* 中文：以下 M2 语法超出 M1 IR 能力，显式标记由调用方失败，不得静默生成常量。 */
    /* English: the following M2 syntax exceeds M1 IR capability; mark explicitly so callers fail instead of silently emitting constants. */
    case LI_EXPR_CHAR:
    case LI_EXPR_BORROW:
    case LI_EXPR_DEREF:
    case LI_EXPR_TUPLE:
    case LI_EXPR_STRUCT_LIT:
    case LI_EXPR_ARRAY:
        mark_unsupported(b);
        return emit_const(b, 0);
    case LI_EXPR_INDEX: {
        if (e->u.index.base == NULL ||
            e->u.index.base->kind != LI_EXPR_IDENT ||
            e->u.index.index == NULL) {
            mark_unsupported(b);
            return emit_const(b, 0);
        }
        int base_slot = e->u.index.base->u.ident.slot;
        const li_type *at = e->u.index.base->type;
        if (at == NULL || at->kind != LI_TK_ARRAY) {
            mark_unsupported(b);
            return emit_const(b, 0);
        }
        uint8_t fl = type_flags(e->type);
        if (e->u.index.index->kind == LI_EXPR_INT) {
            int slot = base_slot + (int)e->u.index.index->u.int_value;
            return emit_load(b, slot, fl);
        }
        int idx = lower_expr(b, e->u.index.index);
        int result = (fl & LI_IR_FLAG_FLOAT) != 0
                         ? emit_fconst(b, 0, fl)
                         : emit_const(b, 0);
        int end_label = new_label(b);
        for (uint64_t k = 0; k < at->array_len; k++) {
            int kv = emit_const(b, (uint32_t)k);
            int cond = emit_binary(b, (uint32_t)LI_TT_EQEQ, idx, kv, 0,
                                   false);
            int next = new_label(b);
            emit_branch(b, LI_IR_JUMP_IF_FALSE, cond, next);
            int v = emit_load(b, base_slot + (int)k, fl);
            emit_move_flags(b, result, v, fl);
            emit_jump(b, end_label);
            emit_label(b, next);
        }
        emit_label(b, end_label);
        return result;
    }
    case LI_EXPR_FIELD: {
        int slot = 0;
        if (lower_field_slot(b, e, &slot)) {
            return emit_load(b, slot, type_flags(e->type));
        }
        mark_unsupported(b);
        return emit_const(b, 0);
    }
    }
    mark_unsupported(b);
    return emit_const(b, 0);
}

static void lower_block(ir_builder *b, const li_block *block);

/* 中文：IR 子集仅支持 i32/bool/() 签名与非泛型函数；其余显式标记 unsupported。 */
/* English: The IR subset supports only i32/bool/() signatures and non-generic functions; everything else is explicitly marked unsupported. */
static bool ir_basic_type(const li_type *t)
{
    return t != NULL && (t->kind == LI_TK_UNIT || t->kind == LI_TK_I32 ||
                         t->kind == LI_TK_BOOL || t->kind == LI_TK_F64 ||
                         t->kind == LI_TK_F32);
}

static bool ir_signature_supported(const li_fn *fn)
{
    if (fn->type_param_count != 0 || !ir_basic_type(fn->return_type)) {
        return false;
    }
    for (size_t i = 0; i < fn->param_count; i++) {
        if (!ir_basic_type(fn->params[i].type)) {
            return false;
        }
    }
    return true;
}

static bool lower_struct_lit_into(ir_builder *b, const li_expr *lit,
                                  int base_slot)
{
    if (lit == NULL || lit->kind != LI_EXPR_STRUCT_LIT) {
        return false;
    }
    const li_struct_def *sd = find_struct_ir(
        b->program, lit->u.struct_lit.name, lit->u.struct_lit.len);
    if (sd == NULL) {
        return false;
    }
    size_t off = 0;
    for (size_t fi = 0; fi < sd->field_count; fi++) {
        li_expr *val = NULL;
        for (uint32_t k = 0; k < lit->u.struct_lit.count; k++) {
            if (lit->u.struct_lit.field_lens[k] == sd->fields[fi].len &&
                memcmp(lit->u.struct_lit.field_names[k], sd->fields[fi].name,
                       sd->fields[fi].len) == 0) {
                val = lit->u.struct_lit.values[k];
                break;
            }
        }
        if (val == NULL) {
            return false;
        }
        const li_type *ft = sd->fields[fi].type;
        if (ft != NULL && ft->kind == LI_TK_STRUCT) {
            if (!lower_struct_lit_into(b, val, base_slot + (int)off)) {
                return false;
            }
            off += ir_struct_flat_size_depth(
                b->program,
                find_struct_ir(b->program, ft->param_name, ft->param_len), 1);
        } else {
            uint8_t ffl = type_flags(ft);
            int slot = base_slot + (int)off;
            if (slot >= 0 && slot < b->local_count) {
                b->local_float[slot] =
                    (ffl & LI_IR_FLAG_FLOAT) != 0 ? 1u : 0u;
            }
            int v = lower_expr(b, val);
            emit_store(b, slot, v, ffl);
            off++;
        }
    }
    return true;
}

static void lower_stmt(ir_builder *b, const li_stmt *s)
{
    switch (s->kind) {
    case LI_STMT_LET: {
        if (s->u.let.init != NULL &&
            s->u.let.init->kind == LI_EXPR_ARRAY) {
            const li_type *lt = s->u.let.declared_type != NULL
                                    ? s->u.let.declared_type
                                    : s->u.let.init->type;
            if (lt == NULL || lt->kind != LI_TK_ARRAY) {
                mark_unsupported(b);
                break;
            }
            for (uint32_t ai = 0; ai < s->u.let.init->u.array.count; ai++) {
                uint8_t afl = type_flags(lt->elem);
                int slot = s->u.let.slot + (int)ai;
                if (slot >= 0 && slot < b->local_count) {
                    b->local_float[slot] =
                        (afl & LI_IR_FLAG_FLOAT) != 0 ? 1u : 0u;
                }
                int v = lower_expr(b, s->u.let.init->u.array.items[ai]);
                emit_store(b, slot, v, afl);
            }
            break;
        }
        if (s->u.let.init != NULL &&
            s->u.let.init->kind == LI_EXPR_STRUCT_LIT) {
            if (!lower_struct_lit_into(b, s->u.let.init, s->u.let.slot)) {
                mark_unsupported(b);
            }
            break;
        }
        const li_type *lt = s->u.let.declared_type != NULL
                                ? s->u.let.declared_type
                                : (s->u.let.init != NULL
                                       ? s->u.let.init->type
                                       : NULL);
        uint8_t fl = type_flags(lt);
        if (s->u.let.slot >= 0 && s->u.let.slot < b->local_count) {
            b->local_float[s->u.let.slot] =
                (fl & LI_IR_FLAG_FLOAT) != 0 ? 1u : 0u;
        }
        int value = lower_expr(b, s->u.let.init);
        emit_store(b, s->u.let.slot, value, fl);
        break;
    }
    case LI_STMT_RETURN: {
        uint8_t fl = s->u.ret.value == NULL
                         ? 0
                         : type_flags(s->u.ret.value->type);
        int value = s->u.ret.value == NULL
                        ? -1
                        : lower_expr(b, s->u.ret.value);
        emit_return(b, value, fl);
        break;
    }
    case LI_STMT_EXPR:
        (void)lower_expr(b, s->u.expr.value);
        break;
    case LI_STMT_IF: {
        int cond = lower_expr(b, s->u.if_stmt.cond);
        int else_label = new_label(b);
        int end_label = new_label(b);
        emit_branch(b, LI_IR_JUMP_IF_FALSE, cond, else_label);
        lower_block(b, s->u.if_stmt.then_block);
        emit_jump(b, end_label);
        emit_label(b, else_label);
        if (s->u.if_stmt.else_block != NULL) {
            lower_block(b, s->u.if_stmt.else_block);
        }
        emit_label(b, end_label);
        break;
    }
    case LI_STMT_WHILE: {
        int start_label = new_label(b);
        int end_label = new_label(b);
        emit_label(b, start_label);
        int cond = lower_expr(b, s->u.while_stmt.cond);
        emit_branch(b, LI_IR_JUMP_IF_FALSE, cond, end_label);
        if (b->loop_depth < IR_LOOP_MAX) {
            b->loops[b->loop_depth].break_label = end_label;
            b->loops[b->loop_depth].continue_label = start_label;
        }
        b->loop_depth++;
        lower_block(b, s->u.while_stmt.body);
        if (b->loop_depth > 0) {
            b->loop_depth--;
        }
        emit_jump(b, start_label);
        emit_label(b, end_label);
        break;
    }
    case LI_STMT_LOOP: {
        int start_label = new_label(b);
        int end_label = new_label(b);
        emit_label(b, start_label);
        if (b->loop_depth < IR_LOOP_MAX) {
            b->loops[b->loop_depth].break_label = end_label;
            b->loops[b->loop_depth].continue_label = start_label;
        }
        b->loop_depth++;
        lower_block(b, s->u.loop_stmt.body);
        if (b->loop_depth > 0) {
            b->loop_depth--;
        }
        emit_jump(b, start_label);
        emit_label(b, end_label);
        break;
    }
    case LI_STMT_BREAK:
        if (b->loop_depth > 0 && b->loop_depth <= IR_LOOP_MAX) {
            emit_jump(b, b->loops[b->loop_depth - 1].break_label);
        }
        break;
    case LI_STMT_CONTINUE:
        if (b->loop_depth > 0 && b->loop_depth <= IR_LOOP_MAX) {
            emit_jump(b, b->loops[b->loop_depth - 1].continue_label);
        }
        break;
    case LI_STMT_UNSAFE:
        /* 中文：unsafe 块对 IR 透明，直接降低其内部语句。 */
        /* English: unsafe blocks are transparent to IR; lower their inner statements directly. */
        lower_block(b, s->u.unsafe_stmt.body);
        break;
    }
}

static void lower_block(ir_builder *b, const li_block *block)
{
    if (block == NULL) {
        return;
    }
    for (size_t i = 0; i < block->stmt_count; i++) {
        lower_stmt(b, block->stmts[i]);
    }
}

bool li_ir_lower(const li_program *program, int entry_fn, li_arena *arena,
                 li_ir_module *out)
{
    if (program == NULL || arena == NULL || out == NULL) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    out->entry_fn = entry_fn;
    out->fn_count = program->fn_count;
    if (program->fn_count != 0) {
        out->fns = (li_ir_function *)li_arena_calloc(
            arena, program->fn_count, sizeof(li_ir_function),
            _Alignof(li_ir_function));
        if (out->fns == NULL) {
            out->oom = true;
            return false;
        }
    }
    for (size_t i = 0; i < program->fn_count; i++) {
        const li_fn *src = &program->fns[i];
        ir_builder b;
        memset(&b, 0, sizeof(b));
        b.arena = arena;
        b.program = program;
        b.local_count = src->local_count;
        if (src->local_count > 0) {
            b.local_float = (uint8_t *)calloc((size_t)src->local_count, 1);
            if (b.local_float == NULL) {
                out->oom = true;
                return false;
            }
            for (size_t pi = 0; pi < src->param_count; pi++) {
                int ps = src->params[pi].slot;
                if (ps >= 0 && ps < src->local_count &&
                    (type_is_f64(src->params[pi].type) ||
                     type_is_f32(src->params[pi].type))) {
                    b.local_float[ps] = 1u;
                }
            }
        }
        if (!ir_signature_supported(src)) {
            mark_unsupported(&b);
        }
        lower_block(&b, &src->body);
        if (b.oom) {
            free(b.insns);
            free(b.temp_float);
            free(b.local_float);
            out->oom = true;
            return false;
        }
        if (b.unsupported) {
            out->unsupported = true;
        }
        li_ir_function *dst = &out->fns[i];
        dst->name = src->name;
        dst->name_len = src->len;
        dst->return_type = src->return_type;
        if (b.count != 0) {
            /* 中文：按最终指令数精确分配 arena 内存并复制，随后释放构建期堆缓冲。 */
            /* English: Allocate the exact final instruction count in the arena, copy, and free the build-time heap buffer. */
            li_ir_insn *insns = (li_ir_insn *)li_arena_calloc(
                arena, b.count, sizeof(li_ir_insn), _Alignof(li_ir_insn));
            if (insns == NULL) {
                free(b.insns);
                out->oom = true;
                return false;
            }
            memcpy(insns, b.insns, b.count * sizeof(li_ir_insn));
            dst->insns = insns;
        } else {
            dst->insns = NULL;
        }
        dst->insn_count = b.count;
        dst->temp_count = b.next_temp;
        dst->label_count = b.next_label;
        if (b.local_count > 0 && b.local_float != NULL) {
            uint8_t *lf = (uint8_t *)li_arena_calloc(
                arena, (size_t)b.local_count, 1, 1);
            if (lf == NULL) {
                free(b.insns);
                free(b.temp_float);
                free(b.local_float);
                out->oom = true;
                return false;
            }
            memcpy(lf, b.local_float, (size_t)b.local_count);
            dst->local_float = lf;
        }
        if (b.next_temp > 0 && b.temp_float != NULL) {
            uint8_t *tf = (uint8_t *)li_arena_calloc(
                arena, (size_t)b.next_temp, 1, 1);
            if (tf == NULL) {
                free(b.insns);
                free(b.temp_float);
                free(b.local_float);
                out->oom = true;
                return false;
            }
            memcpy(tf, b.temp_float, (size_t)b.next_temp);
            dst->temp_float = tf;
        }
        free(b.insns);
        free(b.temp_float);
        free(b.local_float);
    }
    return true;
}

/* 中文：类型文本（M1 子集：i32/bool/()）。 */
/* English: Type text (M1 subset: i32/bool/()). */
static const char *type_name(const li_type *t)
{
    if (t == NULL) {
        return "error";
    }
    switch (t->kind) {
    case LI_TK_UNIT: return "()";
    case LI_TK_I32: return "i32";
    case LI_TK_BOOL: return "bool";
    default: return "error";
    }
}

static const char *unary_name(uint32_t op)
{
    switch (op) {
    case LI_TT_MINUS: return "neg";
    case LI_TT_BANG: return "not";
    default: return "?";
    }
}

static const char *binary_name(uint32_t op)
{
    switch (op) {
    case LI_TT_PLUS: return "add";
    case LI_TT_MINUS: return "sub";
    case LI_TT_STAR: return "mul";
    case LI_TT_SLASH: return "sdiv";
    case LI_TT_PERCENT: return "srem";
    case LI_TT_EQEQ: return "eq";
    case LI_TT_NE: return "ne";
    case LI_TT_LT: return "lt";
    case LI_TT_LE: return "le";
    case LI_TT_GT: return "gt";
    case LI_TT_GE: return "ge";
    default: return "?";
    }
}

static bool append_fmt(li_buf *out, const char *fmt, ...)
{
    char tmp[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n < 0) {
        return false;
    }
    if ((size_t)n >= sizeof(tmp)) {
        n = (int)sizeof(tmp) - 1;
    }
    return li_buf_append(out, tmp, (size_t)n);
}

bool li_ir_dump(const li_ir_module *module, li_buf *out)
{
    if (module == NULL || out == NULL) {
        return false;
    }
    for (size_t i = 0; i < module->fn_count; i++) {
        const li_ir_function *fn = &module->fns[i];
        if (!append_fmt(out, "%sfn %.*s() -> %s {\n",
                        (int)i == module->entry_fn ? "@entry " : "",
                        (int)fn->name_len, fn->name,
                        type_name(fn->return_type))) {
            return false;
        }
        for (size_t j = 0; j < fn->insn_count; j++) {
            const li_ir_insn *in = &fn->insns[j];
            bool ok = true;
            switch (in->op) {
            case LI_IR_CONST:
                ok = append_fmt(out, "  t%d = const %u\n", in->dst, in->imm);
                break;
            case LI_IR_FCONST: {
                double dv = 0.0;
                memcpy(&dv, &in->fimm, sizeof(dv));
                ok = append_fmt(out, "  t%d = fconst %.17g\n", in->dst, dv);
                break;
            }
            case LI_IR_LOAD:
                ok = append_fmt(out, "  t%d = load s%d\n", in->dst, in->src1);
                break;
            case LI_IR_STORE:
                ok = append_fmt(out, "  store s%d, t%d\n", in->src1, in->src2);
                break;
            case LI_IR_MOVE:
                ok = append_fmt(out, "  t%d = move t%d\n", in->dst, in->src1);
                break;
            case LI_IR_UNARY:
                ok = append_fmt(out, "  t%d = %s t%d\n", in->dst,
                                unary_name(in->imm), in->src1);
                break;
            case LI_IR_BINARY:
                ok = append_fmt(out, "  t%d = %s t%d, t%d\n", in->dst,
                                binary_name(in->imm), in->src1, in->src2);
                break;
            case LI_IR_CALL:
                ok = append_fmt(out, "  t%d = call %.*s(", in->dst,
                                (int)in->callee_len, in->callee);
                for (int a = 0; ok && a < in->arg_count; a++) {
                    ok = append_fmt(out, "%st%d", a == 0 ? "" : ", ",
                                    in->args[a]);
                }
                if (ok) {
                    ok = li_buf_append(out, ")\n", 2);
                }
                break;
            case LI_IR_LABEL:
                ok = append_fmt(out, "L%d:\n", in->dst);
                break;
            case LI_IR_JUMP:
                ok = append_fmt(out, "  jump L%d\n", in->dst);
                break;
            case LI_IR_JUMP_IF_FALSE:
                ok = append_fmt(out, "  jump_if_false t%d, L%d\n", in->src1,
                                in->dst);
                break;
            case LI_IR_JUMP_IF_TRUE:
                ok = append_fmt(out, "  jump_if_true t%d, L%d\n", in->src1,
                                in->dst);
                break;
            case LI_IR_RETURN:
                if (in->src1 < 0) {
                    ok = li_buf_append(out, "  ret\n", 6);
                } else {
                    ok = append_fmt(out, "  ret t%d\n", in->src1);
                }
                break;
            }
            if (!ok) {
                return false;
            }
        }
        if (!append_fmt(out, "}\n")) {
            return false;
        }
    }
    return true;
}

bool li_ir_module_has_float(const li_ir_module *module)
{
    if (module == NULL) {
        return false;
    }
    for (size_t i = 0; i < module->fn_count; i++) {
        const li_ir_function *fn = &module->fns[i];
        for (size_t j = 0; j < fn->insn_count; j++) {
            if (fn->insns[j].op == LI_IR_FCONST ||
                (fn->insns[j].flags & LI_IR_FLAG_FLOAT) != 0) {
                return true;
            }
        }
        if (fn->return_type != NULL &&
            (fn->return_type->kind == LI_TK_F64 ||
             fn->return_type->kind == LI_TK_F32)) {
            return true;
        }
    }
    return false;
}
