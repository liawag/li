/* 中文：x86_64 Linux 原生后端：将 M1 子集 IR 降至自研目标对象；内部约定保留 rbx/rsi/rdi/r8-r10/r12-r15，热槽位分配到寄存器。 */
/* English: x86_64 Linux native backend: lower M1-subset IR to a self-built object; the internal convention preserves rbx/rsi/rdi/r8-r10/r12-r15 and assigns hot slots to registers. */
#include "li/x86_64.h"

#include "li/ffi.h"
#include "li/lexer.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define X64_SCRATCH_EAX 0
#define X64_SCRATCH_ECX 1
#define X64_MAX_REG_SLOTS 10

typedef struct {
    li_object *obj;
    const li_program *program;
    const li_ir_module *module;
    int *fn_symbols;
    size_t fn_count;
    bool split; /* 中文：按函数拆分对象模式；调用重定位以被调名导入符号解析。 / English: per-function object mode; call relocations resolve via callee-name import symbols. */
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

typedef enum {
    X64_LOC_STACK = 0,
    X64_LOC_REG = 1
} x64_loc_kind;

typedef struct {
    x64_loc_kind kind;
    int reg;
    int32_t disp;
} x64_loc;

typedef struct {
    x64_loc *slots;
    uint8_t *is_float;
    int regs[X64_MAX_REG_SLOTS];
    int reg_count;
    int stack_count;
} x64_alloc;

static bool basic_type(const li_type *t)
{
    return t != NULL && (t->kind == LI_TK_UNIT || t->kind == LI_TK_I32 ||
                         t->kind == LI_TK_BOOL || t->kind == LI_TK_F64 ||
                         t->kind == LI_TK_F32);
}

static bool is_float_type(const li_type *t)
{
    return t != NULL && (t->kind == LI_TK_F64 || t->kind == LI_TK_F32);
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

static void emit_u64(x64_builder *b, uint64_t value)
{
    emit_u32(b, (uint32_t)(value & 0xFFFFFFFFu));
    emit_u32(b, (uint32_t)(value >> 32));
}

/* 中文：按需发出 32 位操作数的 REX 前缀；R 扩展 reg 字段，B 扩展 rm/base 字段。 */
/* English: Emit the REX prefix for 32-bit operands when needed; R extends the reg field and B the rm/base field. */
static void emit_rex(x64_builder *b, bool reg_ext, bool base_ext)
{
    uint8_t rex = (uint8_t)(0x40u | (reg_ext ? 0x04u : 0u) |
                            (base_ext ? 0x01u : 0u));
    if (rex != 0x40u) {
        emit_u8(b, rex);
    }
}

/* 中文：mov dst32, src32（0x89 /r）。 */
/* English: mov dst32, src32 (0x89 /r). */
static void emit_mov_r32_r32(x64_builder *b, int dst, int src)
{
    emit_rex(b, src >= 8, dst >= 8);
    emit_u8(b, 0x89);
    emit_u8(b, (uint8_t)(0xC0u | ((unsigned)(src & 7) << 3) |
                         (unsigned)(dst & 7)));
}

/* 中文：mov dst32, imm32。 */
/* English: mov dst32, imm32. */
static void emit_mov_r32_imm(x64_builder *b, int dst, uint32_t imm)
{
    emit_rex(b, false, dst >= 8);
    emit_u8(b, (uint8_t)(0xB8u + (unsigned)(dst & 7)));
    emit_u32(b, imm);
}

/* 中文：mov dst32, disp32(%rbp)。 */
/* English: mov dst32, disp32(%rbp). */
static void emit_load_rbp_to_reg(x64_builder *b, int dst, int32_t disp)
{
    emit_rex(b, dst >= 8, false);
    emit_u8(b, 0x8B);
    emit_u8(b, (uint8_t)(0x80u | ((unsigned)(dst & 7) << 3) | 5u));
    emit_i32(b, disp);
}

/* 中文：mov src32, disp32(%rbp)。 */
/* English: mov src32, disp32(%rbp). */
static void emit_store_reg_to_rbp(x64_builder *b, int src, int32_t disp)
{
    emit_rex(b, src >= 8, false);
    emit_u8(b, 0x89);
    emit_u8(b, (uint8_t)(0x80u | ((unsigned)(src & 7) << 3) | 5u));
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

/* 中文：mov reg32, disp32(%rsp)；用于调用时直接把参数槽寄存器写入栈参数区。 */
/* English: mov reg32 to disp32(%rsp); writes an argument slot register directly into the stack argument area at calls. */
static void emit_store_reg_rsp(x64_builder *b, int reg, uint32_t disp)
{
    if (reg >= 8) {
        emit_u8(b, 0x44);
    }
    emit_u8(b, 0x89);
    emit_u8(b, (uint8_t)(0x84u | ((unsigned)(reg & 7) << 3)));
    emit_u8(b, 0x24);
    emit_u32(b, disp);
}

/* 中文：32 位寄存器到寄存器算术与比较指令发射辅助。 */
/* English: Emission helpers for 32-bit register-to-register arithmetic and comparison instructions. */
static void emit_alu_r32_r32(x64_builder *b, uint8_t opcode, int dst, int src)
{
    emit_rex(b, src >= 8, dst >= 8);
    emit_u8(b, opcode);
    emit_u8(b, (uint8_t)(0xC0u | ((unsigned)(src & 7) << 3) |
                         (unsigned)(dst & 7)));
}

static void emit_imul_r32_r32(x64_builder *b, int dst, int src)
{
    emit_rex(b, dst >= 8, src >= 8);
    emit_u8(b, 0x0F);
    emit_u8(b, 0xAF);
    emit_u8(b, (uint8_t)(0xC0u | ((unsigned)(dst & 7) << 3) |
                         (unsigned)(src & 7)));
}

/* 中文：32 位立即数算术/比较（ext：0 add、5 sub、7 cmp），imm8 可编码时用 83 短形式。 */
/* English: 32-bit immediate ALU/compare (ext: 0 add, 5 sub, 7 cmp), using the short 83 form when imm8 fits. */
static void emit_alu_r32_imm(x64_builder *b, int ext, int dst, int32_t imm)
{
    emit_rex(b, false, dst >= 8);
    bool short_imm = imm >= -128 && imm <= 127;
    if (short_imm) {
        emit_u8(b, 0x83);
        emit_u8(b, (uint8_t)(0xC0u | ((unsigned)(ext & 7) << 3) |
                             (unsigned)(dst & 7)));
        emit_u8(b, (uint8_t)(int8_t)imm);
    } else {
        emit_u8(b, 0x81);
        emit_u8(b, (uint8_t)(0xC0u | ((unsigned)(ext & 7) << 3) |
                             (unsigned)(dst & 7)));
        emit_u32(b, (uint32_t)imm);
    }
}

static void emit_imul_r32_r32_imm(x64_builder *b, int dst, int src, int32_t imm)
{
    if (imm >= -128 && imm <= 127) {
        emit_rex(b, dst >= 8, src >= 8);
        emit_u8(b, 0x6B);
        emit_u8(b, (uint8_t)(0xC0u | ((unsigned)(dst & 7) << 3) |
                             (unsigned)(src & 7)));
        emit_u8(b, (uint8_t)(int8_t)imm);
    } else {
        emit_rex(b, dst >= 8, src >= 8);
        emit_u8(b, 0x69);
        emit_u8(b, (uint8_t)(0xC0u | ((unsigned)(dst & 7) << 3) |
                             (unsigned)(src & 7)));
        emit_u32(b, (uint32_t)imm);
    }
}

static void emit_test_r32(x64_builder *b, int reg)
{
    emit_rex(b, reg >= 8, reg >= 8);
    emit_u8(b, 0x85);
    emit_u8(b, (uint8_t)(0xC0u | ((unsigned)(reg & 7) << 3) |
                         (unsigned)(reg & 7)));
}

static void emit_neg_r32(x64_builder *b, int reg)
{
    emit_rex(b, false, reg >= 8);
    emit_u8(b, 0xF7);
    emit_u8(b, (uint8_t)(0xD8u | (unsigned)(reg & 7)));
}

/* 中文：setcc + movzx 把条件码零扩展写入 32 位寄存器（0/1），处理 sil/dil 与 r8-r15 的 REX 前缀。 */
/* English: setcc + movzx writes a zero-extended 0/1 condition into a 32-bit register, handling REX prefixes for sil/dil and r8-r15. */
static void emit_setcc_zeroext(x64_builder *b, uint8_t setcc, int reg)
{
    if (reg >= 8) {
        emit_u8(b, 0x41);
    } else if (reg >= 4) {
        emit_u8(b, 0x40);
    }
    emit_u8(b, 0x0F);
    emit_u8(b, setcc);
    emit_u8(b, (uint8_t)(0xC0u | (unsigned)(reg & 7)));
    if (reg >= 8) {
        emit_u8(b, 0x45);
    } else if (reg >= 4) {
        emit_u8(b, 0x40);
    }
    emit_u8(b, 0x0F);
    emit_u8(b, 0xB6);
    emit_u8(b, (uint8_t)(0xC0u | ((unsigned)(reg & 7) << 3) |
                         (unsigned)(reg & 7)));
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

/* 中文：push 64 位通用寄存器，用于保存内部调用约定的非易失寄存器。 */
/* English: Push a 64-bit general register to save a non-volatile register of the internal convention. */
static void emit_push_reg64(x64_builder *b, int reg)
{
    if (reg >= 8) {
        emit_u8(b, 0x41);
    }
    emit_u8(b, (uint8_t)(0x50 + (reg & 7)));
}

/* 中文：pop 64 位通用寄存器。 / English: Pop a 64-bit general register. */
static void emit_pop_reg64(x64_builder *b, int reg)
{
    if (reg >= 8) {
        emit_u8(b, 0x41);
    }
    emit_u8(b, (uint8_t)(0x58 + (reg & 7)));
}

static void emit_load_slot_to_reg(x64_builder *b, const x64_loc *loc,
                                  int dst_reg)
{
    if (loc->kind == X64_LOC_REG) {
        if (loc->reg != dst_reg) {
            emit_mov_r32_r32(b, dst_reg, loc->reg);
        }
    } else {
        emit_load_rbp_to_reg(b, dst_reg, loc->disp);
    }
}

static void emit_store_reg_to_slot(x64_builder *b, const x64_loc *loc,
                                   int src_reg)
{
    if (loc->kind == X64_LOC_REG) {
        if (loc->reg != src_reg) {
            emit_mov_r32_r32(b, loc->reg, src_reg);
        }
    } else {
        emit_store_reg_to_rbp(b, src_reg, loc->disp);
    }
}

/* 中文：在两个槽位之间复制 32 位值，优先使用直接寄存器传送。 */
/* English: Copy a 32-bit value between two slots, preferring direct register moves. */
static void emit_copy_slot(x64_builder *b, const x64_loc *dst,
                           const x64_loc *src)
{
    if (dst->kind == X64_LOC_REG && src->kind == X64_LOC_REG) {
        if (dst->reg != src->reg) {
            emit_mov_r32_r32(b, dst->reg, src->reg);
        }
    } else if (dst->kind == X64_LOC_REG) {
        emit_load_rbp_to_reg(b, dst->reg, src->disp);
    } else if (src->kind == X64_LOC_REG) {
        emit_store_reg_to_rbp(b, src->reg, dst->disp);
    } else {
        emit_load_rbp_to_reg(b, X64_SCRATCH_EAX, src->disp);
        emit_store_reg_to_rbp(b, X64_SCRATCH_EAX, dst->disp);
    }
}

static void emit_store_imm_to_slot(x64_builder *b, const x64_loc *dst,
                                   uint32_t imm)
{
    if (dst->kind == X64_LOC_REG) {
        emit_mov_r32_imm(b, dst->reg, imm);
    } else {
        emit_store_imm_rbp(b, dst->disp, imm);
    }
}

/* 中文：64 位通用寄存器与 XMM 辅助指令（f64 槽位固定位于栈上）。 */
/* English: 64-bit GPR and XMM helper instructions (f64 slots are always stack-resident). */
static void emit_rex_w(x64_builder *b, bool reg_ext, bool base_ext)
{
    uint8_t rex = (uint8_t)(0x48u | (reg_ext ? 0x04u : 0u) |
                            (base_ext ? 0x01u : 0u));
    emit_u8(b, rex);
}

static void emit_mov_r64_imm(x64_builder *b, int reg, uint64_t imm)
{
    emit_rex_w(b, false, reg >= 8);
    emit_u8(b, (uint8_t)(0xB8u + (unsigned)(reg & 7)));
    emit_u64(b, imm);
}

static void emit_load_rbp64_to_reg(x64_builder *b, int reg, int32_t disp)
{
    emit_rex_w(b, reg >= 8, false);
    emit_u8(b, 0x8B);
    emit_u8(b, (uint8_t)(0x85u | ((unsigned)(reg & 7) << 3)));
    emit_i32(b, disp);
}

static void emit_store_reg64_to_rbp(x64_builder *b, int reg, int32_t disp)
{
    emit_rex_w(b, reg >= 8, false);
    emit_u8(b, 0x89);
    emit_u8(b, (uint8_t)(0x85u | ((unsigned)(reg & 7) << 3)));
    emit_i32(b, disp);
}

static void emit_copy_f64_slots(x64_builder *b, int32_t dst_disp,
                                int32_t src_disp)
{
    emit_load_rbp64_to_reg(b, X64_SCRATCH_EAX, src_disp);
    emit_store_reg64_to_rbp(b, X64_SCRATCH_EAX, dst_disp);
}

static void emit_store_f64_imm_slot(x64_builder *b, int32_t disp,
                                    uint64_t bits)
{
    emit_mov_r64_imm(b, X64_SCRATCH_EAX, bits);
    emit_store_reg64_to_rbp(b, X64_SCRATCH_EAX, disp);
}

static void emit_movsd_xmm_from_rbp(x64_builder *b, int xmm, int32_t disp)
{
    emit_u8(b, 0xF2);
    emit_u8(b, 0x0F);
    emit_u8(b, 0x10);
    emit_u8(b, (uint8_t)(0x85u | ((unsigned)(xmm & 7) << 3)));
    emit_i32(b, disp);
}

static void emit_movsd_rbp_from_xmm(x64_builder *b, int32_t disp, int xmm)
{
    emit_u8(b, 0xF2);
    emit_u8(b, 0x0F);
    emit_u8(b, 0x11);
    emit_u8(b, (uint8_t)(0x85u | ((unsigned)(xmm & 7) << 3)));
    emit_i32(b, disp);
}

static void emit_sse_xmm0_xmm1(x64_builder *b, uint8_t opcode)
{
    emit_u8(b, 0xF2);
    emit_u8(b, 0x0F);
    emit_u8(b, opcode);
    emit_u8(b, 0xC1);
}

static void emit_ucomisd_xmm0_xmm1(x64_builder *b)
{
    emit_u8(b, 0x66);
    emit_u8(b, 0x0F);
    emit_u8(b, 0x2E);
    emit_u8(b, 0xC1);
}

static void emit_movss_xmm_from_rbp(x64_builder *b, int xmm, int32_t disp)
{
    emit_u8(b, 0xF3);
    emit_u8(b, 0x0F);
    emit_u8(b, 0x10);
    emit_u8(b, (uint8_t)(0x85u | ((unsigned)(xmm & 7) << 3)));
    emit_i32(b, disp);
}

static void emit_movss_rbp_from_xmm(x64_builder *b, int32_t disp, int xmm)
{
    emit_u8(b, 0xF3);
    emit_u8(b, 0x0F);
    emit_u8(b, 0x11);
    emit_u8(b, (uint8_t)(0x85u | ((unsigned)(xmm & 7) << 3)));
    emit_i32(b, disp);
}

static void emit_sse_ss_xmm0_xmm1(x64_builder *b, uint8_t opcode)
{
    emit_u8(b, 0xF3);
    emit_u8(b, 0x0F);
    emit_u8(b, opcode);
    emit_u8(b, 0xC1);
}

static void emit_ucomiss_xmm0_xmm1(x64_builder *b)
{
    emit_u8(b, 0x0F);
    emit_u8(b, 0x2E);
    emit_u8(b, 0xC1);
}

static bool emit_fcmp_to_eax_typed(x64_builder *b, uint32_t op, bool is_f32)
{
    if (is_f32) {
        emit_ucomiss_xmm0_xmm1(b);
    } else {
        emit_ucomisd_xmm0_xmm1(b);
    }
    switch (op) {
    case LI_TT_EQEQ:
        emit_u8(b, 0x0F); emit_u8(b, 0x94); emit_u8(b, 0xC0);
        emit_u8(b, 0x0F); emit_u8(b, 0x9B); emit_u8(b, 0xC1);
        emit_u8(b, 0x20); emit_u8(b, 0xC8);
        break;
    case LI_TT_NE:
        emit_u8(b, 0x0F); emit_u8(b, 0x95); emit_u8(b, 0xC0);
        emit_u8(b, 0x0F); emit_u8(b, 0x9A); emit_u8(b, 0xC1);
        emit_u8(b, 0x08); emit_u8(b, 0xC8);
        break;
    case LI_TT_LT:
        emit_u8(b, 0x0F); emit_u8(b, 0x92); emit_u8(b, 0xC0);
        emit_u8(b, 0x0F); emit_u8(b, 0x9B); emit_u8(b, 0xC1);
        emit_u8(b, 0x20); emit_u8(b, 0xC8);
        break;
    case LI_TT_LE:
        emit_u8(b, 0x0F); emit_u8(b, 0x96); emit_u8(b, 0xC0);
        emit_u8(b, 0x0F); emit_u8(b, 0x9B); emit_u8(b, 0xC1);
        emit_u8(b, 0x20); emit_u8(b, 0xC8);
        break;
    case LI_TT_GT:
        emit_u8(b, 0x0F); emit_u8(b, 0x97); emit_u8(b, 0xC0);
        break;
    case LI_TT_GE:
        emit_u8(b, 0x0F); emit_u8(b, 0x93); emit_u8(b, 0xC0);
        break;
    default:
        return false;
    }
    emit_u8(b, 0x0F); emit_u8(b, 0xB6); emit_u8(b, 0xC0);
    return true;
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

typedef struct {
    int first;
    int last;
} x64_interval;

/* 中文：记录槽位在指令序列中的读写位置，得到活跃区间 [first, last]。 */
/* English: Record slot read/write positions in the instruction stream to obtain the live interval [first, last]. */
static bool mark_interval(x64_interval *iv, int total_slots, int slot, int pos)
{
    if (slot < 0 || slot >= total_slots) {
        return false;
    }
    if (iv[slot].first == INT_MAX || pos < iv[slot].first) {
        iv[slot].first = pos;
    }
    if (pos > iv[slot].last) {
        iv[slot].last = pos;
    }
    return true;
}

static void bitset_set(uint64_t *bs, int bit)
{
    bs[bit >> 6] |= (uint64_t)1u << (bit & 63);
}

static void bitset_clear(uint64_t *bs, int bit)
{
    bs[bit >> 6] &= ~((uint64_t)1u << (bit & 63));
}

static void bitset_union(uint64_t *dst, const uint64_t *src, size_t words)
{
    for (size_t w = 0; w < words; w++) {
        dst[w] |= src[w];
    }
}

/* 中文：根据指令的读写语义设置 def 与 use：返回 def 槽位号（-1 表示无），use 槽位写入 uses[0..2]，CALL 参数另行处理。 */
/* English: Set def/use bits from instruction semantics: return the def slot id (-1 if none), write use slots into uses[0..2], with CALL arguments handled by the caller. */
static void insn_use_def_sets(const li_ir_insn *in, int local_count,
                              uint64_t *in_bits, uint64_t *def_bits,
                              int *def_slot, int *uses, int *use_count)
{
    int def = -1;
    int uc = 0;
    int us[3] = {-1, -1, -1};
    switch (in->op) {
    case LI_IR_CONST:
        def = local_count + in->dst;
        break;
    case LI_IR_LOAD:
        us[uc++] = in->src1;
        def = local_count + in->dst;
        break;
    case LI_IR_STORE:
        us[uc++] = local_count + in->src2;
        def = in->src1;
        break;
    case LI_IR_MOVE:
    case LI_IR_UNARY:
        us[uc++] = local_count + in->src1;
        def = local_count + in->dst;
        break;
    case LI_IR_BINARY:
        us[uc++] = local_count + in->src1;
        us[uc++] = local_count + in->src2;
        def = local_count + in->dst;
        break;
    case LI_IR_CALL:
        def = local_count + in->dst;
        break;
    case LI_IR_JUMP_IF_FALSE:
    case LI_IR_JUMP_IF_TRUE:
        us[uc++] = local_count + in->src1;
        break;
    case LI_IR_RETURN:
        if (in->src1 >= 0) {
            us[uc++] = local_count + in->src1;
        }
        break;
    case LI_IR_LABEL:
    case LI_IR_JUMP:
    default:
        break;
    }
    if (def_bits != NULL && def >= 0) {
        bitset_set(def_bits, def);
    }
    if (def_slot != NULL) {
        *def_slot = def;
    }
    if (uses != NULL) {
        for (int i = 0; i < uc; i++) {
            uses[i] = us[i];
        }
    }
    if (use_count != NULL) {
        *use_count = uc;
    }
    (void)in_bits;
}

/* 中文：反向数据流不动点活跃分析，构造每个槽位的活跃区间 [first, last]；循环回边携带的活跃变量会覆盖整个循环范围。 */
/* English: Backward dataflow fixed-point liveness analysis building the live interval [first, last] for each slot; loop-carried live values cover the whole loop. */
static bool compute_intervals(const li_ir_function *irfn, const li_fn *src,
                              int local_count, int temp_count,
                              x64_interval *iv)
{
    int total_slots = local_count + temp_count;
    size_t n = irfn->insn_count;
    size_t words = ((size_t)total_slots + 63u) / 64u;
    if (n == 0 || words == 0) {
        for (size_t i = 0; i < src->param_count; i++) {
            if (!mark_interval(iv, total_slots, src->params[i].slot, 0)) {
                return false;
            }
        }
        return true;
    }
    int *label_pos = NULL;
    if (irfn->label_count > 0) {
        label_pos = (int *)malloc((size_t)irfn->label_count * sizeof(int));
        if (label_pos == NULL) {
            return false;
        }
        for (int l = 0; l < irfn->label_count; l++) {
            label_pos[l] = -1;
        }
        for (size_t i = 0; i < n; i++) {
            const li_ir_insn *in = &irfn->insns[i];
            if (in->op == LI_IR_LABEL && in->dst >= 0 &&
                in->dst < irfn->label_count) {
                label_pos[in->dst] = (int)i;
            }
        }
    }
    bool ok = true;
    bool fallback = false;
    /* 中文：超大函数回退为全函数区间（保守但正确），避免活跃位图占用过多内存。 */
    /* English: Huge functions fall back to whole-function intervals (conservative but correct) to bound bitmap memory. */
    if (n > 4000000u || n * words > 4u * 1024u * 1024u) {
        fallback = true;
    }
    if (fallback) {
        for (int s = 0; s < total_slots; s++) {
            iv[s].first = 0;
            iv[s].last = (int)n - 1;
        }
        free(label_pos);
        return true;
    }
    uint64_t *live = (uint64_t *)calloc(n * words, sizeof(uint64_t));
    uint64_t *cur = (uint64_t *)malloc(words * sizeof(uint64_t));
    uint64_t *def_bits = (uint64_t *)malloc(words * sizeof(uint64_t));
    if (live == NULL || cur == NULL || def_bits == NULL) {
        free(label_pos);
        free(live);
        free(cur);
        free(def_bits);
        return false;
    }
    bool changed = true;
    size_t rounds = 0;
    while (changed && ok) {
        changed = false;
        rounds++;
        if (rounds > n + 1u) {
            ok = false;
            break;
        }
        for (long i = (long)n - 1; i >= 0; i--) {
            const li_ir_insn *in = &irfn->insns[i];
            uint64_t *in_row = live + (size_t)i * words;
            memset(cur, 0, words * sizeof(uint64_t));
            if (in->op != LI_IR_RETURN) {
                if (in->op == LI_IR_JUMP || in->op == LI_IR_JUMP_IF_FALSE ||
                    in->op == LI_IR_JUMP_IF_TRUE) {
                    if (in->dst < 0 || in->dst >= irfn->label_count ||
                        label_pos == NULL || label_pos[in->dst] < 0) {
                        ok = false;
                        break;
                    }
                    bitset_union(cur, live + (size_t)label_pos[in->dst] * words,
                                 words);
                }
                if (in->op != LI_IR_JUMP && (size_t)(i + 1) < n) {
                    bitset_union(cur, live + (size_t)(i + 1) * words, words);
                }
            }
            memset(def_bits, 0, words * sizeof(uint64_t));
            int def_slot = -1;
            int uses[3];
            int use_count = 0;
            insn_use_def_sets(in, local_count, NULL, def_bits, &def_slot,
                              uses, &use_count);
            if (def_slot >= 0) {
                bitset_clear(cur, def_slot);
            }
            for (int u = 0; u < use_count; u++) {
                bitset_set(cur, uses[u]);
            }
            if (in->op == LI_IR_CALL) {
                for (int a = 0; a < in->arg_count; a++) {
                    bitset_set(cur, local_count + in->args[a]);
                }
            }
            if (memcmp(cur, in_row, words * sizeof(uint64_t)) != 0) {
                memcpy(in_row, cur, words * sizeof(uint64_t));
                changed = true;
            }
        }
    }
    if (ok) {
        for (size_t i = 0; i < n; i++) {
            const uint64_t *row = live + i * words;
            for (size_t w = 0; w < words; w++) {
                uint64_t bits = row[w];
                while (bits != 0) {
                    int b = 0;
                    while (((bits >> b) & 1u) == 0) {
                        b++;
                    }
                    int slot = (int)(w * 64u) + b;
                    if (slot < total_slots &&
                        !mark_interval(iv, total_slots, slot, (int)i)) {
                        ok = false;
                        break;
                    }
                    bits &= bits - 1u;
                }
                if (!ok) {
                    break;
                }
            }
            if (!ok) {
                break;
            }
            const li_ir_insn *in = &irfn->insns[i];
            int def_slot = -1;
            insn_use_def_sets(in, local_count, NULL, NULL, &def_slot, NULL, NULL);
            if (def_slot >= 0 &&
                !mark_interval(iv, total_slots, def_slot, (int)i)) {
                ok = false;
                break;
            }
        }
    }
    if (ok) {
        for (size_t i = 0; i < src->param_count; i++) {
            if (!mark_interval(iv, total_slots, src->params[i].slot, 0)) {
                ok = false;
                break;
            }
        }
    }
    if (!ok) {
        /* 中文：分析失败（非法跳转目标或迭代不收敛）时返回 false，由调用方终止编译。 */
        /* English: On analysis failure (invalid jump target or non-convergence) return false and let the caller abort compilation. */
    }
    free(label_pos);
    free(live);
    free(cur);
    free(def_bits);
    return ok;
}

typedef struct {
    int s;
    int first;
    int last;
} x64_merge_rec;

static int slot_ref_kind(const li_ir_insn *in, int slot)
{
    if (in->op == LI_IR_LOAD && in->src1 == slot) {
        return 1;
    }
    if (in->op == LI_IR_STORE && in->src1 == slot) {
        return 2;
    }
    return 0;
}

/* 中文：拷贝合并：把只读同一局部寄存器值的 LOAD 临时量，以及只写回该局部槽位的 STORE 临时量，直接别名到该局部槽位的寄存器，省去 mov 中转。 */
static void coalesce_slots(x64_alloc *alloc, const li_ir_function *irfn,
                           int local_count, int temp_count,
                           const x64_interval *iv)
{
    size_t n = irfn->insn_count;
    if (n == 0 || n > 4096 || temp_count <= 0 || local_count <= 0) {
        return;
    }
    int total_slots = local_count + temp_count;
    uint8_t *merged = (uint8_t *)calloc((size_t)total_slots, sizeof(uint8_t));
    x64_merge_rec *recs = (x64_merge_rec *)malloc(
        (size_t)total_slots * sizeof(x64_merge_rec));
    if (merged == NULL || recs == NULL) {
        free(merged);
        free(recs);
        return;
    }
    int rec_count = 0;
    for (size_t idx = 0; idx < n; idx++) {
        const li_ir_insn *in = &irfn->insns[idx];
        if (in->op == LI_IR_LOAD) {
            int s = in->src1;
            int t = local_count + in->dst;
            if (s < 0 || s >= local_count || t < 0 || t >= total_slots ||
                merged[t] || alloc->slots[s].kind != X64_LOC_REG ||
                iv[t].first == INT_MAX || iv[t].first < 0) {
                continue;
            }
            if (iv[s].first > iv[t].first || iv[s].last < iv[t].last ||
                (size_t)iv[t].last >= n) {
                continue;
            }
            bool ok = true;
            for (size_t p = (size_t)iv[t].first + 1;
                 p <= (size_t)iv[t].last && ok; p++) {
                if ((slot_ref_kind(&irfn->insns[p], s) & 2) != 0) {
                    ok = false;
                }
            }
            for (int m = 0; m < rec_count && ok; m++) {
                if (recs[m].s == s &&
                    !(recs[m].last <= iv[t].first ||
                      iv[t].last <= recs[m].first)) {
                    ok = false;
                }
            }
            if (ok) {
                alloc->slots[t] = alloc->slots[s];
                merged[t] = 1;
                recs[rec_count].s = s;
                recs[rec_count].first = iv[t].first;
                recs[rec_count].last = iv[t].last;
                rec_count++;
            }
        } else if (false && in->op == LI_IR_STORE) {
            int s = in->src1;
            int t = local_count + in->src2;
            if (s < 0 || s >= local_count || t < 0 || t >= total_slots ||
                merged[t] || alloc->slots[s].kind != X64_LOC_REG ||
                iv[t].first == INT_MAX || iv[t].first < 0 ||
                iv[t].last != (int)idx) {
                continue;
            }
            if (iv[s].first > iv[t].first || iv[s].last < iv[t].last) {
                continue;
            }
            bool ok = true;
            for (size_t p = (size_t)iv[t].first; p < idx && ok; p++) {
                if (slot_ref_kind(&irfn->insns[p], s) != 0) {
                    ok = false;
                }
            }
            for (int m = 0; m < rec_count && ok; m++) {
                if (recs[m].s == s &&
                    !(recs[m].last <= iv[t].first ||
                      iv[t].last <= recs[m].first)) {
                    ok = false;
                }
            }
            if (ok) {
                alloc->slots[t] = alloc->slots[s];
                merged[t] = 1;
                recs[rec_count].s = s;
                recs[rec_count].first = iv[t].first;
                recs[rec_count].last = iv[t].last;
                rec_count++;
            }
        }
    }
    free(merged);
    free(recs);
}

/* 中文：按活跃区间做线性扫描寄存器分配：10 个内部非易失寄存器供活跃区间重叠的槽位复用，其余溢出到栈槽；寄存器不足时按确定性顺序溢出。 */
/* English: Linear-scan register allocation over live intervals: 10 internal non-volatile registers are reused by slots with overlapping intervals, and the rest spill to stack slots; spills follow a deterministic order. */
static bool alloc_slots(x64_alloc *alloc, const li_ir_function *irfn,
                        const li_fn *src, int local_count, int temp_count,
                        bool restrict_callee_saved)
{
    int total_slots = local_count + temp_count;
    memset(alloc, 0, sizeof(*alloc));
    if (total_slots == 0) {
        return true;
    }
    alloc->slots = (x64_loc *)calloc((size_t)total_slots, sizeof(x64_loc));
    alloc->is_float = (uint8_t *)calloc((size_t)total_slots, 1);
    x64_interval *iv =
        (x64_interval *)malloc((size_t)total_slots * sizeof(x64_interval));
    int *next = (int *)malloc((size_t)total_slots * sizeof(int));
    size_t bucket_count = irfn->insn_count + 1u;
    int *head = (int *)malloc(bucket_count * sizeof(int));
    if (alloc->slots == NULL || alloc->is_float == NULL || iv == NULL ||
        next == NULL || head == NULL) {
        free(alloc->is_float);
        free(alloc->slots);
        free(iv);
        free(next);
        free(head);
        alloc->slots = NULL;
        return false;
    }
    for (int i = 0; i < total_slots; i++) {
        alloc->slots[i].kind = X64_LOC_STACK;
        alloc->slots[i].reg = -1;
        alloc->slots[i].disp = 0;
        iv[i].first = INT_MAX;
        iv[i].last = -1;
        next[i] = -1;
        if (i < local_count && irfn->local_float != NULL) {
            alloc->is_float[i] = irfn->local_float[i];
        } else if (i >= local_count && irfn->temp_float != NULL) {
            alloc->is_float[i] = irfn->temp_float[i - local_count];
        }
    }
    for (size_t i = 0; i < bucket_count; i++) {
        head[i] = -1;
    }
    if (!compute_intervals(irfn, src, local_count, temp_count, iv)) {
        free(alloc->is_float);
        free(alloc->slots);
        free(iv);
        free(next);
        free(head);
        alloc->slots = NULL;
        return false;
    }
    /* 中文：按 first 建桶（同一位置按槽位号升序），避免对槽位数做 O(S^2) 排序。 */
    /* English: Bucket by first index (slot order within a bucket) to avoid O(S^2) sorting over slots. */
    for (int i = total_slots - 1; i >= 0; i--) {
        if (iv[i].first == INT_MAX) {
            continue;
        }
        if (iv[i].first < 0 || (size_t)iv[i].first >= bucket_count) {
            free(alloc->is_float);
            free(alloc->slots);
            free(iv);
            free(next);
            free(head);
            alloc->slots = NULL;
            return false;
        }
        next[i] = head[iv[i].first];
        head[iv[i].first] = i;
    }
    static const int preferred_regs[X64_MAX_REG_SLOTS] = {
        3, 6, 7, 8, 9, 10, 12, 13, 14, 15
    };
    /* 中文：含 C ABI 调用或导出的函数仅分配被调者保存寄存器（SysV 要求 rbx/r12-r15 跨调用保持，且不占用参数寄存器）。 */
    /* English: Functions with C ABI calls or exports allocate only callee-saved registers (SysV requires rbx/r12-r15 preserved across calls and keeps argument registers free). */
    static const int callee_saved_regs[5] = { 3, 12, 13, 14, 15 };
    const int *reg_pool = restrict_callee_saved ? callee_saved_regs
                                                : preferred_regs;
    int reg_pool_count = restrict_callee_saved ? 5 : X64_MAX_REG_SLOTS;
    bool reg_used[X64_MAX_REG_SLOTS];
    bool reg_ever[X64_MAX_REG_SLOTS];
    int reg_last[X64_MAX_REG_SLOTS];
    for (int r = 0; r < X64_MAX_REG_SLOTS; r++) {
        reg_used[r] = false;
        reg_ever[r] = false;
        reg_last[r] = -1;
    }
    int spill_count = 0;
    for (size_t b = 0; b < bucket_count; b++) {
        for (int slot = head[b]; slot >= 0; slot = next[slot]) {
            int chosen = -1;
            if (!alloc->is_float[slot]) {
                for (int r = 0; r < reg_pool_count; r++) {
                    if (reg_used[r] && reg_last[r] < iv[slot].first) {
                        reg_used[r] = false;
                    }
                    if (!reg_used[r] && chosen < 0) {
                        chosen = r;
                    }
                }
            }
            if (chosen >= 0) {
                alloc->slots[slot].kind = X64_LOC_REG;
                alloc->slots[slot].reg = reg_pool[chosen];
                reg_used[chosen] = true;
                reg_ever[chosen] = true;
                reg_last[chosen] = iv[slot].last;
            } else {
                alloc->slots[slot].kind = X64_LOC_STACK;
                alloc->slots[slot].reg = -1;
                alloc->slots[slot].disp = -8 * (spill_count + 1);
                spill_count++;
            }
        }
    }
    /* 中文：从未活跃的槽位不参与发射，但仍给有效栈地址，防御性保持一致性。 */
    /* English: Never-live slots are never emitted, but still receive a valid stack address for defensive consistency. */
    for (int i = 0; i < total_slots; i++) {
        if (iv[i].first == INT_MAX) {
            alloc->slots[i].kind = X64_LOC_STACK;
            alloc->slots[i].reg = -1;
            alloc->slots[i].disp = -8 * (spill_count + 1);
            spill_count++;
        }
    }
    alloc->stack_count = spill_count;
    for (int r = 0; r < reg_pool_count; r++) {
        if (reg_ever[r]) {
            alloc->regs[alloc->reg_count++] = reg_pool[r];
        }
    }
    coalesce_slots(alloc, irfn, local_count, temp_count, iv);
    free(iv);
    free(next);
    free(head);
    return true;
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

/* 中文：扫描函数内每个临时量的定义；仅把“全函数唯一一次定义且为整数常量”的临时量标记为常量（state=1），其余为 state=2。 */
/* English: Scan temporary definitions in a function; mark a temporary as constant (state=1) only when it has exactly one definition in the whole function and that definition is an integer constant, otherwise state=2. */
static bool analyze_temp_consts(const li_ir_function *irfn, int temp_count,
                                uint8_t *state, int32_t *value)
{
    memset(state, 0, (size_t)temp_count);
    for (size_t i = 0; i < irfn->insn_count; i++) {
        const li_ir_insn *in = &irfn->insns[i];
        int dst = -1;
        switch (in->op) {
        case LI_IR_CONST:
        case LI_IR_FCONST:
        case LI_IR_LOAD:
        case LI_IR_MOVE:
        case LI_IR_UNARY:
        case LI_IR_BINARY:
        case LI_IR_CALL:
            dst = in->dst;
            break;
        default:
            break;
        }
        if (dst < 0) {
            continue;
        }
        if (dst >= temp_count) {
            return false;
        }
        if (state[dst] != 0) {
            state[dst] = 2;
            continue;
        }
        if (in->op == LI_IR_CONST) {
            state[dst] = 1;
            value[dst] = (int32_t)in->imm;
        } else {
            state[dst] = 2;
        }
    }
    return true;
}

/* 中文：识别“比较结果仅由紧邻条件跳转使用”的模式，标记跳过比较指令并在跳转处直接发射 cmp+jcc。 */
/* English: Detect "comparison result used only by the immediately following conditional jump" patterns, marking the comparison for omission and emitting cmp+jcc directly at the jump. */
static bool analyze_fusable_branches(const li_ir_function *irfn,
                                     int temp_count, uint8_t *skip_insn,
                                     int *fuse_insn)
{
    size_t n = irfn->insn_count;
    for (size_t i = 0; i < n; i++) {
        fuse_insn[i] = -1;
    }
    if (n == 0 || temp_count <= 0) {
        return true;
    }
    int *reads = (int *)calloc((size_t)temp_count, sizeof(int));
    int *defs = (int *)calloc((size_t)temp_count, sizeof(int));
    if (reads == NULL || defs == NULL) {
        free(reads);
        free(defs);
        return false;
    }
    bool ok = true;
    for (size_t i = 0; i < n && ok; i++) {
        const li_ir_insn *in = &irfn->insns[i];
        switch (in->op) {
        case LI_IR_CONST:
        case LI_IR_LOAD:
        case LI_IR_UNARY:
        case LI_IR_BINARY:
        case LI_IR_CALL:
        case LI_IR_MOVE:
            if (in->dst >= 0 && in->dst < temp_count) {
                defs[in->dst]++;
            } else {
                ok = false;
            }
            break;
        default:
            break;
        }
        switch (in->op) {
        case LI_IR_LOAD:
            break;
        case LI_IR_STORE:
            if (in->src2 >= 0 && in->src2 < temp_count) {
                reads[in->src2]++;
            } else {
                ok = false;
            }
            break;
        case LI_IR_MOVE:
        case LI_IR_UNARY:
        case LI_IR_JUMP_IF_FALSE:
        case LI_IR_JUMP_IF_TRUE:
            if (in->src1 >= 0 && in->src1 < temp_count) {
                reads[in->src1]++;
            } else {
                ok = false;
            }
            break;
        case LI_IR_BINARY:
            if (in->src1 >= 0 && in->src1 < temp_count) {
                reads[in->src1]++;
            } else {
                ok = false;
            }
            if (in->src2 >= 0 && in->src2 < temp_count) {
                reads[in->src2]++;
            } else {
                ok = false;
            }
            break;
        case LI_IR_CALL:
            for (int a = 0; a < in->arg_count; a++) {
                int arg = in->args[a];
                if (arg >= 0 && arg < temp_count) {
                    reads[arg]++;
                } else {
                    ok = false;
                }
            }
            break;
        case LI_IR_RETURN:
            if (in->src1 >= 0) {
                if (in->src1 < temp_count) {
                    reads[in->src1]++;
                } else {
                    ok = false;
                }
            }
            break;
        default:
            break;
        }
    }
    for (size_t i = 1; i < n && ok; i++) {
        const li_ir_insn *in = &irfn->insns[i];
        if (in->op != LI_IR_JUMP_IF_FALSE &&
            in->op != LI_IR_JUMP_IF_TRUE) {
            continue;
        }
        const li_ir_insn *prev = &irfn->insns[i - 1];
        if (prev->op != LI_IR_BINARY ||
            (prev->flags & LI_IR_FLAG_FLOAT) != 0) {
            continue;
        }
        switch (prev->imm) {
        case LI_TT_EQEQ:
        case LI_TT_NE:
        case LI_TT_LT:
        case LI_TT_LE:
        case LI_TT_GT:
        case LI_TT_GE:
            break;
        default:
            continue;
        }
        int cond = in->src1;
        if (cond < 0 || cond >= temp_count || prev->dst != cond) {
            continue;
        }
        if (reads[cond] != 1 || defs[cond] != 1) {
            continue;
        }
        int c1 = prev->src1;
        int c2 = prev->src2;
        if (c1 < 0 || c1 >= temp_count || c2 < 0 || c2 >= temp_count) {
            continue;
        }
        skip_insn[i - 1] = 1;
        fuse_insn[i] = (int)(i - 1);
    }
    free(reads);
    free(defs);
    return ok;
}

/* 中文：用 64 位有符号高位乘法（magic = ceil(2^64/d)）加符号修正，将正整型常量除数的有符号除法/取模替换为无除法序列；结果写入 eax。 */
/* English: Replace signed divide/modulo by a positive constant divisor with a division-free sequence using a signed 64-bit high multiply (magic = ceil(2^64/d)) plus sign fixup; result goes to eax. */
static void emit_divmod_const(x64_builder *b, bool want_rem, uint32_t divisor,
                              const x64_loc *src)
{
    if (divisor == 2u) {
        /* 中文：除数为 2 时 magic 为 2^63（有符号溢出），改用 (x + (x<0)) >> 1 移位序列。 */
        /* English: For divisor 2 the magic is 2^63 (signed overflow), so use the (x + (x<0)) >> 1 shift sequence. */
        static const uint8_t xor_eax[] = {0x31, 0xC0};
        if (want_rem) {
            if (src->kind == X64_LOC_REG) {
                emit_mov_r32_r32(b, 11, src->reg);
                emit_mov_r32_r32(b, 0, src->reg);
            } else {
                emit_load_rbp_to_reg(b, 11, src->disp);
                emit_mov_r32_r32(b, 0, 11);
            }
        } else if (src->kind == X64_LOC_REG) {
            emit_mov_r32_r32(b, 0, src->reg);
        } else {
            emit_load_rbp_to_reg(b, 0, src->disp);
        }
        static const uint8_t div2[] = {0x89, 0xC1, 0xC1, 0xE9, 0x1F, 0x01, 0xC8, 0xD1, 0xF8};
        emit_raw(b, div2, sizeof(div2));
        if (want_rem) {
            static const uint8_t imul_ecx_eax[] = {0x69, 0xC8};
            emit_raw(b, imul_ecx_eax, sizeof(imul_ecx_eax));
            emit_u32(b, 2u);
            emit_mov_r32_r32(b, 0, 11);
            static const uint8_t sub_eax_ecx[] = {0x29, 0xC8};
            emit_raw(b, sub_eax_ecx, sizeof(sub_eax_ecx));
        }
        (void)xor_eax;
        return;
    }
    uint64_t magic = UINT64_MAX / (uint64_t)divisor + 1u;
    static const uint8_t movsxd_rax_eax[] = {0x48, 0x63, 0xC0};
    if (src->kind == X64_LOC_REG) {
        emit_u8(b, src->reg >= 8 ? 0x49 : 0x48);
        emit_u8(b, 0x63);
        emit_u8(b, (uint8_t)(0xC0u | (unsigned)(src->reg & 7)));
    } else {
        emit_load_rbp_to_reg(b, X64_SCRATCH_EAX, src->disp);
        emit_raw(b, movsxd_rax_eax, sizeof(movsxd_rax_eax));
    }
    static const uint8_t movabs_rcx[] = {0x48, 0xB9};
    emit_raw(b, movabs_rcx, sizeof(movabs_rcx));
    emit_u64(b, magic);
    static const uint8_t imul_rcx[] = {0x48, 0xF7, 0xE9};
    emit_raw(b, imul_rcx, sizeof(imul_rcx));
    /* 中文：ecx = (q0 < 0)；eax = q0 + (q0 < 0)，即向零截断的商。 */
    /* English: ecx = (q0 < 0); eax = q0 + (q0 < 0), the truncation-toward-zero quotient. */
    static const uint8_t q_fixup[] = {0x89, 0xD1, 0xC1, 0xE9, 0x1F, 0x8D, 0x04, 0x0A};
    emit_raw(b, q_fixup, sizeof(q_fixup));
    if (want_rem) {
        static const uint8_t imul_ecx_eax[] = {0x69, 0xC8};
        emit_raw(b, imul_ecx_eax, sizeof(imul_ecx_eax));
        emit_u32(b, divisor);
        if (src->kind == X64_LOC_REG) {
            emit_mov_r32_r32(b, 0, src->reg);
        } else {
            emit_load_rbp_to_reg(b, X64_SCRATCH_EAX, src->disp);
        }
        static const uint8_t sub_eax_ecx[] = {0x29, 0xC8};
        emit_raw(b, sub_eax_ecx, sizeof(sub_eax_ecx));
    }
}

/* 中文：标记哪些常量临时量仍在非立即数路径被读取（用于跳过无用 CONST 发射）。 */
/* English: Mark which constant temporaries are still read on non-immediate paths (used to skip dead CONST emission). */
static void mark_needed_consts(const li_ir_function *irfn, int temp_count,
                               const uint8_t *is_const, const int32_t *value,
                               uint8_t *needed)
{
    for (size_t i = 0; i < irfn->insn_count; i++) {
        const li_ir_insn *in = &irfn->insns[i];
        switch (in->op) {
        case LI_IR_UNARY:
        case LI_IR_MOVE:
        case LI_IR_JUMP_IF_FALSE:
        case LI_IR_JUMP_IF_TRUE:
            if (in->src1 >= 0 && in->src1 < temp_count) {
                needed[in->src1] = 1;
            }
            break;
        case LI_IR_RETURN:
            if (in->src1 >= 0 && in->src1 < temp_count) {
                needed[in->src1] = 1;
            }
            break;
        case LI_IR_BINARY:
            if (in->src1 >= 0 && in->src1 < temp_count) {
                needed[in->src1] = 1;
            }
            if (in->src2 >= 0 && in->src2 < temp_count) {
                bool imm = is_const != NULL && is_const[in->src2] == 1;
                bool ok_op = in->imm == LI_TT_PLUS || in->imm == LI_TT_MINUS ||
                             in->imm == LI_TT_STAR || in->imm == LI_TT_EQEQ ||
                             in->imm == LI_TT_NE || in->imm == LI_TT_LT ||
                             in->imm == LI_TT_LE || in->imm == LI_TT_GT ||
                             in->imm == LI_TT_GE ||
                             ((in->imm == LI_TT_SLASH ||
                               in->imm == LI_TT_PERCENT) && value[in->src2] > 0);
                if (!(imm && ok_op)) {
                    needed[in->src2] = 1;
                }
            }
            break;
        case LI_IR_STORE:
            if (in->src2 >= 0 && in->src2 < temp_count) {
                needed[in->src2] = 1;
            }
            break;
        case LI_IR_CALL:
            for (int a = 0; a < in->arg_count; a++) {
                int arg = in->args[a];
                if (arg >= 0 && arg < temp_count) {
                    needed[arg] = 1;
                }
            }
            break;
        default:
            break;
        }
    }
}

/* 中文：System V AMD64 整数参数寄存器顺序（rdi, rsi, rdx, rcx, r8, r9）。 */
/* English: System V AMD64 integer argument register order (rdi, rsi, rdx, rcx, r8, r9). */
static int x64_sysv_arg_reg(int index)
{
    static const int args[6] = { 7, 6, 2, 1, 8, 9 };
    return args[index];
}

/* 中文：函数自身或所选 IR 是否使用 C ABI（导出函数或调用 extern/@export 函数）。 */
/* English: Whether the function itself or its IR uses the C ABI (exported function or calls to extern/@export functions). */
static bool function_uses_c_abi(const x64_builder *b, const li_ir_function *irfn,
                               const li_fn *src)
{
    if (li_ffi_fn_is_c_abi(src)) {
        return true;
    }
    for (size_t i = 0; i < irfn->insn_count; i++) {
        const li_ir_insn *in = &irfn->insns[i];
        if (in->op != LI_IR_CALL || in->callee == NULL) {
            continue;
        }
        int callee = find_function_x64(b->program, in->callee, in->callee_len);
        if (callee >= 0 && (size_t)callee < b->program->fn_count &&
            li_ffi_fn_is_c_abi(&b->program->fns[callee])) {
            return true;
        }
    }
    return false;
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
    x64_alloc alloc;
    bool fn_c_abi = function_uses_c_abi(b, irfn, src);
    if (!alloc_slots(&alloc, irfn, src, local_count, temp_count,
                     fn_c_abi)) {
        return false;
    }
    if ((size_t)alloc.stack_count > (size_t)INT32_MAX / 4u) {
        free(alloc.is_float);
        free(alloc.slots);
        return false;
    }
    size_t frame_bytes = ((size_t)alloc.stack_count * 8u + 15u) & ~(size_t)15u;
    /* 中文：分析函数内常量临时量，供常量除数/取模强度削减使用。 */
    /* English: Analyze constant temporaries in the function for constant-divisor divide/modulo strength reduction. */
    uint8_t *temp_const = NULL;
    int32_t *temp_value = NULL;
    uint8_t *temp_needed = NULL;
    uint8_t *skip_insn = NULL;
    int *fuse_insn = NULL;
    if (temp_count > 0) {
        temp_const = (uint8_t *)calloc((size_t)temp_count, sizeof(uint8_t));
        temp_value = (int32_t *)calloc((size_t)temp_count, sizeof(int32_t));
        temp_needed = (uint8_t *)calloc((size_t)temp_count, sizeof(uint8_t));
        if (temp_const == NULL || temp_value == NULL ||
            temp_needed == NULL ||
            !analyze_temp_consts(irfn, temp_count, temp_const, temp_value)) {
            free(temp_const);
            free(temp_value);
            free(temp_needed);
            free(alloc.is_float);
        free(alloc.slots);
            return false;
        }
        mark_needed_consts(irfn, temp_count, temp_const, temp_value,
                           temp_needed);
    }
    if (irfn->insn_count > 0) {
        skip_insn = (uint8_t *)calloc(irfn->insn_count, sizeof(uint8_t));
        fuse_insn = (int *)malloc(irfn->insn_count * sizeof(int));
        if (skip_insn == NULL || fuse_insn == NULL ||
            !analyze_fusable_branches(irfn, temp_count, skip_insn,
                                      fuse_insn)) {
            free(skip_insn);
            free(fuse_insn);
            free(temp_const);
            free(temp_value);
            free(temp_needed);
            free(alloc.is_float);
        free(alloc.slots);
            return false;
        }
    }

    /* 中文：函数间按 16 字节对齐，便于审计机器码边界。 */
    /* English: Align functions to 16 bytes for auditable machine-code boundaries. */
    while ((b->obj->text.len % 16u) != 0) {
        emit_u8(b, 0x90);
    }
    if (b->oom || b->obj->text.len > UINT32_MAX) {
        free(temp_const);
        free(temp_value);
    free(temp_needed);
    free(skip_insn);
    free(fuse_insn);
        free(alloc.is_float);
        free(alloc.slots);
        return false;
    }
    uint32_t fn_start = (uint32_t)b->obj->text.len;
    b->obj->symbols[b->split ? 0 : (size_t)b->fn_symbols[fn_index]]
        .offset = fn_start;

    uint32_t *label_offsets =
        (uint32_t *)malloc((size_t)(label_count + 1) * sizeof(uint32_t));
    if (label_offsets == NULL) {
        b->oom = true;
        free(temp_const);
        free(temp_value);
    free(temp_needed);
    free(skip_insn);
    free(fuse_insn);
        free(alloc.is_float);
        free(alloc.slots);
        return false;
    }
    for (int i = 0; i <= label_count; i++) {
        label_offsets[i] = UINT32_MAX;
    }
    uint32_t ret_label = (uint32_t)label_count;
    x64_fixups fixups = {0};

    /* 中文：序言 push rbp; mov rbp, rsp; sub rsp, frame; 保存被本函数使用的内部非易失寄存器。 */
    /* English: Prologue push rbp; mov rbp, rsp; sub rsp, frame; save internal non-volatile registers used by this function. */
    emit_u8(b, 0x55);
    static const uint8_t mov_rbp_rsp[] = {0x48, 0x89, 0xE5};
    emit_raw(b, mov_rbp_rsp, sizeof(mov_rbp_rsp));
    emit_stack_adjust(b, true, (uint32_t)frame_bytes);
    for (int i = 0; i < alloc.reg_count; i++) {
        emit_push_reg64(b, alloc.regs[i]);
    }
    if (src->return_type != NULL && src->return_type->kind == LI_TK_UNIT) {
        static const uint8_t xor_eax[] = {0x31, 0xC0};
        emit_raw(b, xor_eax, sizeof(xor_eax));
    }
    bool c_abi_fn = li_ffi_fn_is_c_abi(src);
    for (size_t i = 0; i < src->param_count; i++) {
        int slot = src->params[i].slot;
        if (slot < 0 || slot >= local_count) {
            free(label_offsets);
            free(fixups.items);
            free(temp_const);
            free(temp_value);
    free(temp_needed);
    free(skip_insn);
    free(fuse_insn);
            free(alloc.is_float);
        free(alloc.slots);
            return false;
        }
        const x64_loc *pslot = &alloc.slots[slot];
        if (is_float_type(src->params[i].type)) {
            int disp = c_abi_fn ? (16 + 8 * ((int)i - 6)) : (16 + 8 * (int)i);
            emit_load_rbp64_to_reg(b, X64_SCRATCH_EAX, (int32_t)disp);
            emit_store_reg64_to_rbp(b, X64_SCRATCH_EAX, pslot->disp);
            continue;
        }
        if (c_abi_fn && i < 6) {
            /* 中文：C ABI 导出函数从前 6 个参数寄存器取参；调用约定寄存器不在分配器池内。 */
            /* English: C ABI exported functions read the first six parameters from argument registers; convention registers are outside the allocator pool. */
            int areg = x64_sysv_arg_reg((int)i);
            if (pslot->kind == X64_LOC_REG) {
                emit_mov_r32_r32(b, pslot->reg, areg);
            } else {
                emit_mov_r32_r32(b, X64_SCRATCH_EAX, areg);
                emit_store_reg_to_slot(b, pslot, X64_SCRATCH_EAX);
            }
            continue;
        }
        /* 中文：内部约定栈布局 [rbp+16+8*i]；C ABI 第 7 个起为 [rbp+16+8*(i-6)]。 */
        /* English: Internal convention stack layout [rbp+16+8*i]; C ABI stack arguments start at [rbp+16+8*(i-6)]. */
        int disp = c_abi_fn ? (16 + 8 * ((int)i - 6)) : (16 + 8 * (int)i);
        if (pslot->kind == X64_LOC_REG) {
            emit_load_rbp_to_reg(b, pslot->reg, (int32_t)disp);
        } else {
            emit_load_rbp_to_reg(b, X64_SCRATCH_EAX, (int32_t)disp);
            emit_store_reg_to_slot(b, pslot, X64_SCRATCH_EAX);
        }
    }

    for (size_t idx = 0; idx < irfn->insn_count && !b->oom; idx++) {
        const li_ir_insn *in = &irfn->insns[idx];
        if (skip_insn != NULL && skip_insn[idx]) {
            continue;
        }
        switch (in->op) {
        case LI_IR_FCONST:
            if (!temp_ok(in->dst, temp_count)) {
                goto fail;
            }
            {
                const x64_loc *fl = &alloc.slots[local_count + in->dst];
                if (fl->kind != X64_LOC_STACK) {
                    goto fail;
                }
                emit_store_f64_imm_slot(b, fl->disp, in->fimm);
            }
            break;
        case LI_IR_CONST:
            if (!temp_ok(in->dst, temp_count)) {
                goto fail;
            }
            if (temp_const != NULL && temp_const[in->dst] == 1 &&
                temp_needed != NULL && temp_needed[in->dst] == 0) {
                /* 中文：该常量只通过立即数形式被消费，跳过寄存器/栈装载。 */
                /* English: This constant is only consumed via immediate forms, so skip the register/stack load. */
                break;
            }
            emit_store_imm_to_slot(
                b, &alloc.slots[local_count + in->dst], in->imm);
            break;
        case LI_IR_LOAD:
            if (!temp_ok(in->dst, temp_count) ||
                in->src1 < 0 || in->src1 >= local_count) {
                goto fail;
            }
            if ((in->flags & LI_IR_FLAG_FLOAT) != 0) {
                const x64_loc *fd = &alloc.slots[local_count + in->dst];
                const x64_loc *fs = &alloc.slots[in->src1];
                if (fd->kind != X64_LOC_STACK ||
                    fs->kind != X64_LOC_STACK) {
                    goto fail;
                }
                emit_copy_f64_slots(b, fd->disp, fs->disp);
            } else {
                emit_copy_slot(b, &alloc.slots[local_count + in->dst],
                               &alloc.slots[in->src1]);
            }
            break;
        case LI_IR_STORE:
            if (in->src1 < 0 || in->src1 >= local_count ||
                !temp_ok(in->src2, temp_count)) {
                goto fail;
            }
            if ((in->flags & LI_IR_FLAG_FLOAT) != 0) {
                const x64_loc *fd = &alloc.slots[in->src1];
                const x64_loc *fs = &alloc.slots[local_count + in->src2];
                if (fd->kind != X64_LOC_STACK ||
                    fs->kind != X64_LOC_STACK) {
                    goto fail;
                }
                emit_copy_f64_slots(b, fd->disp, fs->disp);
            } else {
                emit_copy_slot(b, &alloc.slots[in->src1],
                               &alloc.slots[local_count + in->src2]);
            }
            break;
        case LI_IR_MOVE:
            if (!temp_ok(in->dst, temp_count) ||
                !temp_ok(in->src1, temp_count)) {
                goto fail;
            }
            if ((in->flags & LI_IR_FLAG_FLOAT) != 0) {
                const x64_loc *fd = &alloc.slots[local_count + in->dst];
                const x64_loc *fs = &alloc.slots[local_count + in->src1];
                if (fd->kind != X64_LOC_STACK ||
                    fs->kind != X64_LOC_STACK) {
                    goto fail;
                }
                emit_copy_f64_slots(b, fd->disp, fs->disp);
            } else {
                emit_copy_slot(b, &alloc.slots[local_count + in->dst],
                               &alloc.slots[local_count + in->src1]);
            }
            break;
        case LI_IR_UNARY: {
            if (!temp_ok(in->dst, temp_count) ||
                !temp_ok(in->src1, temp_count)) {
                goto fail;
            }
            if (in->imm != LI_TT_MINUS && in->imm != LI_TT_BANG) {
                goto fail;
            }
            x64_loc *udst = &alloc.slots[local_count + in->dst];
            const x64_loc *usrc = &alloc.slots[local_count + in->src1];
            if ((in->flags & LI_IR_FLAG_FLOAT) != 0) {
                if (in->imm != LI_TT_MINUS ||
                    udst->kind != X64_LOC_STACK ||
                    usrc->kind != X64_LOC_STACK) {
                    goto fail;
                }
                emit_load_rbp64_to_reg(b, X64_SCRATCH_EAX, usrc->disp);
                if ((in->flags & LI_IR_FLAG_F32) != 0) {
                    emit_u8(b, 0xB9);
                    emit_u32(b, 0x80000000u);
                    emit_u8(b, 0x31);
                    emit_u8(b, 0xC8);
                } else {
                    emit_mov_r64_imm(b, X64_SCRATCH_ECX,
                                     0x8000000000000000ULL);
                    emit_u8(b, 0x48);
                    emit_u8(b, 0x31);
                    emit_u8(b, 0xC8);
                }
                emit_store_reg64_to_rbp(b, X64_SCRATCH_EAX, udst->disp);
                break;
            }
            if (udst->kind == X64_LOC_REG) {
                if (usrc->kind == X64_LOC_REG) {
                    if (usrc->reg != udst->reg) {
                        emit_mov_r32_r32(b, udst->reg, usrc->reg);
                    }
                } else {
                    emit_load_rbp_to_reg(b, udst->reg, usrc->disp);
                }
                if (in->imm == LI_TT_MINUS) {
                    emit_neg_r32(b, udst->reg);
                } else {
                    emit_test_r32(b, udst->reg);
                    emit_setcc_zeroext(b, 0x94, udst->reg);
                }
            } else {
                emit_load_slot_to_reg(b, usrc, X64_SCRATCH_EAX);
                if (in->imm == LI_TT_MINUS) {
                    emit_u8(b, 0xF7);
                    emit_u8(b, 0xD8);
                } else {
                    emit_u8(b, 0x85);
                    emit_u8(b, 0xC0);
                    emit_u8(b, 0x0F);
                    emit_u8(b, 0x94);
                    emit_u8(b, 0xC0);
                    emit_u8(b, 0x0F);
                    emit_u8(b, 0xB6);
                    emit_u8(b, 0xC0);
                }
                emit_store_reg_to_slot(b, udst, X64_SCRATCH_EAX);
            }
            break;
        }
        case LI_IR_BINARY: {
            if (!temp_ok(in->dst, temp_count) ||
                !temp_ok(in->src1, temp_count) ||
                !temp_ok(in->src2, temp_count)) {
                goto fail;
            }
            if (in->imm == LI_TT_AMPAMP || in->imm == LI_TT_PIPEPIPE) {
                goto fail;
            }
            x64_loc *bdst = &alloc.slots[local_count + in->dst];
            const x64_loc *bs1 = &alloc.slots[local_count + in->src1];
            const x64_loc *bs2 = &alloc.slots[local_count + in->src2];
            if ((in->flags & LI_IR_FLAG_FLOAT) != 0) {
                if (bs1->kind != X64_LOC_STACK ||
                    bs2->kind != X64_LOC_STACK) {
                    goto fail;
                }
                bool is_f32 = (in->flags & LI_IR_FLAG_F32) != 0;
                if (is_f32) {
                    emit_movss_xmm_from_rbp(b, 0, bs1->disp);
                    emit_movss_xmm_from_rbp(b, 1, bs2->disp);
                } else {
                    emit_movsd_xmm_from_rbp(b, 0, bs1->disp);
                    emit_movsd_xmm_from_rbp(b, 1, bs2->disp);
                }
                bool cmp = in->imm == LI_TT_EQEQ || in->imm == LI_TT_NE ||
                           in->imm == LI_TT_LT || in->imm == LI_TT_LE ||
                           in->imm == LI_TT_GT || in->imm == LI_TT_GE;
                if (cmp) {
                    if (!emit_fcmp_to_eax_typed(b, in->imm, is_f32)) {
                        goto fail;
                    }
                    emit_store_reg_to_slot(b, bdst, X64_SCRATCH_EAX);
                    break;
                }
                uint8_t sse_op = 0;
                switch (in->imm) {
                case LI_TT_PLUS: sse_op = 0x58; break;
                case LI_TT_MINUS: sse_op = 0x5C; break;
                case LI_TT_STAR: sse_op = 0x59; break;
                case LI_TT_SLASH: sse_op = 0x5E; break;
                default: goto fail;
                }
                if (is_f32) {
                    emit_sse_ss_xmm0_xmm1(b, sse_op);
                } else {
                    emit_sse_xmm0_xmm1(b, sse_op);
                }
                if (bdst->kind != X64_LOC_STACK) {
                    goto fail;
                }
                if (is_f32) {
                    emit_movss_rbp_from_xmm(b, bdst->disp, 0);
                } else {
                    emit_movsd_rbp_from_xmm(b, bdst->disp, 0);
                }
                break;
            }
            if ((in->imm == LI_TT_SLASH || in->imm == LI_TT_PERCENT) &&
                temp_const != NULL && temp_const[in->src2] == 1 &&
                temp_value[in->src2] > 0) {
                /* 中文：常量正除数的除法/取模走无除法强度削减路径；除数为 1 时直接得商或 0。 */
                /* English: Constant positive divisors use a division-free strength-reduced path for divide/modulo; divisor 1 yields the dividend or 0. */
                int32_t divisor = temp_value[in->src2];
                bool want_rem = in->imm == LI_TT_PERCENT;
                if (divisor == 1) {
                    emit_load_slot_to_reg(b, bs1, X64_SCRATCH_EAX);
                    if (want_rem) {
                        static const uint8_t xor_eax[] = {0x31, 0xC0};
                        emit_raw(b, xor_eax, sizeof(xor_eax));
                    }
                } else {
                    emit_divmod_const(b, want_rem, (uint32_t)divisor, bs1);
                }
                emit_store_reg_to_slot(b, bdst, X64_SCRATCH_EAX);
                break;
            }
            uint8_t setcc = 0;
            switch (in->imm) {
            case LI_TT_EQEQ: setcc = 0x94; break;
            case LI_TT_NE: setcc = 0x95; break;
            case LI_TT_LT: setcc = 0x9C; break;
            case LI_TT_LE: setcc = 0x9E; break;
            case LI_TT_GT: setcc = 0x9F; break;
            case LI_TT_GE: setcc = 0x9D; break;
            default: break;
            }
            bool direct_alu = in->imm == LI_TT_PLUS || in->imm == LI_TT_MINUS ||
                              in->imm == LI_TT_STAR;
            bool dst_src2_clash = bs2->kind == X64_LOC_REG &&
                                  bdst->kind == X64_LOC_REG &&
                                  bs2->reg == bdst->reg;
            if ((direct_alu || setcc != 0) && bdst->kind == X64_LOC_REG &&
                !dst_src2_clash) {
                /* 中文：结果寄存器直接运算，避免经 eax/ecx 中转；常量操作数使用立即数形式。 */
                /* English: Compute directly into the destination register without eax/ecx shuttling; constant operands use immediate forms. */
                if (bs1->kind == X64_LOC_REG) {
                    if (bs1->reg != bdst->reg) {
                        emit_mov_r32_r32(b, bdst->reg, bs1->reg);
                    }
                } else {
                    emit_load_rbp_to_reg(b, bdst->reg, bs1->disp);
                }
                bool bs2_const = temp_const != NULL &&
                                 temp_const[in->src2] == 1;
                if (in->imm == LI_TT_PLUS || in->imm == LI_TT_MINUS) {
                    uint8_t opc = in->imm == LI_TT_PLUS ? 0x01 : 0x29;
                    int ext = in->imm == LI_TT_PLUS ? 0 : 5;
                    if (bs2_const) {
                        emit_alu_r32_imm(b, ext, bdst->reg,
                                         temp_value[in->src2]);
                    } else if (bs2->kind == X64_LOC_REG) {
                        emit_alu_r32_r32(b, opc, bdst->reg, bs2->reg);
                    } else {
                        emit_load_rbp_to_reg(b, X64_SCRATCH_ECX, bs2->disp);
                        emit_alu_r32_r32(b, opc, bdst->reg, X64_SCRATCH_ECX);
                    }
                    break;
                }
                if (in->imm == LI_TT_STAR) {
                    if (bs2_const) {
                        emit_imul_r32_r32_imm(b, bdst->reg, bdst->reg,
                                              temp_value[in->src2]);
                    } else if (bs2->kind == X64_LOC_REG) {
                        emit_imul_r32_r32(b, bdst->reg, bs2->reg);
                    } else {
                        emit_load_rbp_to_reg(b, X64_SCRATCH_ECX, bs2->disp);
                        emit_imul_r32_r32(b, bdst->reg, X64_SCRATCH_ECX);
                    }
                    break;
                }
                if (bs2_const) {
                    emit_alu_r32_imm(b, 7, bdst->reg, temp_value[in->src2]);
                } else if (bs2->kind == X64_LOC_REG) {
                    emit_alu_r32_r32(b, 0x39, bdst->reg, bs2->reg);
                } else {
                    emit_load_rbp_to_reg(b, X64_SCRATCH_ECX, bs2->disp);
                    emit_alu_r32_r32(b, 0x39, bdst->reg, X64_SCRATCH_ECX);
                }
                emit_setcc_zeroext(b, setcc, bdst->reg);
                break;
            }
            emit_load_slot_to_reg(b, bs1, X64_SCRATCH_EAX);
            if (temp_const != NULL && temp_const[in->src2] == 1) {
                /* 中文：常量右操作数可能因立即数优化而未写回槽位，通用路径直接装载立即数。 */
                /* English: A constant right operand may be skipped by immediate optimization, so the generic path loads the immediate directly. */
                emit_mov_r32_imm(b, X64_SCRATCH_ECX,
                                 (uint32_t)temp_value[in->src2]);
            } else {
                emit_load_slot_to_reg(b, bs2, X64_SCRATCH_ECX);
            }
            if (!emit_binary_op(b, in->imm)) {
                goto fail;
            }
            emit_store_reg_to_slot(b, bdst, X64_SCRATCH_EAX);
            break;
        }
        case LI_IR_CALL: {
            if (in->arg_count > 8 ||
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
            const li_fn *callee_src = &program->fns[callee];
            bool callee_ret_float = is_float_type(callee_src->return_type);
            if (li_ffi_fn_is_c_abi(callee_src)) {
                if (is_float_type(callee_src->return_type)) {
                    goto fail;
                }
                for (size_t pa = 0; pa < callee_src->param_count; pa++) {
                    if (is_float_type(callee_src->params[pa].type)) {
                        goto fail;
                    }
                }
            }
            char callee_sym[192];
            li_ffi_fn_symbol(callee_src, callee_sym, sizeof(callee_sym));
            if (li_ffi_fn_is_c_abi(callee_src)) {
                /* 中文：System V AMD64 C ABI 调用：前 6 个整数参数经 rdi/rsi/rdx/rcx/r8/r9，其余入栈；
                 * 调用前保证 rsp 16 字节对齐（函数体分配器仅用被调者保存寄存器）。 */
                /* English: System V AMD64 C ABI call: first six integer args via rdi/rsi/rdx/rcx/r8/r9, the rest on the stack; rsp is 16-byte aligned before the call (the body allocator uses only callee-saved registers). */
                int nargs = (int)in->arg_count;
                int stack_args = nargs > 6 ? nargs - 6 : 0;
                uint32_t area = (uint32_t)stack_args * 8u;
                uint32_t total = area;
                int base = (alloc.reg_count % 2) != 0 ? 8 : 0;
                while ((int)(total % 16u) != base) {
                    total += 8u;
                }
                if (total != 0) {
                    emit_stack_adjust(b, true, total);
                }
                for (int a = 6; a < nargs; a++) {
                    emit_load_slot_to_reg(
                        b, &alloc.slots[local_count + in->args[a]],
                        X64_SCRATCH_EAX);
                    emit_store_eax_rsp(b, (uint32_t)(a - 6) * 8u);
                }
                for (int a = 0; a < nargs && a < 6; a++) {
                    emit_load_slot_to_reg(
                        b, &alloc.slots[local_count + in->args[a]],
                        x64_sysv_arg_reg(a));
                }
                if (b->oom || b->obj->text.len > UINT32_MAX - 5u) {
                    goto fail;
                }
                emit_u8(b, 0xE8);
                size_t disp_pos = b->obj->text.len;
                emit_u32(b, 0);
                int callee_sym_idx;
                if (b->split) {
                    callee_sym_idx = li_object_find_symbol(b->obj, callee_sym,
                                                           strlen(callee_sym));
                    if (callee_sym_idx < 0) {
                        callee_sym_idx = li_object_add_symbol(
                            b->obj, callee_sym, strlen(callee_sym),
                            LI_OBJ_BIND_GLOBAL, LI_OBJ_SEC_UNDEFINED, 0);
                    }
                } else {
                    callee_sym_idx = b->fn_symbols[callee];
                }
                if (callee_sym_idx < 0 ||
                    li_object_add_reloc(b->obj, (uint32_t)disp_pos,
                                        (uint32_t)callee_sym_idx,
                                        LI_RELOC_X86_64_PC32, -4) < 0) {
                    b->oom = true;
                    goto fail;
                }
                if (total != 0) {
                    emit_stack_adjust(b, false, total);
                }
                if (callee_ret_float) {
                    const x64_loc *cd = &alloc.slots[local_count + in->dst];
                    if (cd->kind != X64_LOC_STACK) {
                        goto fail;
                    }
                    emit_store_reg64_to_rbp(b, X64_SCRATCH_EAX, cd->disp);
                } else {
                    emit_store_reg_to_slot(
                        b, &alloc.slots[local_count + in->dst],
                        X64_SCRATCH_EAX);
                }
                break;
            }
            uint32_t arg_bytes = (uint32_t)((uint32_t)in->arg_count * 8u);
            uint32_t area = (arg_bytes + 15u) & ~15u;
            emit_stack_adjust(b, true, area);
            for (int a = 0; a < in->arg_count; a++) {
                const x64_loc *argloc =
                    &alloc.slots[local_count + in->args[a]];
                bool arg_float = (size_t)a < callee_src->param_count &&
                                 is_float_type(callee_src->params[a].type);
                if (arg_float) {
                    if (argloc->kind != X64_LOC_STACK) {
                        goto fail;
                    }
                    emit_load_rbp64_to_reg(b, X64_SCRATCH_EAX, argloc->disp);
                    static const uint8_t st64_rsp[] = {0x48, 0x89, 0x84, 0x24};
                    emit_raw(b, st64_rsp, sizeof(st64_rsp));
                    emit_u32(b, (uint32_t)a * 8u);
                } else if (argloc->kind == X64_LOC_REG) {
                    emit_store_reg_rsp(b, argloc->reg, (uint32_t)a * 8u);
                } else {
                    emit_load_rbp_to_reg(b, X64_SCRATCH_EAX, argloc->disp);
                    emit_store_eax_rsp(b, (uint32_t)a * 8u);
                }
            }
            if (b->oom || b->obj->text.len > UINT32_MAX - 5u) {
                goto fail;
            }
            emit_u8(b, 0xE8);
            size_t disp_pos = b->obj->text.len;
            emit_u32(b, 0);
            int callee_sym_idx;
            if (b->split) {
                /* 中文：拆分模式下被调符号按名解析（fn_symbols 仅单对象模式分配）；自递归直接命中本对象内的定义符号。 */
                /* English: In split mode the callee symbol resolves by name (fn_symbols is only allocated in whole-module mode); self-recursion hits this object's own defined symbol. */
                callee_sym_idx = li_object_find_symbol(b->obj, callee_sym,
                                                       strlen(callee_sym));
                if (callee_sym_idx < 0) {
                    callee_sym_idx = li_object_add_symbol(
                        b->obj, callee_sym, strlen(callee_sym),
                        LI_OBJ_BIND_GLOBAL, LI_OBJ_SEC_UNDEFINED, 0);
                }
                if (callee_sym_idx < 0) {
                    b->oom = true;
                    goto fail;
                }
            } else {
                callee_sym_idx = b->fn_symbols[callee];
            }
            if (li_object_add_reloc(b->obj, (uint32_t)disp_pos,
                                    (uint32_t)callee_sym_idx,
                                    LI_RELOC_X86_64_PC32, -4) < 0) {
                b->oom = true;
                goto fail;
            }
            emit_stack_adjust(b, false, area);
            if (callee_ret_float) {
                const x64_loc *cd = &alloc.slots[local_count + in->dst];
                if (cd->kind != X64_LOC_STACK) {
                    goto fail;
                }
                emit_store_reg64_to_rbp(b, X64_SCRATCH_EAX, cd->disp);
            } else {
                emit_store_reg_to_slot(
                    b, &alloc.slots[local_count + in->dst],
                    X64_SCRATCH_EAX);
            }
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
            if (fuse_insn != NULL && fuse_insn[idx] >= 0) {
                const li_ir_insn *cmp = &irfn->insns[fuse_insn[idx]];
                const x64_loc *c1 = &alloc.slots[local_count + cmp->src1];
                const x64_loc *c2 = &alloc.slots[local_count + cmp->src2];
                int primary = X64_SCRATCH_EAX;
                if (c1->kind == X64_LOC_REG) {
                    primary = c1->reg;
                } else {
                    emit_load_rbp_to_reg(b, X64_SCRATCH_EAX, c1->disp);
                }
                if (temp_const != NULL && temp_const[cmp->src2] == 1) {
                    emit_alu_r32_imm(b, 7, primary, temp_value[cmp->src2]);
                } else if (c2->kind == X64_LOC_REG) {
                    emit_alu_r32_r32(b, 0x39, primary, c2->reg);
                } else {
                    emit_load_rbp_to_reg(b, X64_SCRATCH_ECX, c2->disp);
                    emit_alu_r32_r32(b, 0x39, primary, X64_SCRATCH_ECX);
                }
                int jcc = 0;
                switch (cmp->imm) {
                case LI_TT_EQEQ: jcc = 4; break;
                case LI_TT_NE: jcc = 5; break;
                case LI_TT_LT: jcc = 12; break;
                case LI_TT_LE: jcc = 14; break;
                case LI_TT_GT: jcc = 15; break;
                case LI_TT_GE: jcc = 13; break;
                default: goto fail;
                }
                if (in->op == LI_IR_JUMP_IF_FALSE) {
                    jcc ^= 1;
                }
                emit_u8(b, 0x0F);
                emit_u8(b, (uint8_t)(0x80u | (unsigned)jcc));
                fixup_push(&fixups, b->obj->text.len, (uint32_t)in->dst);
                emit_u32(b, 0);
                break;
            }
            {
                const x64_loc *cloc = &alloc.slots[local_count + in->src1];
                if (cloc->kind == X64_LOC_REG) {
                    emit_test_r32(b, cloc->reg);
                } else {
                    emit_load_rbp_to_reg(b, X64_SCRATCH_EAX, cloc->disp);
                    emit_u8(b, 0x85);
                    emit_u8(b, 0xC0);
                }
            }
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
            } else if ((in->flags & LI_IR_FLAG_FLOAT) != 0) {
                const x64_loc *rl = &alloc.slots[local_count + in->src1];
                if (rl->kind != X64_LOC_STACK) {
                    goto fail;
                }
                emit_load_rbp64_to_reg(b, X64_SCRATCH_EAX, rl->disp);
            } else {
                emit_load_slot_to_reg(
                    b, &alloc.slots[local_count + in->src1],
                    X64_SCRATCH_EAX);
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
    /* 中文：收尾：逆序恢复内部非易失寄存器，然后 leave; ret。 */
    /* English: Epilogue: restore internal non-volatile registers in reverse order, then leave; ret. */
    for (int i = alloc.reg_count - 1; i >= 0; i--) {
        emit_pop_reg64(b, alloc.regs[i]);
    }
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
    free(temp_const);
    free(temp_value);
    free(temp_needed);
    free(skip_insn);
    free(fuse_insn);
    free(alloc.is_float);
        free(alloc.slots);
    return !b->oom;

fail:
    free(label_offsets);
    free(fixups.items);
    free(temp_const);
    free(temp_value);
    free(temp_needed);
    free(skip_insn);
    free(fuse_insn);
    free(alloc.is_float);
        free(alloc.slots);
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
        char symname[192];
        li_ffi_fn_symbol(fn, symname, sizeof(symname));
        int sym = li_object_add_symbol(
            out, symname, strlen(symname), LI_OBJ_BIND_GLOBAL,
            li_fn_is_extern(fn) ? LI_OBJ_SEC_UNDEFINED : LI_OBJ_SEC_TEXT, 0);
        if (sym < 0) {
            goto fail;
        }
        b.fn_symbols[i] = sym;
    }
    for (size_t i = 0; i < program->fn_count; i++) {
        if (li_fn_is_extern(&program->fns[i])) {
            continue;
        }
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

/* 中文：按函数拆分生成目标对象；select 非空时仅生成 select[i] 非零的函数，未选中的 out_objs[i] 保持调用方原状。 */
/* English: Emit per-function objects; when select is non-NULL only functions with select[i] nonzero are emitted and unselected out_objs[i] are left untouched. */
bool li_x86_64_codegen_objects(const li_program *program,
                               const li_ir_module *module,
                               const uint8_t *select, li_object *out_objs)
{
    if (program == NULL || module == NULL || out_objs == NULL) {
        return false;
    }
    if (module->oom || module->unsupported ||
        module->fn_count != program->fn_count ||
        module->entry_fn < 0 ||
        (size_t)module->entry_fn >= program->fn_count) {
        return false;
    }
    x64_builder b;
    memset(&b, 0, sizeof(b));
    b.program = program;
    b.module = module;
    b.fn_count = program->fn_count;
    b.split = true;
    for (size_t i = 0; i < program->fn_count; i++) {
        if (select != NULL && select[i] == 0) {
            continue;
        }
        const li_fn *fn = &program->fns[i];
        if (!signature_supported(fn)) {
            return false;
        }
        if (li_fn_is_extern(fn)) {
            /* 中文：外部声明无函数体，拆分模式不生成对象（调用方对象自带导入符号）。 */
            /* English: External declarations have no body; split mode emits no object (caller objects carry the import symbol). */
            continue;
        }
        li_object *obj = &out_objs[i];
        li_object_init(obj, LI_OBJ_ARCH_X86_64);
        b.obj = obj;
        /* 中文：失败时不在此处释放；已初始化的对象统一由调用方释放。 */
        /* English: do not free here on failure; initialized objects are freed uniformly by the caller. */
        char symname[192];
        li_ffi_fn_symbol(fn, symname, sizeof(symname));
        if (li_object_add_symbol(obj, symname, strlen(symname),
                                 LI_OBJ_BIND_GLOBAL, LI_OBJ_SEC_TEXT,
                                 0) != 0) {
            return false;
        }
        if (!emit_function(&b, i) || b.oom) {
            return false;
        }
    }
    return true;
}
