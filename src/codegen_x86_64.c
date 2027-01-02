/* 中文：x86_64 Linux 原生后端：将 M1 子集 IR 降至自研目标对象；内部约定保留 rbx/rsi/rdi/r8-r10/r12-r15，热槽位分配到寄存器。 */
/* English: x86_64 Linux native backend: lower M1-subset IR to a self-built object; the internal convention preserves rbx/rsi/rdi/r8-r10/r12-r15 and assigns hot slots to registers. */
#include "li/x86_64.h"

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
    int regs[X64_MAX_REG_SLOTS];
    int reg_count;
} x64_alloc;

typedef struct {
    int slot;
    int uses;
} x64_cand;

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
        emit_mov_r32_r32(b, dst->reg, src->reg);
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

static bool bump_slot_use(int *counts, int total_slots, int slot)
{
    if (slot < 0 || slot >= total_slots) {
        return false;
    }
    counts[slot]++;
    return true;
}

/* 中文：统计局部槽位与临时槽位的引用次数，作为热寄存器分配的确定性依据。 */
/* English: Count references to local and temporary slots as the deterministic basis for hot-register allocation. */
static bool collect_slot_uses(const li_ir_function *irfn, int local_count,
                              int temp_count, int *counts)
{
    int total_slots = local_count + temp_count;
    for (size_t i = 0; i < irfn->insn_count; i++) {
        const li_ir_insn *in = &irfn->insns[i];
        int dslot = temp_count > 0 ? local_count + in->dst : -1;
        int s1slot = temp_count > 0 ? local_count + in->src1 : -1;
        int s2slot = temp_count > 0 ? local_count + in->src2 : -1;
        switch (in->op) {
        case LI_IR_CONST:
            if (!bump_slot_use(counts, total_slots, dslot)) {
                return false;
            }
            break;
        case LI_IR_LOAD:
            if (!bump_slot_use(counts, total_slots, dslot) ||
                !bump_slot_use(counts, total_slots, in->src1)) {
                return false;
            }
            break;
        case LI_IR_STORE:
            if (!bump_slot_use(counts, total_slots, in->src1) ||
                (in->src2 < 0 || in->src2 >= temp_count ||
                 !bump_slot_use(counts, total_slots, s2slot))) {
                return false;
            }
            break;
        case LI_IR_MOVE:
            if (!bump_slot_use(counts, total_slots, dslot) ||
                (in->src1 < 0 || in->src1 >= temp_count ||
                 !bump_slot_use(counts, total_slots, s1slot))) {
                return false;
            }
            break;
        case LI_IR_UNARY:
            if (!bump_slot_use(counts, total_slots, dslot) ||
                (in->src1 < 0 || in->src1 >= temp_count ||
                 !bump_slot_use(counts, total_slots, s1slot))) {
                return false;
            }
            break;
        case LI_IR_BINARY:
            if (!bump_slot_use(counts, total_slots, dslot) ||
                (in->src1 < 0 || in->src1 >= temp_count ||
                 !bump_slot_use(counts, total_slots, s1slot)) ||
                (in->src2 < 0 || in->src2 >= temp_count ||
                 !bump_slot_use(counts, total_slots, s2slot))) {
                return false;
            }
            break;
        case LI_IR_CALL:
            if (in->arg_count > 8 ||
                (in->arg_count > 0 && in->args == NULL) ||
                !bump_slot_use(counts, total_slots, dslot)) {
                return false;
            }
            for (int a = 0; a < in->arg_count; a++) {
                int arg = in->args[a];
                if (arg < 0 || arg >= temp_count ||
                    !bump_slot_use(counts, total_slots,
                                   local_count + arg)) {
                    return false;
                }
            }
            break;
        case LI_IR_LABEL:
        case LI_IR_JUMP:
            break;
        case LI_IR_JUMP_IF_FALSE:
        case LI_IR_JUMP_IF_TRUE:
            if (in->src1 < 0 || in->src1 >= temp_count ||
                !bump_slot_use(counts, total_slots, s1slot)) {
                return false;
            }
            break;
        case LI_IR_RETURN:
            if (in->src1 >= 0 &&
                (in->src1 >= temp_count ||
                 !bump_slot_use(counts, total_slots, s1slot))) {
                return false;
            }
            break;
        default:
            break;
        }
    }
    return true;
}

static bool alloc_slots(x64_alloc *alloc, const li_ir_function *irfn,
                        const li_fn *src, int local_count, int temp_count)
{
    int total_slots = local_count + temp_count;
    memset(alloc, 0, sizeof(*alloc));
    if (total_slots == 0) {
        return true;
    }
    alloc->slots = (x64_loc *)calloc((size_t)total_slots, sizeof(x64_loc));
    int *counts = (int *)calloc((size_t)total_slots, sizeof(int));
    x64_cand *cands =
        (x64_cand *)calloc((size_t)total_slots, sizeof(x64_cand));
    if (alloc->slots == NULL || counts == NULL || cands == NULL) {
        free(counts);
        free(cands);
        free(alloc->slots);
        alloc->slots = NULL;
        return false;
    }
    for (int i = 0; i < total_slots; i++) {
        alloc->slots[i].kind = X64_LOC_STACK;
        alloc->slots[i].reg = -1;
        alloc->slots[i].disp = -4 * (i + 1);
    }
    bool ok = collect_slot_uses(irfn, local_count, temp_count, counts);
    for (size_t i = 0; ok && i < src->param_count; i++) {
        ok = bump_slot_use(counts, total_slots, src->params[i].slot);
    }
    if (!ok) {
        free(counts);
        free(cands);
        free(alloc->slots);
        alloc->slots = NULL;
        return false;
    }
    for (int i = 0; i < total_slots; i++) {
        cands[i].slot = i;
        cands[i].uses = counts[i];
    }
    for (int i = 1; i < total_slots; i++) {
        x64_cand key = cands[i];
        int j = i - 1;
        while (j >= 0 &&
               (cands[j].uses < key.uses ||
                (cands[j].uses == key.uses &&
                 cands[j].slot > key.slot))) {
            cands[j + 1] = cands[j];
            j--;
        }
        cands[j + 1] = key;
    }
    /* 中文：仅分配引用次数大于零的热槽位，避免无谓的保存/恢复开销；syscall 会破坏 r11，故不分配 r11。 */
    /* English: Allocate only hot slots with nonzero uses to avoid needless save/restore overhead; r11 is excluded because syscall clobbers it. */
    static const int preferred_regs[X64_MAX_REG_SLOTS] = {
        3, 6, 7, 8, 9, 10, 12, 13, 14, 15
    };
    for (int i = 0; i < total_slots &&
                    alloc->reg_count < X64_MAX_REG_SLOTS; i++) {
        if (cands[i].uses <= 0) {
            break;
        }
        int slot = cands[i].slot;
        int reg = preferred_regs[alloc->reg_count];
        alloc->slots[slot].kind = X64_LOC_REG;
        alloc->slots[slot].reg = reg;
        alloc->regs[alloc->reg_count] = reg;
        alloc->reg_count++;
    }
    free(counts);
    free(cands);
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

/* 中文：用 64 位无符号乘法和符号修正，将除数为正整型常量的有符号除法/取模替换为无除法指令序列；入口 eax 为被除数，结果在 eax。 */
/* English: Replace signed division/modulo by a positive integer constant with a division-free sequence using a 64-bit unsigned multiply and sign fixup; input in eax, result in eax. */
static void emit_divmod_const(x64_builder *b, bool want_rem, uint32_t divisor)
{
    /* 中文：magic = ceil(2^64 / divisor)，ax*divisor 的高 64 位即 |x| / divisor（对 d>1 且 |x|<=2^31 精确）。 */
    /* English: magic = ceil(2^64 / divisor); the high 64 bits of ax*magic equal |x| / divisor (exact for d>1 and |x|<=2^31). */
    uint64_t magic = UINT64_MAX / (uint64_t)divisor + 1u;
    if (want_rem) {
        emit_u8(b, 0x50); /* 中文：push rax，保存原始被除数。 / English: push rax, save the original dividend. */
    }
    static const uint8_t mov_ecx_eax[] = {0x89, 0xC1};
    emit_raw(b, mov_ecx_eax, sizeof(mov_ecx_eax));
    static const uint8_t sar_ecx_31[] = {0xC1, 0xF9, 0x1F};
    emit_raw(b, sar_ecx_31, sizeof(sar_ecx_31)); /* 中文：ecx = x >> 31（符号掩码）。 / English: ecx = x >> 31 (sign mask). */
    static const uint8_t xor_eax_ecx[] = {0x31, 0xC8};
    emit_raw(b, xor_eax_ecx, sizeof(xor_eax_ecx));
    static const uint8_t sub_eax_ecx[] = {0x29, 0xC8};
    emit_raw(b, sub_eax_ecx, sizeof(sub_eax_ecx)); /* 中文：eax = |x|。 / English: eax = |x|. */
    static const uint8_t movabs_r11[] = {0x49, 0xBB};
    emit_raw(b, movabs_r11, sizeof(movabs_r11));
    emit_u64(b, magic);
    static const uint8_t mul_r11[] = {0x49, 0xF7, 0xE3};
    emit_raw(b, mul_r11, sizeof(mul_r11)); /* 中文：rdx:rax = rax * r11。 / English: rdx:rax = rax * r11. */
    static const uint8_t mov_eax_edx[] = {0x89, 0xD0};
    emit_raw(b, mov_eax_edx, sizeof(mov_eax_edx)); /* 中文：eax = |x| / d。 / English: eax = |x| / d. */
    emit_raw(b, xor_eax_ecx, sizeof(xor_eax_ecx));
    emit_raw(b, sub_eax_ecx, sizeof(sub_eax_ecx)); /* 中文：恢复符号，得到截断商。 / English: restore the sign to obtain the truncated quotient. */
    if (!want_rem) {
        return;
    }
    static const uint8_t pop_r11[] = {0x41, 0x5B};
    emit_raw(b, pop_r11, sizeof(pop_r11)); /* 中文：取回原始被除数。 / English: restore the original dividend. */
    static const uint8_t imul_ecx_eax[] = {0x69, 0xC8};
    emit_raw(b, imul_ecx_eax, sizeof(imul_ecx_eax));
    emit_u32(b, divisor); /* 中文：ecx = q * d。 / English: ecx = q * d. */
    static const uint8_t sub_r11d_ecx[] = {0x41, 0x29, 0xCB};
    emit_raw(b, sub_r11d_ecx, sizeof(sub_r11d_ecx)); /* 中文：r11d = x - q*d。 / English: r11d = x - q*d. */
    static const uint8_t mov_eax_r11d[] = {0x44, 0x89, 0xD8};
    emit_raw(b, mov_eax_r11d, sizeof(mov_eax_r11d));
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

    x64_alloc alloc;
    if (!alloc_slots(&alloc, irfn, src, local_count, temp_count)) {
        return false;
    }
    /* 中文：分析函数内常量临时量，供常量除数/取模强度削减使用。 */
    /* English: Analyze constant temporaries in the function for constant-divisor divide/modulo strength reduction. */
    uint8_t *temp_const = NULL;
    int32_t *temp_value = NULL;
    if (temp_count > 0) {
        temp_const = (uint8_t *)calloc((size_t)temp_count, sizeof(uint8_t));
        temp_value = (int32_t *)calloc((size_t)temp_count, sizeof(int32_t));
        if (temp_const == NULL || temp_value == NULL ||
            !analyze_temp_consts(irfn, temp_count, temp_const, temp_value)) {
            free(temp_const);
            free(temp_value);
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
        free(alloc.slots);
        return false;
    }
    uint32_t fn_start = (uint32_t)b->obj->text.len;
    b->obj->symbols[b->fn_symbols[fn_index]].offset = fn_start;

    uint32_t *label_offsets =
        (uint32_t *)malloc((size_t)(label_count + 1) * sizeof(uint32_t));
    if (label_offsets == NULL) {
        b->oom = true;
        free(temp_const);
        free(temp_value);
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
    for (size_t i = 0; i < src->param_count; i++) {
        int slot = src->params[i].slot;
        if (slot < 0 || slot >= local_count) {
            free(label_offsets);
            free(fixups.items);
            free(temp_const);
            free(temp_value);
            free(alloc.slots);
            return false;
        }
        /* 中文：栈上传参布局 [rbp+16+8*i]，写入局部槽位（寄存器或栈）。 */
        /* English: Stack argument layout [rbp+16+8*i], stored into the local slot (register or stack). */
        emit_load_rbp_to_reg(b, X64_SCRATCH_EAX, (int32_t)(16 + 8 * (int)i));
        emit_store_reg_to_slot(b, &alloc.slots[slot], X64_SCRATCH_EAX);
    }

    for (size_t idx = 0; idx < irfn->insn_count && !b->oom; idx++) {
        const li_ir_insn *in = &irfn->insns[idx];
        switch (in->op) {
        case LI_IR_CONST:
            if (!temp_ok(in->dst, temp_count)) {
                goto fail;
            }
            emit_store_imm_to_slot(
                b, &alloc.slots[local_count + in->dst], in->imm);
            break;
        case LI_IR_LOAD:
            if (!temp_ok(in->dst, temp_count) ||
                in->src1 < 0 || in->src1 >= local_count) {
                goto fail;
            }
            emit_copy_slot(b, &alloc.slots[local_count + in->dst],
                           &alloc.slots[in->src1]);
            break;
        case LI_IR_STORE:
            if (in->src1 < 0 || in->src1 >= local_count ||
                !temp_ok(in->src2, temp_count)) {
                goto fail;
            }
            emit_copy_slot(b, &alloc.slots[in->src1],
                           &alloc.slots[local_count + in->src2]);
            break;
        case LI_IR_MOVE:
            if (!temp_ok(in->dst, temp_count) ||
                !temp_ok(in->src1, temp_count)) {
                goto fail;
            }
            emit_copy_slot(b, &alloc.slots[local_count + in->dst],
                           &alloc.slots[local_count + in->src1]);
            break;
        case LI_IR_UNARY:
            if (!temp_ok(in->dst, temp_count) ||
                !temp_ok(in->src1, temp_count)) {
                goto fail;
            }
            emit_load_slot_to_reg(
                b, &alloc.slots[local_count + in->src1], X64_SCRATCH_EAX);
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
            emit_store_reg_to_slot(
                b, &alloc.slots[local_count + in->dst], X64_SCRATCH_EAX);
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
            if ((in->imm == LI_TT_SLASH || in->imm == LI_TT_PERCENT) &&
                temp_const != NULL && temp_const[in->src2] == 1 &&
                temp_value[in->src2] > 0) {
                /* 中文：常量正除数的除法/取模走无除法强度削减路径；除数为 1 时直接得商或 0。 */
                /* English: Constant positive divisors use a division-free strength-reduced path for divide/modulo; divisor 1 yields the dividend or 0. */
                int32_t divisor = temp_value[in->src2];
                bool want_rem = in->imm == LI_TT_PERCENT;
                emit_load_slot_to_reg(
                    b, &alloc.slots[local_count + in->src1],
                    X64_SCRATCH_EAX);
                if (divisor == 1) {
                    if (want_rem) {
                        static const uint8_t xor_eax[] = {0x31, 0xC0};
                        emit_raw(b, xor_eax, sizeof(xor_eax));
                    }
                } else {
                    emit_divmod_const(b, want_rem, (uint32_t)divisor);
                }
                emit_store_reg_to_slot(
                    b, &alloc.slots[local_count + in->dst], X64_SCRATCH_EAX);
                break;
            }
            emit_load_slot_to_reg(
                b, &alloc.slots[local_count + in->src1], X64_SCRATCH_EAX);
            emit_load_slot_to_reg(
                b, &alloc.slots[local_count + in->src2], X64_SCRATCH_ECX);
            if (!emit_binary_op(b, in->imm)) {
                goto fail;
            }
            emit_store_reg_to_slot(
                b, &alloc.slots[local_count + in->dst], X64_SCRATCH_EAX);
            break;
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
            uint32_t arg_bytes = (uint32_t)((uint32_t)in->arg_count * 8u);
            uint32_t area = (arg_bytes + 15u) & ~15u;
            emit_stack_adjust(b, true, area);
            for (int a = 0; a < in->arg_count; a++) {
                emit_load_slot_to_reg(
                    b, &alloc.slots[local_count + in->args[a]],
                    X64_SCRATCH_EAX);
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
            emit_store_reg_to_slot(
                b, &alloc.slots[local_count + in->dst], X64_SCRATCH_EAX);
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
            emit_load_slot_to_reg(
                b, &alloc.slots[local_count + in->src1], X64_SCRATCH_EAX);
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
    free(alloc.slots);
    return !b->oom;

fail:
    free(label_offsets);
    free(fixups.items);
    free(temp_const);
    free(temp_value);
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
