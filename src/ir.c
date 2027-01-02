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

static int new_temp(ir_builder *b)
{
    return b->next_temp++;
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

static int emit_load(ir_builder *b, int slot)
{
    int t = new_temp(b);
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_LOAD;
        ins->dst = t;
        ins->src1 = slot;
    }
    return t;
}

static void emit_store(ir_builder *b, int slot, int src)
{
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_STORE;
        ins->src1 = slot;
        ins->src2 = src;
    }
}

static void emit_move(ir_builder *b, int dst, int src)
{
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_MOVE;
        ins->dst = dst;
        ins->src1 = src;
    }
}

static int emit_unary(ir_builder *b, uint32_t op, int src)
{
    int t = new_temp(b);
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_UNARY;
        ins->dst = t;
        ins->src1 = src;
        ins->imm = op;
    }
    return t;
}

static int emit_binary(ir_builder *b, uint32_t op, int lhs, int rhs)
{
    int t = new_temp(b);
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_BINARY;
        ins->dst = t;
        ins->src1 = lhs;
        ins->src2 = rhs;
        ins->imm = op;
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

static void emit_return(ir_builder *b, int value)
{
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_RETURN;
        ins->src1 = value;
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
    int t = new_temp(b);
    li_ir_insn *ins = push_insn(b);
    if (ins != NULL) {
        ins->op = LI_IR_CALL;
        ins->dst = t;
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
    case LI_EXPR_IDENT:
        return emit_load(b, e->u.ident.slot);
    case LI_EXPR_UNARY:
        return emit_unary(b, (uint32_t)e->u.unary.op,
                          lower_expr(b, e->u.unary.operand));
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
        int lhs = lower_expr(b, e->u.binary.lhs);
        int rhs = lower_expr(b, e->u.binary.rhs);
        return emit_binary(b, (uint32_t)op, lhs, rhs);
    }
    case LI_EXPR_CALL:
        return lower_call(b, e);
    case LI_EXPR_ASSIGN: {
        int value = lower_expr(b, e->u.assign.value);
        if (e->u.assign.target->kind == LI_EXPR_IDENT) {
            emit_store(b, e->u.assign.target->u.ident.slot, value);
        }
        return value;
    }
    /* 中文：以下 M2 语法超出 M1 IR 能力，显式标记由调用方失败，不得静默生成常量。 */
    /* English: the following M2 syntax exceeds M1 IR capability; mark explicitly so callers fail instead of silently emitting constants. */
    case LI_EXPR_FLOAT:
    case LI_EXPR_CHAR:
    case LI_EXPR_BORROW:
    case LI_EXPR_DEREF:
    case LI_EXPR_TUPLE:
    case LI_EXPR_ARRAY:
    case LI_EXPR_INDEX:
    case LI_EXPR_FIELD:
        mark_unsupported(b);
        return emit_const(b, 0);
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
                         t->kind == LI_TK_BOOL);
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

static void lower_stmt(ir_builder *b, const li_stmt *s)
{
    switch (s->kind) {
    case LI_STMT_LET: {
        int value = lower_expr(b, s->u.let.init);
        emit_store(b, s->u.let.slot, value);
        break;
    }
    case LI_STMT_RETURN:
        emit_return(b, s->u.ret.value == NULL ? -1
                                               : lower_expr(b, s->u.ret.value));
        break;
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
        if (!ir_signature_supported(src)) {
            mark_unsupported(&b);
        }
        lower_block(&b, &src->body);
        if (b.oom) {
            free(b.insns);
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
        free(b.insns);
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
