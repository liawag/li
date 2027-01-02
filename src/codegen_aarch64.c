/* 中文：AArch64 Linux 自研后端：直接生成 ELF64 可执行映像与机器码。 */
/* English: Self-built AArch64 Linux backend: directly emits ELF64 executable images and machine code. */
#include "li/codegen.h"

#include <stdlib.h>
#include <string.h>

#include "li/base.h"
#include "li/lexer.h"

#define ELF_BASE 0x400000u
#define ELF_HDR_SIZE 64u
#define ELF_PHDR_SIZE 56u
#define ELF_CODE_OFFSET (ELF_HDR_SIZE + ELF_PHDR_SIZE)

/* 中文：AArch64 条件码。 / English: AArch64 condition codes. */
#define COND_EQ 0u
#define COND_NE 1u
#define COND_GE 10u
#define COND_LT 11u
#define COND_GT 12u
#define COND_LE 13u

static uint32_t invert_cond(uint32_t cond)
{
    switch (cond) {
    case COND_EQ: return COND_NE;
    case COND_NE: return COND_EQ;
    case COND_GE: return COND_LT;
    case COND_LT: return COND_GE;
    case COND_GT: return COND_LE;
    case COND_LE: return COND_GT;
    default: return cond ^ 1u;
    }
}

typedef struct {
    size_t pos;             /* 中文：待回填指令在代码缓冲区中的字节偏移。 / English: byte offset of the instruction to patch. */
    int target_fn;          /* 中文：仅 BL 使用；分支为 -1。 / English: used for BL only; -1 for branches. */
} fixup;

#define CODEGEN_LOOP_MAX 64

typedef struct {
    size_t *breaks;
    size_t break_count;
    size_t break_cap;
    size_t continue_target;
} loop_frame;

typedef struct {
    li_buf *code;
    size_t fn_start[256];
    loop_frame loops[CODEGEN_LOOP_MAX];
    int loop_depth;
    bool oom;
    bool unsupported; /* 中文：程序含 M1 代码生成子集之外的语法，必须显式失败。 / English: program contains syntax outside the M1 codegen subset; must fail explicitly. */
} emitter;

static void emit_insn(emitter *e, uint32_t insn)
{
    uint8_t bytes[4];
    bytes[0] = (uint8_t)(insn & 0xFFu);
    bytes[1] = (uint8_t)((insn >> 8) & 0xFFu);
    bytes[2] = (uint8_t)((insn >> 16) & 0xFFu);
    bytes[3] = (uint8_t)((insn >> 24) & 0xFFu);
    if (!li_buf_append(e->code, bytes, 4)) {
        e->oom = true;
    }
}

static void patch_u32(li_buf *code, size_t pos, uint32_t insn)
{
    if (pos + 4 <= code->len) {
        code->data[pos + 0] = (uint8_t)(insn & 0xFFu);
        code->data[pos + 1] = (uint8_t)((insn >> 8) & 0xFFu);
        code->data[pos + 2] = (uint8_t)((insn >> 16) & 0xFFu);
        code->data[pos + 3] = (uint8_t)((insn >> 24) & 0xFFu);
    }
}

static uint32_t read_u32(const li_buf *code, size_t pos)
{
    return (uint32_t)code->data[pos] | ((uint32_t)code->data[pos + 1] << 8) |
           ((uint32_t)code->data[pos + 2] << 16) |
           ((uint32_t)code->data[pos + 3] << 24);
}

/* 中文：发射立即数载入 w0（32 位）。 / English: Emit immediate load into w0 (32-bit). */
static void emit_mov_w0_imm(emitter *e, uint32_t value)
{
    emit_insn(e, 0x52800000u | ((value & 0xFFFFu) << 5)); /* movz w0, #lo */
    if ((value >> 16) != 0) {
        emit_insn(e, 0x72800000u | (1u << 21) | (((value >> 16) & 0xFFFFu) << 5));
    }
}

/* 中文：发射条件置位 w0（CSET 使用反转条件码）。 / English: Emit conditional set of w0 (CSET uses inverted condition). */
static void emit_cset(emitter *e, uint32_t cond)
{
    emit_insn(e, 0x1A9F07E0u | (invert_cond(cond) << 12));
}

/* 中文：发射对局部槽位的存储（w0 写入槽）。 / English: Emit store of w0 into a local slot. */
static void emit_store_slot(emitter *e, int slot)
{
    int off = -4 * (slot + 1);
    uint32_t imm9 = (uint32_t)(off & 0x1FF);
    emit_insn(e, 0xB8000000u | (imm9 << 12) | (29u << 5) | 0u);
}

static void emit_store_reg_slot(emitter *e, unsigned reg, int slot)
{
    int off = -4 * (slot + 1);
    uint32_t imm9 = (uint32_t)(off & 0x1FF);
    emit_insn(e, 0xB8000000u | (imm9 << 12) | (29u << 5) | reg);
}

static void emit_load_w0_slot(emitter *e, int slot)
{
    int off = -4 * (slot + 1);
    uint32_t imm9 = (uint32_t)(off & 0x1FF);
    emit_insn(e, 0xB8400000u | (imm9 << 12) | (29u << 5) | 0u);
}

static void emit_push_x0(emitter *e)
{
    emit_insn(e, 0xF81F0FE0u); /* str x0, [sp, #-16]! */
}

static void emit_pop_x(emitter *e, unsigned reg)
{
    emit_insn(e, 0xF84107E0u | reg); /* ldr xN, [sp], #16 */
}

static void patch_branch(li_buf *code, size_t pos, size_t target);

static size_t emit_branch_cond(emitter *e, uint32_t cond)
{
    size_t pos = e->code->len;
    emit_insn(e, 0x54000000u | (cond & 0xFu));
    return pos;
}

static size_t emit_branch(emitter *e)
{
    size_t pos = e->code->len;
    emit_insn(e, 0x14000000u);
    return pos;
}

static void loop_push(emitter *e, size_t continue_target)
{
    if (e->loop_depth >= CODEGEN_LOOP_MAX) {
        e->oom = true;
        return;
    }
    loop_frame *f = &e->loops[e->loop_depth++];
    f->breaks = NULL;
    f->break_count = 0;
    f->break_cap = 0;
    f->continue_target = continue_target;
}

static void loop_add_break(emitter *e, size_t pos)
{
    if (e->loop_depth == 0) {
        return;
    }
    loop_frame *f = &e->loops[e->loop_depth - 1];
    if (f->break_count == f->break_cap) {
        size_t new_cap = f->break_cap == 0 ? 8 : f->break_cap * 2;
        size_t *grown = (size_t *)realloc(f->breaks, new_cap * sizeof(size_t));
        if (grown == NULL) {
            e->oom = true;
            return;
        }
        f->breaks = grown;
        f->break_cap = new_cap;
    }
    f->breaks[f->break_count++] = pos;
}

static void loop_pop(emitter *e, size_t end)
{
    if (e->loop_depth == 0) {
        return;
    }
    loop_frame *f = &e->loops[--e->loop_depth];
    for (size_t i = 0; i < f->break_count; i++) {
        patch_branch(e->code, f->breaks[i], end);
    }
    free(f->breaks);
    f->breaks = NULL;
    f->break_count = 0;
    f->break_cap = 0;
}

typedef struct {
    fixup *items;
    size_t count;
    size_t cap;
} fixup_list;

static void fixup_push(fixup_list *list, size_t pos, int target_fn)
{
    if (list->count == list->cap) {
        size_t new_cap = list->cap == 0 ? 16 : list->cap * 2;
        fixup *grown = (fixup *)realloc(list->items, new_cap * sizeof(fixup));
        if (grown == NULL) {
            return;
        }
        list->items = grown;
        list->cap = new_cap;
    }
    list->items[list->count].pos = pos;
    list->items[list->count].target_fn = target_fn;
    list->count++;
}

static void patch_branch_cond(li_buf *code, size_t pos, size_t target)
{
    int delta = (int)(target - pos);
    uint32_t insn = read_u32(code, pos);
    uint32_t imm19 = ((uint32_t)(delta >> 2)) & 0x7FFFFu;
    insn = (insn & ~(0x7FFFFu << 5)) | (imm19 << 5);
    patch_u32(code, pos, insn);
}

static void patch_branch(li_buf *code, size_t pos, size_t target)
{
    int delta = (int)(target - pos);
    uint32_t insn = read_u32(code, pos);
    uint32_t imm26 = ((uint32_t)(delta >> 2)) & 0x03FFFFFFu;
    insn = (insn & 0xFC000000u) | imm26;
    patch_u32(code, pos, insn);
}

static void patch_bl(li_buf *code, size_t pos, size_t target)
{
    int delta = (int)(target - pos);
    uint32_t insn = read_u32(code, pos);
    uint32_t imm26 = ((uint32_t)(delta >> 2)) & 0x03FFFFFFu;
    insn = (insn & 0xFC000000u) | imm26;
    patch_u32(code, pos, insn);
}

static void emit_expr(emitter *e, const li_expr *expr, fixup_list *calls);

static void emit_truthy_branch_false(emitter *e, const li_expr *expr,
                                     fixup_list *calls, size_t *patch_out)
{
    emit_expr(e, expr, calls);
    emit_insn(e, 0x6B1F001Fu); /* cmp w0, wzr */
    *patch_out = emit_branch_cond(e, COND_EQ);
}

static void emit_call(emitter *e, const li_expr *expr, fixup_list *calls)
{
    for (size_t i = 0; i < expr->u.call.arg_count; i++) {
        emit_expr(e, expr->u.call.args[i], calls);
        emit_push_x0(e);
    }
    for (size_t i = expr->u.call.arg_count; i > 0; i--) {
        emit_pop_x(e, (unsigned)(i - 1));
    }
    size_t pos = e->code->len;
    emit_insn(e, 0x94000000u);
    fixup_push(calls, pos, expr->u.call.fn_index);
}

static void emit_expr(emitter *e, const li_expr *expr, fixup_list *calls)
{
    if (expr == NULL) {
        emit_insn(e, 0x52800000u); /* movz w0, #0 */
        return;
    }
    switch (expr->kind) {
    case LI_EXPR_INT:
        emit_mov_w0_imm(e, (uint32_t)expr->u.int_value);
        break;
    case LI_EXPR_BOOL:
        emit_insn(e, expr->u.bool_value ? 0x52800020u : 0x52800000u);
        break;
    case LI_EXPR_IDENT:
        emit_load_w0_slot(e, expr->u.ident.slot);
        break;
    case LI_EXPR_UNARY:
        emit_expr(e, expr->u.unary.operand, calls);
        if (expr->u.unary.op == LI_TT_MINUS) {
            emit_insn(e, 0x4B0003E0u); /* neg w0, w0 */
        } else {
            emit_insn(e, 0x6B1F001Fu); /* cmp w0, wzr */
            emit_cset(e, COND_EQ);
        }
        break;
    case LI_EXPR_BINARY: {
        int op = expr->u.binary.op;
        if (op == LI_TT_AMPAMP || op == LI_TT_PIPEPIPE) {
            size_t jump;
            if (op == LI_TT_AMPAMP) {
                emit_truthy_branch_false(e, expr->u.binary.lhs, calls, &jump);
                emit_expr(e, expr->u.binary.rhs, calls);
                emit_insn(e, 0x6B1F001Fu);
                emit_cset(e, COND_NE); /* cset w0, ne */
                size_t end_jump = emit_branch(e);
                patch_branch_cond(e->code, jump, e->code->len);
                emit_insn(e, 0x52800000u); /* false -> 0 */
                patch_branch(e->code, end_jump, e->code->len);
            } else {
                emit_expr(e, expr->u.binary.lhs, calls);
                emit_insn(e, 0x6B1F001Fu);
                size_t eval_rhs = emit_branch_cond(e, COND_EQ);
                emit_insn(e, 0x52800020u); /* true -> 1 */
                size_t end_jump = emit_branch(e);
                patch_branch_cond(e->code, eval_rhs, e->code->len);
                emit_expr(e, expr->u.binary.rhs, calls);
                emit_insn(e, 0x6B1F001Fu);
                emit_cset(e, COND_NE);
                patch_branch(e->code, end_jump, e->code->len);
            }
            break;
        }
        emit_expr(e, expr->u.binary.lhs, calls);
        emit_push_x0(e);
        emit_expr(e, expr->u.binary.rhs, calls);
        emit_insn(e, 0x2A0003E1u); /* mov w1, w0 */
        emit_pop_x(e, 0);
        switch (op) {
        case LI_TT_PLUS:
            emit_insn(e, 0x0B010000u); /* add w0, w0, w1 */
            break;
        case LI_TT_MINUS:
            emit_insn(e, 0x4B010000u); /* sub w0, w0, w1 */
            break;
        case LI_TT_STAR:
            emit_insn(e, 0x1B017C00u); /* mul w0, w0, w1 */
            break;
        case LI_TT_SLASH:
            emit_insn(e, 0x1AC10C00u); /* sdiv w0, w0, w1 */
            break;
        case LI_TT_PERCENT:
            emit_insn(e, 0x1AC10C02u); /* sdiv w2, w0, w1 */
            emit_insn(e, 0x1B018040u); /* msub w0, w2, w1, w0 */
            break;
        case LI_TT_EQEQ:
            emit_insn(e, 0x6B01001Fu);
            emit_cset(e, COND_EQ);
            break;
        case LI_TT_NE:
            emit_insn(e, 0x6B01001Fu);
            emit_cset(e, COND_NE);
            break;
        case LI_TT_LT:
            emit_insn(e, 0x6B01001Fu);
            emit_cset(e, COND_LT);
            break;
        case LI_TT_LE:
            emit_insn(e, 0x6B01001Fu);
            emit_cset(e, COND_LE);
            break;
        case LI_TT_GT:
            emit_insn(e, 0x6B01001Fu);
            emit_cset(e, COND_GT);
            break;
        case LI_TT_GE:
            emit_insn(e, 0x6B01001Fu);
            emit_cset(e, COND_GE);
            break;
        default:
            emit_insn(e, 0x52800000u);
            break;
        }
        break;
    }
    case LI_EXPR_CALL:
        emit_call(e, expr, calls);
        break;
    case LI_EXPR_ASSIGN:
        emit_expr(e, expr->u.assign.value, calls);
        if (expr->u.assign.target->kind == LI_EXPR_IDENT) {
            emit_store_slot(e, expr->u.assign.target->u.ident.slot);
        }
        break;
    /* 中文：以下 M2 语法超出 M1 代码生成子集，显式标记失败，不得静默生成错误机器码。 */
    /* English: the following M2 syntax exceeds the M1 codegen subset; mark failure explicitly instead of silently emitting wrong machine code. */
    case LI_EXPR_FLOAT:
    case LI_EXPR_CHAR:
    case LI_EXPR_BORROW:
    case LI_EXPR_DEREF:
    case LI_EXPR_TUPLE:
    case LI_EXPR_ARRAY:
    case LI_EXPR_INDEX:
    case LI_EXPR_FIELD:
        e->unsupported = true;
        emit_insn(e, 0x52800000u); /* movz w0, #0（占位，随后整体失败）。 / placeholder; whole build fails afterwards. */
        break;
    }
}

typedef struct {
    size_t pos;
} return_fixup;

static void emit_block(emitter *e, const li_block *block, fixup_list *calls,
                       return_fixup **rets, size_t *ret_count, size_t *ret_cap);

static void return_push(return_fixup **rets, size_t *count, size_t *cap,
                        size_t pos)
{
    if (*count == *cap) {
        size_t new_cap = *cap == 0 ? 8 : *cap * 2;
        return_fixup *grown = (return_fixup *)realloc(
            *rets, new_cap * sizeof(return_fixup));
        if (grown == NULL) {
            return;
        }
        *rets = grown;
        *cap = new_cap;
    }
    (*rets)[(*count)++].pos = pos;
}

static void emit_stmt(emitter *e, const li_stmt *stmt, fixup_list *calls,
                      return_fixup **rets, size_t *ret_count, size_t *ret_cap)
{
    switch (stmt->kind) {
    case LI_STMT_LET:
        emit_expr(e, stmt->u.let.init, calls);
        emit_store_slot(e, stmt->u.let.slot);
        break;
    case LI_STMT_RETURN:
        emit_expr(e, stmt->u.ret.value, calls);
        return_push(rets, ret_count, ret_cap, emit_branch(e));
        break;
    case LI_STMT_EXPR:
        emit_expr(e, stmt->u.expr.value, calls);
        break;
    case LI_STMT_IF: {
        size_t jump_else;
        emit_truthy_branch_false(e, stmt->u.if_stmt.cond, calls, &jump_else);
        emit_block(e, stmt->u.if_stmt.then_block, calls, rets, ret_count,
                   ret_cap);
        if (stmt->u.if_stmt.else_block != NULL) {
            size_t jump_end = emit_branch(e);
            patch_branch_cond(e->code, jump_else, e->code->len);
            emit_block(e, stmt->u.if_stmt.else_block, calls, rets, ret_count,
                       ret_cap);
            patch_branch(e->code, jump_end, e->code->len);
        } else {
            patch_branch_cond(e->code, jump_else, e->code->len);
        }
        break;
    }
    case LI_STMT_WHILE: {
        size_t start = e->code->len;
        size_t jump_end;
        emit_truthy_branch_false(e, stmt->u.while_stmt.cond, calls, &jump_end);
        loop_push(e, start);
        emit_block(e, stmt->u.while_stmt.body, calls, rets, ret_count,
                   ret_cap);
        size_t back = emit_branch(e);
        patch_branch(e->code, back, start);
        size_t end = e->code->len;
        patch_branch_cond(e->code, jump_end, end);
        loop_pop(e, end);
        break;
    }
    case LI_STMT_LOOP: {
        size_t start = e->code->len;
        loop_push(e, start);
        emit_block(e, stmt->u.loop_stmt.body, calls, rets, ret_count,
                   ret_cap);
        size_t back = emit_branch(e);
        patch_branch(e->code, back, start);
        size_t end = e->code->len;
        loop_pop(e, end);
        break;
    }
    case LI_STMT_BREAK: {
        size_t pos = emit_branch(e);
        loop_add_break(e, pos);
        break;
    }
    case LI_STMT_CONTINUE: {
        size_t pos = emit_branch(e);
        if (e->loop_depth > 0) {
            patch_branch(e->code, pos,
                         e->loops[e->loop_depth - 1].continue_target);
        }
        break;
    }
    case LI_STMT_UNSAFE:
        /* 中文：unsafe 块对代码生成透明，直接生成其内部语句。 */
        /* English: unsafe blocks are transparent to codegen; emit their inner statements directly. */
        emit_block(e, stmt->u.unsafe_stmt.body, calls, rets, ret_count,
                   ret_cap);
        break;
    }
}

static void emit_block(emitter *e, const li_block *block, fixup_list *calls,
                       return_fixup **rets, size_t *ret_count, size_t *ret_cap)
{
    if (block == NULL) {
        return;
    }
    for (size_t i = 0; i < block->stmt_count; i++) {
        emit_stmt(e, block->stmts[i], calls, rets, ret_count, ret_cap);
    }
}

static void emit_function(emitter *e, const li_program *program, size_t index,
                          fixup_list *calls)
{
    const li_fn *fn = &program->fns[index];
    e->fn_start[index] = e->code->len;
    e->loop_depth = 0;

    /* 中文：序言：保存 x29/x30，建立帧指针，分配局部槽位（16 字节对齐）。 */
    /* English: Prologue: save x29/x30, establish frame pointer, allocate locals (16-byte aligned). */
    emit_insn(e, 0xA9BF7BFDu); /* stp x29, x30, [sp, #-16]! */
    emit_insn(e, 0x910003FDu); /* mov x29, sp */
    uint32_t frame = 0;
    if (fn->local_count > 0) {
        frame = (uint32_t)(((size_t)fn->local_count * 4u + 15u) & ~(size_t)15u);
        emit_insn(e, 0xD10003FFu | (frame << 10)); /* sub sp, sp, #frame */
    }
    /* 中文：把寄存器传入的参数写入各自的局部槽位。 */
    /* English: Spill register-passed parameters into their local slots. */
    for (size_t i = 0; i < fn->param_count; i++) {
        emit_store_reg_slot(e, (unsigned)i, fn->params[i].slot);
    }
    if (fn->return_type == li_ty_unit()) {
        emit_insn(e, 0x52800000u); /* 缺省返回值 0。 / Default return value 0. */
    }

    fixup_list local_calls = {0};
    return_fixup *rets = NULL;
    size_t ret_count = 0;
    size_t ret_cap = 0;
    emit_block(e, &fn->body, &local_calls, &rets, &ret_count, &ret_cap);
    size_t epilogue = e->code->len;
    for (size_t i = 0; i < ret_count; i++) {
        patch_branch(e->code, rets[i].pos, epilogue);
    }
    free(rets);

    emit_insn(e, 0x910003BFu); /* mov sp, x29 */
    emit_insn(e, 0xA8C17BFDu); /* ldp x29, x30, [sp], #16 */
    emit_insn(e, 0xD65F03C0u); /* ret */

    /* 中文：把本函数内的调用修正合并到全局调用表。 */
    /* English: Merge this function's call fixups into the global call table. */
    for (size_t i = 0; i < local_calls.count; i++) {
        fixup_push(calls, local_calls.items[i].pos, local_calls.items[i].target_fn);
    }
    free(local_calls.items);
}

static void put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void put_u64(uint8_t *p, uint64_t v)
{
    put_u32(p, (uint32_t)(v & 0xFFFFFFFFu));
    put_u32(p + 4, (uint32_t)(v >> 32));
}

bool li_codegen_aarch64_linux(const li_program *program, int entry_fn,
                              li_image *out)
{
    if (program == NULL || out == NULL || entry_fn < 0 ||
        (size_t)entry_fn >= program->fn_count) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    if (program->fn_count > 256) {
        /* 中文：试点限制：单文件最多 256 个函数。 / English: Pilot limit: at most 256 functions per file. */
        return false;
    }

    /* 中文：M1 代码生成子集守卫：返回类型只允许 unit/i32/bool，参数只允许
     * i32/bool；超出即显式失败，绝不静默生成错误机器码。 */
    /* English: M1 codegen subset guard: return types limited to unit/i32/bool,
     * params to i32/bool; fail explicitly instead of silently emitting wrong
     * machine code. */
    for (size_t i = 0; i < program->fn_count; i++) {
        const li_fn *fn = &program->fns[i];
        if (fn->type_param_count != 0) {
            /* 中文：泛型函数不在代码生成子集内，显式失败。 / English: Generic functions are outside the codegen subset; fail explicitly. */
            return false;
        }
        li_type_kind ret_kind =
            fn->return_type == NULL ? LI_TK_ERROR : fn->return_type->kind;
        if (ret_kind != LI_TK_UNIT && ret_kind != LI_TK_I32 &&
            ret_kind != LI_TK_BOOL) {
            return false;
        }
        for (size_t j = 0; j < fn->param_count; j++) {
            const li_type *pt = fn->params[j].type;
            li_type_kind pkind = pt == NULL ? LI_TK_ERROR : pt->kind;
            if (pkind != LI_TK_I32 && pkind != LI_TK_BOOL) {
                return false;
            }
        }
    }

    li_buf code;
    li_buf_init(&code);
    emitter e;
    memset(&e, 0, sizeof(e));
    e.code = &code;

    /* 中文：_start：调用入口函数，然后以入口返回值执行 exit_group 系统调用。 */
    /* English: _start: call the entry function, then exit_group with its return value. */
    size_t entry_bl = code.len;
    emit_insn(&e, 0x94000000u);
    emit_insn(&e, 0xD2800BC8u); /* movz x8, #94 (exit_group) */
    emit_insn(&e, 0xD4000001u); /* svc #0 */

    fixup_list calls = {0};
    fixup_push(&calls, entry_bl, entry_fn);

    for (size_t i = 0; i < program->fn_count; i++) {
        emit_function(&e, program, i, &calls);
    }
    if (e.oom || code.oom || e.unsupported) {
        free(calls.items);
        li_buf_free(&code);
        return false;
    }
    for (size_t i = 0; i < calls.count; i++) {
        int target = calls.items[i].target_fn;
        if (target >= 0 && (size_t)target < program->fn_count) {
            patch_bl(&code, calls.items[i].pos, e.fn_start[target]);
        }
    }
    free(calls.items);

    size_t total = ELF_CODE_OFFSET + code.len;
    uint8_t *image = (uint8_t *)calloc(1, total);
    if (image == NULL) {
        li_buf_free(&code);
        out->oom = true;
        return false;
    }

    /* 中文：ELF64 头（小端、AArch64、ET_EXEC）。 */
    /* English: ELF64 header (little-endian, AArch64, ET_EXEC). */
    uint8_t *h = image;
    h[0] = 0x7Fu;
    h[1] = 'E';
    h[2] = 'L';
    h[3] = 'F';
    h[4] = 2; /* ELFCLASS64 */
    h[5] = 1; /* ELFDATA2LSB */
    h[6] = 1; /* EV_CURRENT */
    put_u16(h + 16, 2);        /* e_type = ET_EXEC */
    put_u16(h + 18, 183);      /* e_machine = EM_AARCH64 */
    put_u32(h + 20, 1);        /* e_version */
    put_u64(h + 24, (uint64_t)ELF_BASE + ELF_CODE_OFFSET); /* e_entry */
    put_u64(h + 32, ELF_HDR_SIZE); /* e_phoff */
    put_u64(h + 40, 0);        /* e_shoff */
    put_u32(h + 48, 0);        /* e_flags */
    put_u16(h + 52, ELF_HDR_SIZE); /* e_ehsize */
    put_u16(h + 54, ELF_PHDR_SIZE); /* e_phentsize */
    put_u16(h + 56, 1);        /* e_phnum */
    put_u16(h + 58, 64);       /* e_shentsize */
    put_u16(h + 60, 0);        /* e_shnum */
    put_u16(h + 62, 0);        /* e_shstrndx */

    /* 中文：单个 PT_LOAD 段，覆盖整个映像，可读可执行。 */
    /* English: Single PT_LOAD covering the whole image, readable and executable. */
    uint8_t *ph = image + ELF_HDR_SIZE;
    put_u32(ph + 0, 1);        /* p_type = PT_LOAD */
    put_u32(ph + 4, 5);        /* p_flags = PF_R | PF_X */
    put_u64(ph + 8, 0);        /* p_offset */
    put_u64(ph + 16, ELF_BASE); /* p_vaddr */
    put_u64(ph + 24, ELF_BASE); /* p_paddr */
    put_u64(ph + 32, (uint64_t)total); /* p_filesz */
    put_u64(ph + 40, (uint64_t)total); /* p_memsz */
    put_u64(ph + 48, 0x1000);  /* p_align */

    memcpy(image + ELF_CODE_OFFSET, code.data, code.len);
    li_buf_free(&code);
    out->data = image;
    out->size = total;
    return true;
}

void li_image_free(li_image *image)
{
    if (image == NULL) {
        return;
    }
    free(image->data);
    memset(image, 0, sizeof(*image));
}
