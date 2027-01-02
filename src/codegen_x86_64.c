/* 中文：x86_64 Linux 原生后端：将 M1 子集 IR 降至自研目标对象（32 位 i32/bool 槽位、栈传参内部约定）。 */
/* English: x86_64 Linux native backend: lower M1-subset IR to a self-built object (32-bit i32/bool slots, internal stack-argument convention). */
#include "li/x86_64.h"

#include "li/lexer.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    li_object *obj;
    const li_program *program;
    const li_ir_module *module;
    int *fn_symbols;
    size_t fn_count;
    bool oom;
} x64_builder;

typedef struct {
    size_t disp_offset;
    uint32_t target_label;
} x64_fixup;

typedef struct {
    x64_fixup *items;
    size_t count;
    size_t cap;
    bool oom;
} x64_fixups;

static bool basic_type(const li_type *t)
{
    return t != NULL && (t->kind == LI_TK_UNIT || t->kind == LI_TK_I32 ||
                         t->kind == LI_TK_BOOL);
}

static bool signature_supported(const li_fn *fn)
{
    if (fn->type_param_count != 0 || !basic_type(fn->return_type)) {
        return false;
    }
    for (size_t i = 0; i < fn->param_count; i++) {
        if (!basic_type(fn->params[i].type)) {
            return false;
        }
    }
    return true;
}

static void emit_raw(x64_builder *b, const uint8_t *bytes, size_t len)
{
    if (b->oom) {
        return;
    }
    if (len > UINT32_MAX || b->obj->text.len > UINT32_MAX - len ||
        !li_object_append_text(b->obj, bytes, len)) {
        b->oom = true;
    }
}

static void emit_u8(x64_builder *b, uint8_t value)
{
    emit_raw(b, &value, 1);
}

static void emit_u32(x64_builder *b, uint32_t value)
{
    uint8_t bytes[4];
    bytes[0] = (uint8_t)(value & 0xFFu);
    bytes[1] = (uint8_t)((value >> 8) & 0xFFu);
    bytes[2] = (uint8_t)((value >> 16) & 0xFFu);
    bytes[3] = (uint8_t)((value >> 24) & 0xFFu);
    emit_raw(b, bytes, sizeof(bytes));
}

static void emit_i32(x64_builder *b, int32_t value)
{
    emit_u32(b, (uint32_t)value);
}

static int32_t local_disp(int slot)
{
    return -4 * (slot + 1);
}

static int32_t temp_disp(int local_count, int temp)
{
    return -4 * (local_count + temp + 1);
}

/* 中文：movl disp32(%rbp), %eax。 / English: movl disp32(%rbp), %eax. */
static void emit_load_rbp_eax(x64_builder *b, int32_t disp)
{
    static const uint8_t op[] = {0x8B, 0x85};
    emit_raw(b, op, sizeof(op));
    emit_i32(b, disp);
}

/* 中文：movl disp32(%rbp), %ecx。 / English: movl disp32(%rbp), %ecx. */
static void emit_load_rbp_ecx(x64_builder *b, int32_t disp)
{
    static const uint8_t op[] = {0x8B, 0x8D};
    emit_raw(b, op, sizeof(op));
    emit_i32(b, disp);
}

/* 中文：movl %eax, disp32(%rbp)。 / English: movl %eax, disp32(%rbp). */
static void emit_store_eax_rbp(x64_builder *b, int32_t disp)
{
    static const uint8_t op[] = {0x89, 0x85};
    emit_raw(b, op, sizeof(op));
    emit_i32(b, disp);
}

/* 中文：movl imm32, disp32(%rbp)。 / English: movl imm32, disp32(%rbp). */
static void emit_store_imm_rbp(x64_builder *b, int32_t disp, uint32_t imm)
{
    static const uint8_t op[] = {0xC7, 0x85};
    emit_raw(b, op, sizeof(op));
    emit_i32(b, disp);
    emit_u32(b, imm);
}

/* 中文：movl %eax, disp32(%rsp)。 / English: movl %eax, disp32(%rsp). */
static void emit_store_eax_rsp(x64_builder *b, uint32_t disp)
{
    static const uint8_t op[] = {0x89, 0x84, 0x24};
    emit_raw(b, op, sizeof(op));
    emit_u32(b, disp);
}

static void emit_stack_adjust(x64_builder *b, bool subtract, uint32_t amount)
{
    if (amount == 0) {
        return;
    }
    static const uint8_t sub_op[] = {0x48, 0x81, 0xEC};
    static const uint8_t add_op[] = {0x48, 0x81, 0xC4};
    if (subtract) {
        emit_raw(b, sub_op, sizeof(sub_op));
    } else {
        emit_raw(b, add_op, sizeof(add_op));
    }
    emit_u32(b, amount);
}

static void fixup_push(x64_fixups *fixups, size_t disp_offset,
                       uint32_t target_label)
{
    if (fixups->oom) {
        return;
    }
    if (fixups->count == fixups->cap) {
        size_t new_cap = fixups->cap == 0 ? 16 : fixups->cap * 2;
        if (new_cap < fixups->cap ||
            new_cap > SIZE_MAX / sizeof(x64_fixup)) {
            fixups->oom = true;
            return;
        }
        x64_fixup *grown = (x64_fixup *)realloc(
            fixups->items, new_cap * sizeof(x64_fixup));
        if (grown == NULL) {
            fixups->oom = true;
            return;
        }
        fixups->items = grown;
        fixups->cap = new_cap;
    }
    fixups->items[fixups->count].disp_offset = disp_offset;
    fixups->items[fixups->count].target_label = target_label;
    fixups->count++;
}

static int find_function_x64(const li_program *program, const char *name,
                             size_t len)
{
    for (size_t i = 0; i < program->fn_count; i++) {
        const li_fn *fn = &program->fns[i];
        if (fn->len == len &&
            (len == 0 || memcmp(fn->name, name, len) == 0)) {
            return (int)i;
        }
    }
    return -1;
}

static bool temp_ok(int temp, int temp_count)
{
    return temp >= 0 && temp < temp_count;
}

static bool emit_binary_op(x64_builder *b, uint32_t op)
{
    switch (op) {
    case LI_TT_PLUS:
        emit_u8(b, 0x01);
        emit_u8(b, 0xC8); /* 中文：add eax, ecx。 / English: add eax, ecx. */
        return true;
    case LI_TT_MINUS:
        emit_u8(b, 0x29);
        emit_u8(b, 0xC8); /* 中文：sub eax, ecx。 / English: sub eax, ecx. */
        return true;
    case LI_TT_STAR:
        emit_u8(b, 0x0F);
        emit_u8(b, 0xAF);
        emit_u8(b, 0xC1); /* 中文：imul eax, ecx。 / English: imul eax, ecx. */
        return true;
    case LI_TT_SLASH:
        emit_u8(b, 0x99); /* 中文：cdq（符号扩展到 edx:eax）。 / English: cdq (sign-extend eax into edx:eax). */
        emit_u8(b, 0xF7);
        emit_u8(b, 0xF9); /* 中文：idiv ecx，商在 eax。 / English: idiv ecx, quotient in eax. */
        return true;
    case LI_TT_PERCENT:
        emit_u8(b, 0x99);
        emit_u8(b, 0xF7);
        emit_u8(b, 0xF9);
        emit_u8(b, 0x89);
        emit_u8(b, 0xD0); /* 中文：mov eax, edx，余数在 eax。 / English: mov eax, edx, remainder in eax. */
        return true;
    default:
        break;
    }
    uint8_t setcc = 0;
    switch (op) {
    case LI_TT_EQEQ: setcc = 0x94; break;
    case LI_TT_NE: setcc = 0x95; break;
    case LI_TT_LT: setcc = 0x9C; break;
    case LI_TT_LE: setcc = 0x9E; break;
    case LI_TT_GT: setcc = 0x9F; break;
    case LI_TT_GE: setcc = 0x9D; break;
    default: return false;
    }
    emit_u8(b, 0x39);
    emit_u8(b, 0xC8); /* 中文：cmp eax, ecx，比较左操作数 eax 与右操作数 ecx。 / English: cmp eax, ecx, compare left eax with right ecx. */
    emit_u8(b, 0x0F);
    emit_u8(b, setcc);
    emit_u8(b, 0xC0); /* 中文：setcc al，按条件码写入字节。 / English: setcc al, write byte from condition code. */
    emit_u8(b, 0x0F);
    emit_u8(b, 0xB6);
    emit_u8(b, 0xC0); /* 中文：movzbl al, eax，零扩展为 32 位。 / English: movzbl al, eax, zero-extend to 32 bits. */
    return true;
}

static bool emit_function(x64_builder *b, size_t fn_index)
{
    const li_program *program = b->program;
    const li_ir_function *irfn = &b->module->fns[fn_index];
    const li_fn *src = &program->fns[fn_index];
    int local_count = src->local_count;
    int temp_count = irfn->temp_count;
    int label_count = irfn->label_count;
    if (local_count < 0 || temp_count < 0 || label_count < 0) {
        return false;
    }
    size_t total_slots = (size_t)local_count + (size_t)temp_count;
    if (total_slots > (1u << 20)) {
        return false;
    }
    size_t frame_bytes = (total_slots * 4u + 15u) & ~(size_t)15u;
    if (frame_bytes > (size_t)INT32_MAX) {
        return false;
    }

    /* 中文：函数间按 16 字节对齐，便于审计机器码边界。 */
    /* English: Align functions to 16 bytes for auditable machine-code boundaries. */
    while ((b->obj->text.len % 16u) != 0) {
        emit_u8(b, 0x90);
    }
    if (b->oom || b->obj->text.len > UINT32_MAX) {
        return false;
    }
    uint32_t fn_start = (uint32_t)b->obj->text.len;
    b->obj->symbols[b->fn_symbols[fn_index]].offset = fn_start;

    uint32_t *label_offsets =
        (uint32_t *)malloc((size_t)(label_count + 1) * sizeof(uint32_t));
    if (label_offsets == NULL) {
        b->oom = true;
        return false;
    }
    for (int i = 0; i <= label_count; i++) {
        label_offsets[i] = UINT32_MAX;
    }
    uint32_t ret_label = (uint32_t)label_count;
    x64_fixups fixups = {0};

    /* 中文：序言 push rbp; mov rbp, rsp; sub rsp, frame。 */
    /* English: Prologue push rbp; mov rbp, rsp; sub rsp, frame. */
    emit_u8(b, 0x55);
    static const uint8_t mov_rbp_rsp[] = {0x48, 0x89, 0xE5};
    emit_raw(b, mov_rbp_rsp, sizeof(mov_rbp_rsp));
    emit_stack_adjust(b, true, (uint32_t)frame_bytes);
    if (src->return_type != NULL && src->return_type->kind == LI_TK_UNIT) {
        static const uint8_t xor_eax[] = {0x31, 0xC0};
        emit_raw(b, xor_eax, sizeof(xor_eax));
    }
    for (size_t i = 0; i < src->param_count; i++) {
        int slot = src->params[i].slot;
        if (slot < 0 || slot >= local_count) {
            free(label_offsets);
            free(fixups.items);
            return false;
        }
        /* 中文：栈上传参布局 [rbp+16+8*i]，写入局部槽位。 */
        /* English: Stack argument layout [rbp+16+8*i], stored into the local slot. */
        emit_load_rbp_eax(b, (int32_t)(16 + 8 * (int)i));
        emit_store_eax_rbp(b, local_disp(slot));
    }

    for (size_t idx = 0; idx < irfn->insn_count && !b->oom; idx++) {
        const li_ir_insn *in = &irfn->insns[idx];
        switch (in->op) {
        case LI_IR_CONST:
            if (!temp_ok(in->dst, temp_count)) {
                goto fail;
            }
            emit_store_imm_rbp(b, temp_disp(local_count, in->dst), in->imm);
            break;
        case LI_IR_LOAD:
            if (!temp_ok(in->dst, temp_count) ||
                in->src1 < 0 || in->src1 >= local_count) {
                goto fail;
            }
            emit_load_rbp_eax(b, local_disp(in->src1));
            emit_store_eax_rbp(b, temp_disp(local_count, in->dst));
            break;
        case LI_IR_STORE:
            if (in->src1 < 0 || in->src1 >= local_count ||
                !temp_ok(in->src2, temp_count)) {
                goto fail;
            }
            emit_load_rbp_eax(b, temp_disp(local_count, in->src2));
            emit_store_eax_rbp(b, local_disp(in->src1));
            break;
        case LI_IR_MOVE:
            if (!temp_ok(in->dst, temp_count) ||
                !temp_ok(in->src1, temp_count)) {
                goto fail;
            }
            emit_load_rbp_eax(b, temp_disp(local_count, in->src1));
            emit_store_eax_rbp(b, temp_disp(local_count, in->dst));
            break;
        case LI_IR_UNARY:
            if (!temp_ok(in->dst, temp_count) ||
                !temp_ok(in->src1, temp_count)) {
                goto fail;
            }
            emit_load_rbp_eax(b, temp_disp(local_count, in->src1));
            if (in->imm == LI_TT_MINUS) {
                emit_u8(b, 0xF7);
                emit_u8(b, 0xD8); /* 中文：neg eax。 / English: neg eax. */
            } else if (in->imm == LI_TT_BANG) {
                emit_u8(b, 0x85);
                emit_u8(b, 0xC0); /* 中文：test eax, eax。 / English: test eax, eax. */
                emit_u8(b, 0x0F);
                emit_u8(b, 0x94);
                emit_u8(b, 0xC0); /* 中文：sete al。 / English: sete al. */
                emit_u8(b, 0x0F);
                emit_u8(b, 0xB6);
                emit_u8(b, 0xC0); /* 中文：movzbl al, eax。 / English: movzbl al, eax. */
            } else {
                goto fail;
            }
            emit_store_eax_rbp(b, temp_disp(local_count, in->dst));
            break;
        case LI_IR_BINARY:
            if (!temp_ok(in->dst, temp_count) ||
                !temp_ok(in->src1, temp_count) ||
                !temp_ok(in->src2, temp_count)) {
                goto fail;
            }
            if (in->imm == LI_TT_AMPAMP || in->imm == LI_TT_PIPEPIPE) {
                goto fail;
            }
            emit_load_rbp_eax(b, temp_disp(local_count, in->src1));
            emit_load_rbp_ecx(b, temp_disp(local_count, in->src2));
            if (!emit_binary_op(b, in->imm)) {
                goto fail;
            }
            emit_store_eax_rbp(b, temp_disp(local_count, in->dst));
            break;
        case LI_IR_CALL: {
            if (in->arg_count < 0 || in->arg_count > 8 ||
                (in->arg_count > 0 && in->args == NULL) ||
                in->callee == NULL || !temp_ok(in->dst, temp_count)) {
                goto fail;
            }
            int callee = find_function_x64(program, in->callee,
                                           in->callee_len);
            if (callee < 0 || (size_t)callee >= b->fn_count) {
                goto fail;
            }
            for (int a = 0; a < in->arg_count; a++) {
                if (!temp_ok(in->args[a], temp_count)) {
                    goto fail;
                }
            }
            uint32_t arg_bytes = (uint32_t)((uint32_t)in->arg_count * 8u);
            uint32_t area = (arg_bytes + 15u) & ~15u;
            emit_stack_adjust(b, true, area);
            for (int a = 0; a < in->arg_count; a++) {
                emit_load_rbp_eax(b, temp_disp(local_count, in->args[a]));
                emit_store_eax_rsp(b, (uint32_t)a * 8u);
            }
            if (b->oom || b->obj->text.len > UINT32_MAX - 5u) {
                goto fail;
            }
            emit_u8(b, 0xE8);
            size_t disp_pos = b->obj->text.len;
            emit_u32(b, 0);
            if (li_object_add_reloc(b->obj, (uint32_t)disp_pos,
                                    (uint32_t)b->fn_symbols[callee],
                                    LI_RELOC_X86_64_PC32, -4) < 0) {
                b->oom = true;
                goto fail;
            }
            emit_stack_adjust(b, false, area);
            emit_store_eax_rbp(b, temp_disp(local_count, in->dst));
            break;
        }
        case LI_IR_LABEL:
            if (in->dst < 0 || in->dst >= label_count ||
                label_offsets[in->dst] != UINT32_MAX) {
                goto fail;
            }
            if (b->obj->text.len > UINT32_MAX) {
                goto fail;
            }
            label_offsets[in->dst] = (uint32_t)b->obj->text.len;
            break;
        case LI_IR_JUMP:
            if (in->dst < 0 || in->dst >= label_count ||
                b->obj->text.len > UINT32_MAX - 5u) {
                goto fail;
            }
            emit_u8(b, 0xE9);
            fixup_push(&fixups, b->obj->text.len, (uint32_t)in->dst);
            emit_u32(b, 0);
            break;
        case LI_IR_JUMP_IF_FALSE:
        case LI_IR_JUMP_IF_TRUE:
            if (!temp_ok(in->src1, temp_count) ||
                in->dst < 0 || in->dst >= label_count ||
                b->obj->text.len > UINT32_MAX - 8u) {
                goto fail;
            }
            emit_load_rbp_eax(b, temp_disp(local_count, in->src1));
            emit_u8(b, 0x85);
            emit_u8(b, 0xC0); /* 中文：test eax, eax。 / English: test eax, eax. */
            emit_u8(b, 0x0F);
            emit_u8(b, in->op == LI_IR_JUMP_IF_FALSE ? 0x84 : 0x85);
            fixup_push(&fixups, b->obj->text.len, (uint32_t)in->dst);
            emit_u32(b, 0);
            break;
        case LI_IR_RETURN:
            if (in->src1 >= 0 && !temp_ok(in->src1, temp_count)) {
                goto fail;
            }
            if (in->src1 < 0) {
                static const uint8_t xor_eax[] = {0x31, 0xC0};
                emit_raw(b, xor_eax, sizeof(xor_eax));
            } else {
                emit_load_rbp_eax(b, temp_disp(local_count, in->src1));
            }
            if (b->obj->text.len > UINT32_MAX - 5u) {
                goto fail;
            }
            emit_u8(b, 0xE9);
            fixup_push(&fixups, b->obj->text.len, ret_label);
            emit_u32(b, 0);
            break;
        default:
            goto fail;
        }
    }
    if (b->oom || fixups.oom || b->obj->text.len > UINT32_MAX - 2u) {
        goto fail;
    }
    label_offsets[ret_label] = (uint32_t)b->obj->text.len;
    emit_u8(b, 0xC9); /* 中文：leave（恢复 rsp/rbp）。 / English: leave (restore rsp/rbp). */
    emit_u8(b, 0xC3); /* 中文：ret。 / English: ret. */
    if (b->oom) {
        goto fail;
    }
    for (size_t i = 0; i < fixups.count; i++) {
        uint32_t target_label = fixups.items[i].target_label;
        if (target_label > ret_label ||
            label_offsets[target_label] == UINT32_MAX) {
            goto fail;
        }
        size_t disp_off = fixups.items[i].disp_offset;
        size_t next = disp_off + 4u;
        if (disp_off > b->obj->text.len || next > b->obj->text.len) {
            goto fail;
        }
        int64_t delta = (int64_t)label_offsets[target_label] -
                        (int64_t)next;
        if (delta < INT32_MIN || delta > INT32_MAX) {
            goto fail;
        }
        uint32_t value = (uint32_t)(int32_t)delta;
        b->obj->text.data[disp_off + 0] = (uint8_t)(value & 0xFFu);
        b->obj->text.data[disp_off + 1] = (uint8_t)((value >> 8) & 0xFFu);
        b->obj->text.data[disp_off + 2] = (uint8_t)((value >> 16) & 0xFFu);
        b->obj->text.data[disp_off + 3] = (uint8_t)((value >> 24) & 0xFFu);
    }
    free(label_offsets);
    free(fixups.items);
    return !b->oom;

fail:
    free(label_offsets);
    free(fixups.items);
    return false;
}

bool li_x86_64_codegen_object(const li_program *program,
                              const li_ir_module *module, li_object *out)
{
    if (program == NULL || module == NULL || out == NULL) {
        return false;
    }
    li_object_init(out, LI_OBJ_ARCH_X86_64);
    if (module->oom || module->unsupported ||
        module->fn_count != program->fn_count ||
        module->entry_fn < 0 ||
        (size_t)module->entry_fn >= program->fn_count) {
        li_object_free(out);
        return false;
    }
    x64_builder b;
    memset(&b, 0, sizeof(b));
    b.obj = out;
    b.program = program;
    b.module = module;
    b.fn_count = program->fn_count;
    if (program->fn_count != 0) {
        b.fn_symbols =
            (int *)calloc(program->fn_count, sizeof(int));
        if (b.fn_symbols == NULL) {
            li_object_free(out);
            return false;
        }
    }
    for (size_t i = 0; i < program->fn_count; i++) {
        const li_fn *fn = &program->fns[i];
        if (!signature_supported(fn)) {
            goto fail;
        }
        int sym = li_object_add_symbol(out, fn->name, fn->len,
                                       LI_OBJ_BIND_GLOBAL,
                                       LI_OBJ_SEC_TEXT, 0);
        if (sym < 0) {
            goto fail;
        }
        b.fn_symbols[i] = sym;
    }
    for (size_t i = 0; i < program->fn_count; i++) {
        if (!emit_function(&b, i)) {
            goto fail;
        }
        if (b.oom) {
            goto fail;
        }
    }
    free(b.fn_symbols);
    return true;

fail:
    free(b.fn_symbols);
    li_object_free(out);
    return false;
}
