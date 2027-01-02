/* 中文：ARMv7E-M Thumb-2 裸机自研后端（M6，thumbv7em-none-eabihf）：
 *      IR -> LIOBJ1 对象（LI_OBJ_ARCH_THUMBV7EM），调用重定位 LI_RELOC_THUMB_BL22，
 *      由自研链接器合并为静态 ELF32（e_machine=EM_ARM，e_entry 置 Thumb 位）。
 *      寄存器约定：r7=fp（帧基准）、r13=sp、r14=lr、r0=返回值；分配 r4..r6
 *      三个被调用者保存寄存器，草稿 r3/r2/r1；参数全栈传递（每参数 8 字节槽，
 *      位于 [fp+total+8i]）。所有局部与溢出槽经 r7 相对 LDR.W/STR.W 访问，
 *      调用期间 SUB SP,#args 不改变 r7，故局部访问不受影响。
 *      指令：16 位 Thumb + 32 位 Thumb-2（LDR.W/STR.W、MOVW/MOVT、B.W/B<cond>.W、BL）；
 *      函数间 16 字节对齐（2 字节 NOP 填充）；32 位指令按半字对齐。
 *      除零：调用运行时 li_rt_idiv/imod，除数为 0 在运行时内 BKPT 陷阱
 *      （panic=abort 近似，LI-PANIC-0002）。
 * English: Self-built ARMv7E-M Thumb-2 bare-metal backend (M6,
 *      thumbv7em-none-eabihf): IR -> LIOBJ1 objects (LI_OBJ_ARCH_THUMBV7EM) with
 *      LI_RELOC_THUMB_BL22 call relocations, merged by the self-built linker into a
 *      static ELF32 image (e_machine=EM_ARM, e_entry has the Thumb bit set).
 *      Register convention: r7=fp (frame base), r13=sp, r14=lr, r0=return value;
 *      r4..r6 allocated (callee-saved), scratch r3/r2/r1; all arguments on the
 *      stack (8-byte slots at [fp+total+8i]). Locals and spill slots are accessed
 *      r7-relative via LDR.W/STR.W, so SUB SP,#args during calls does not disturb
 *      them. Instructions: 16-bit Thumb + 32-bit Thumb-2 (LDR.W/STR.W, MOVW/MOVT,
 *      B.W/B<cond>.W, BL); functions are 16-byte aligned (2-byte NOP padding); 32-bit
 *      instructions are halfword aligned. Divide-by-zero calls runtime
 *      li_rt_idiv/imod which traps with BKPT on zero divisor (panic=abort
 *      approximation, LI-PANIC-0002). */
#include "li/thumbv7em.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "li/base.h"
#include "li/lexer.h"
#include "li/object.h"

/* 中文：Thumb-2 后端寄存器约定（仅使用低寄存器 r0-r7，保证 16 位编码可用）：
 *      r0=返回值, r1/r2/r3=草稿, r4..r6=分配（被调用者保存）, r7=fp, r13=sp, r14=lr。 */
/* English: Thumb-2 register convention (only low registers r0-r7 so 16-bit
 *      encodings apply): r0=return, r1/r2/r3=scratch, r4..r6 allocated (callee-saved),
 *      r7=fp, r13=sp, r14=lr. */
#define THUMBV7EM_FIRST_REG 4
#define THUMBV7EM_MAX_REG_SLOTS 3
#define THUMBV7EM_SCRATCH1 3
#define THUMBV7EM_SCRATCH2 2
#define THUMBV7EM_SCRATCH_REM 1
#define THUMBV7EM_RESULT 0
#define THUMBV7EM_FP 7
#define THUMBV7EM_SP 13
#define THUMBV7EM_LR 14
#define THUMBV7EM_MAX_SP_OFFSET 4092u

#define THUMBV7EM_EQ 0u
#define THUMBV7EM_NE 1u
#define THUMBV7EM_HS 2u
#define THUMBV7EM_CC 3u
#define THUMBV7EM_GE 10u
#define THUMBV7EM_LT 11u
#define THUMBV7EM_GT 12u
#define THUMBV7EM_LE 13u
#define THUMBV7EM_AL 14u

typedef enum {
    THUMBV7EM_LOC_STACK = 0,
    THUMBV7EM_LOC_REG
} thumbv7em_loc_kind;

typedef struct {
    thumbv7em_loc_kind kind;
    int reg;   /* 中文：W 寄存器编号（kind==REG）。 / English: W register number (kind==REG). */
    int disp;  /* 中文：SP 相对字节偏移（kind==STACK）。 / English: SP-relative byte offset (kind==STACK). */
} thumbv7em_loc;

typedef struct {
    thumbv7em_loc *slots;
    int regs[THUMBV7EM_MAX_REG_SLOTS];
    int reg_count;
    int stack_count;
} thumbv7em_alloc;

typedef enum {
    THUMBV7EM_FIXUP_B = 0 /* 中文：Thumb-2 B.W/B<cond>.W（32 位占位，aux=条件码）。 */
} thumbv7em_fixup_kind;

typedef struct {
    size_t pos;        /* 中文：待回填指令字偏移。 / English: offset of the instruction word to patch. */
    uint32_t label;
    uint8_t kind;
    uint8_t aux;       /* 中文：CBZ/CBNZ 的寄存器编号。 / English: register number for CBZ/CBNZ. */
} thumbv7em_fixup_item;

typedef struct {
    thumbv7em_fixup_item *items;
    size_t count;
    size_t cap;
    bool oom;
} thumbv7em_fixups;

typedef struct {
    li_object *obj;
    const li_program *program;
    const li_ir_module *module;
    int *fn_symbols;
    size_t fn_count;
    bool split; /* 中文：按函数拆分对象模式；调用重定位以被调名导入符号解析。 / English: per-function object mode; call relocations resolve via callee-name import symbols. */
    bool oom;
} thumbv7em_builder;

typedef struct {
    int first;
    int last;
} thumbv7em_interval;

static void thumbv7em_mark_interval(thumbv7em_interval *iv, int total_slots,
                                    int slot, int pos)
{
    if (slot < 0 || slot >= total_slots) {
        return;
    }
    if (iv[slot].first == INT_MAX || pos < iv[slot].first) {
        iv[slot].first = pos;
    }
    if (pos > iv[slot].last) {
        iv[slot].last = pos;
    }
}

static void thumbv7em_bitset_set(uint64_t *bs, int bit)
{
    bs[bit >> 6] |= (uint64_t)1u << (bit & 63);
}

static void thumbv7em_bitset_clear(uint64_t *bs, int bit)
{
    bs[bit >> 6] &= ~((uint64_t)1u << (bit & 63));
}

static void thumbv7em_bitset_union(uint64_t *dst, const uint64_t *src,
                                   size_t words)
{
    for (size_t w = 0; w < words; w++) {
        dst[w] |= src[w];
    }
}

static void emit_u16(thumbv7em_builder *b, uint16_t insn)
{
    if (b->oom) {
        return;
    }
    uint8_t raw[2] = { (uint8_t)(insn & 0xFFu), (uint8_t)((insn >> 8) & 0xFFu) };
    if (b->obj->text.len > UINT32_MAX - 2u ||
        !li_object_append_text(b->obj, raw, sizeof(raw))) {
        b->oom = true;
    }
}

static void emit_u32n(thumbv7em_builder *b, uint32_t insn)
{
    if (b->oom) {
        return;
    }
    uint8_t raw[4] = {
        (uint8_t)(insn & 0xFFu),
        (uint8_t)((insn >> 8) & 0xFFu),
        (uint8_t)((insn >> 16) & 0xFFu),
        (uint8_t)((insn >> 24) & 0xFFu)
    };
    if (b->obj->text.len > UINT32_MAX - 4u ||
        !li_object_append_text(b->obj, raw, sizeof(raw))) {
        b->oom = true;
    }
}

static void emit_fixup_push(thumbv7em_fixups *f, size_t pos, uint32_t label,
                            thumbv7em_fixup_kind kind, uint8_t aux)
{
    if (f->oom) {
        return;
    }
    if (f->count == f->cap) {
        size_t cap = f->cap == 0 ? 16 : f->cap * 2u;
        thumbv7em_fixup_item *items = (thumbv7em_fixup_item *)
            realloc(f->items, cap * sizeof(thumbv7em_fixup_item));
        if (items == NULL) {
            f->oom = true;
            return;
        }
        f->items = items;
        f->cap = cap;
    }
    f->items[f->count].pos = pos;
    f->items[f->count].label = label;
    f->items[f->count].kind = (uint8_t)kind;
    f->items[f->count].aux = aux;
    f->count++;
}

static int find_function_thumbv7em(const li_program *program, const char *name,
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

/* 中文：Thumb-2 指令编码辅助（编码经 llvm-mc 黄金向量核对）。
 * English: Thumb-2 instruction encoders (verified against llvm-mc golden vectors). */
static void emit_sp_adjust(thumbv7em_builder *b, bool add, uint32_t value)
{
    /* 中文：用 16 位 ADD/SUB SP,#imm7*4（0xB000/0xB080 | imm7）分块调整栈；
     *      不起作用标志位，单条最多 508 字节，value 必须为 4 的倍数。 */
    /* English: Adjust SP with 16-bit ADD/SUB SP,#imm7*4 (0xB000/0xB080 | imm7)
     *      in chunks; flags are unaffected, each chunk covers up to 508 bytes and
     *      value must be a multiple of 4. */
    uint32_t remaining = value & ~3u;
    while (remaining != 0) {
        uint32_t chunk = remaining > 508u ? 508u : remaining;
        uint16_t insn = (uint16_t)((add ? 0xB000u : 0xB080u) | (chunk / 4u));
        emit_u16(b, insn);
        remaining -= chunk;
    }
}

static void emit_movs_imm8(thumbv7em_builder *b, int rd, uint32_t imm8)
{
    emit_u16(b, (uint16_t)(0x2000u | ((uint32_t)(rd & 7) << 8) | (imm8 & 0xFFu)));
}

static void emit_load_const(thumbv7em_builder *b, int rd, uint32_t value)
{
    uint32_t lo = value & 0xFFFFu;
    uint32_t hi = (value >> 16) & 0xFFFFu;
    if (hi == 0 && lo <= 255u) {
        emit_movs_imm8(b, rd, lo);
        return;
    }
    {
        uint32_t hw1 = 0xF240u | (((lo >> 11) & 1u) << 10) | ((lo >> 12) & 0xFu);
        uint32_t hw2 = (((lo >> 8) & 7u) << 12) | ((uint32_t)(rd & 7) << 8) | (lo & 0xFFu);
        emit_u32n(b, hw1 | (hw2 << 16));
    }
    if (hi != 0) {
        uint32_t hw1 = 0xF2C0u | (((hi >> 11) & 1u) << 10) | ((hi >> 12) & 0xFu);
        uint32_t hw2 = (((hi >> 8) & 7u) << 12) | ((uint32_t)(rd & 7) << 8) | (hi & 0xFFu);
        emit_u32n(b, hw1 | (hw2 << 16));
    }
}

static void emit_mov_reg(thumbv7em_builder *b, int rd, int rm)
{
    emit_u16(b, (uint16_t)(0x4600u | ((uint32_t)(rm & 15) << 3) | (uint32_t)(rd & 7)));
}

static void emit_ldr_fp(thumbv7em_builder *b, int rt, uint32_t off)
{
    uint32_t hw1 = 0xF8D7u;
    uint32_t hw2 = ((uint32_t)(rt & 15) << 12) | (off & 0xFFFu);
    emit_u32n(b, hw1 | (hw2 << 16));
}

static void emit_str_fp(thumbv7em_builder *b, int rt, uint32_t off)
{
    uint32_t hw1 = 0xF8C7u;
    uint32_t hw2 = ((uint32_t)(rt & 15) << 12) | (off & 0xFFFu);
    emit_u32n(b, hw1 | (hw2 << 16));
}

static void emit_ldr_sp(thumbv7em_builder *b, int rt, uint32_t off)
{
    uint32_t hw1 = 0xF8DDu;
    uint32_t hw2 = ((uint32_t)(rt & 15) << 12) | (off & 0xFFFu);
    emit_u32n(b, hw1 | (hw2 << 16));
}

static void emit_str_sp(thumbv7em_builder *b, int rt, uint32_t off)
{
    uint32_t hw1 = 0xF8CDu;
    uint32_t hw2 = ((uint32_t)(rt & 15) << 12) | (off & 0xFFFu);
    emit_u32n(b, hw1 | (hw2 << 16));
}

static void emit_load_slot(thumbv7em_builder *b, const thumbv7em_loc *loc, int rd)
{
    if (loc->kind == THUMBV7EM_LOC_REG) {
        emit_mov_reg(b, rd, loc->reg);
    } else {
        emit_ldr_fp(b, rd, (uint32_t)loc->disp);
    }
}

static void emit_store_slot(thumbv7em_builder *b, const thumbv7em_loc *loc, int rs)
{
    if (loc->kind == THUMBV7EM_LOC_REG) {
        emit_mov_reg(b, loc->reg, rs);
    } else {
        emit_str_fp(b, rs, (uint32_t)loc->disp);
    }
}

static void emit_copy_slot(thumbv7em_builder *b, const thumbv7em_loc *dst,
                           const thumbv7em_loc *src)
{
    if (dst->kind == THUMBV7EM_LOC_REG && src->kind == THUMBV7EM_LOC_REG) {
        emit_mov_reg(b, dst->reg, src->reg);
    } else if (dst->kind == THUMBV7EM_LOC_REG) {
        emit_ldr_fp(b, dst->reg, (uint32_t)src->disp);
    } else if (src->kind == THUMBV7EM_LOC_REG) {
        emit_str_fp(b, src->reg, (uint32_t)dst->disp);
    } else {
        emit_ldr_fp(b, THUMBV7EM_SCRATCH1, (uint32_t)src->disp);
        emit_str_fp(b, THUMBV7EM_SCRATCH1, (uint32_t)dst->disp);
    }
}

static void emit_add_reg(thumbv7em_builder *b, int rd, int rn, int rm)
{
    emit_u16(b, (uint16_t)(0x1800u | ((uint32_t)(rm & 7) << 6) |
                           ((uint32_t)(rn & 7) << 3) | (uint32_t)(rd & 7)));
}

static void emit_sub_reg(thumbv7em_builder *b, int rd, int rn, int rm)
{
    emit_u16(b, (uint16_t)(0x1A00u | ((uint32_t)(rm & 7) << 6) |
                           ((uint32_t)(rn & 7) << 3) | (uint32_t)(rd & 7)));
}

static void emit_mul_reg(thumbv7em_builder *b, int rd, int rn, int rm)
{
    if (rd != rn) {
        emit_mov_reg(b, rd, rn);
    }
    emit_u16(b, (uint16_t)(0x4340u | ((uint32_t)(rm & 7) << 3) | (uint32_t)(rd & 7)));
}

static void emit_neg_reg(thumbv7em_builder *b, int rd, int rn)
{
    emit_u16(b, (uint16_t)(0x4240u | ((uint32_t)(rn & 7) << 3) | (uint32_t)(rd & 7)));
}

static void emit_cmp_reg(thumbv7em_builder *b, int rn, int rm)
{
    emit_u16(b, (uint16_t)(0x4280u | ((uint32_t)(rm & 7) << 3) | (uint32_t)(rn & 7)));
}

static void emit_cmp_imm(thumbv7em_builder *b, int rn, uint32_t imm8)
{
    emit_u16(b, (uint16_t)(0x2800u | ((uint32_t)(rn & 7) << 8) | (imm8 & 0xFFu)));
}

/* 中文：MOV.W rd,#imm8（32 位，不改标志；IT 块内使用）。 */
/* English: MOV.W rd,#imm8 (32-bit, flag-neutral; used before an IT block). */
static void emit_movw_imm8(thumbv7em_builder *b, int rd, uint32_t imm8)
{
    uint32_t hw1 = 0xF04Fu;
    uint32_t hw2 = ((uint32_t)(rd & 7) << 8) | (imm8 & 0xFFu);
    emit_u32n(b, hw1 | (hw2 << 16));
}

static void emit_cset(thumbv7em_builder *b, int rd, uint32_t cond)
{
    /* 中文：先用不改标志的 MOV.W 清 0，再以 IT<cond> 条件执行 MOVS #1；
     *      不能先 MOVS #0，否则会破坏等待中的比较标志。 */
    /* English: clear with flag-neutral MOV.W #0, then conditionally execute
     *      MOVS #1 under IT<cond>; using MOVS #0 first would clobber the flags
     *      produced by the pending compare. */
    emit_movw_imm8(b, rd, 0);
    emit_u16(b, (uint16_t)(0xBF08u | ((cond & 15u) << 4)));
    emit_movs_imm8(b, rd, 1);
}

/* 中文：32 位 Thumb-2 条件/无条件分支编码（B<cond>.W T3 / B.W T4）。
 *      delta = target - (pos + 4)；pos 为分支指令起始字节偏移。 */
static uint32_t thumb_branch_word(uint32_t cond, int64_t delta)
{
    if (cond == THUMBV7EM_AL) {
        uint32_t s = (uint32_t)((uint64_t)delta >> 24) & 1u;
        uint32_t i1 = (uint32_t)((uint64_t)delta >> 23) & 1u;
        uint32_t i2 = (uint32_t)((uint64_t)delta >> 22) & 1u;
        uint32_t j1 = (i1 ^ 1u) ^ s;
        uint32_t j2 = (i2 ^ 1u) ^ s;
        uint32_t imm10 = ((uint32_t)delta >> 12) & 0x3FFu;
        uint32_t imm11 = ((uint32_t)delta >> 1) & 0x7FFu;
        uint32_t hw1 = 0xF000u | (s << 10) | imm10;
        uint32_t hw2 = 0x9000u | (j1 << 13) | (j2 << 11) | imm11;
        return hw1 | (hw2 << 16);
    }
    uint32_t s = (uint32_t)((uint64_t)delta >> 20) & 1u;
    uint32_t j1 = (uint32_t)((uint64_t)delta >> 18) & 1u;
    uint32_t j2 = (uint32_t)((uint64_t)delta >> 19) & 1u;
    uint32_t imm6 = ((uint32_t)delta >> 12) & 0x3Fu;
    uint32_t imm11 = ((uint32_t)delta >> 1) & 0x7FFu;
    uint32_t hw1 = 0xF000u | (s << 10) | ((cond & 15u) << 6) | imm6;
    uint32_t hw2 = 0x8000u | (j1 << 13) | (j2 << 11) | imm11;
    return hw1 | (hw2 << 16);
}

static uint32_t thumb_bl_word(int64_t delta)
{
    uint32_t s = (uint32_t)((uint64_t)delta >> 24) & 1u;
    uint32_t i1 = (uint32_t)((uint64_t)delta >> 23) & 1u;
    uint32_t i2 = (uint32_t)((uint64_t)delta >> 22) & 1u;
    uint32_t j1 = (i1 ^ 1u) ^ s;
    uint32_t j2 = (i2 ^ 1u) ^ s;
    uint32_t imm10 = ((uint32_t)delta >> 12) & 0x3FFu;
    uint32_t imm11 = ((uint32_t)delta >> 1) & 0x7FFu;
    uint32_t hw1 = 0xF000u | (s << 10) | imm10;
    uint32_t hw2 = 0xD000u | (j1 << 13) | (j2 << 11) | imm11;
    return hw1 | (hw2 << 16);
}

/* 中文：按指令读写语义返回 def 槽位号（-1 表示无），use 槽位写入 uses[0..2]；CALL 参数由调用方处理。 */
/* English: Return the def slot id (-1 if none) per instruction read/write semantics, write use slots into uses[0..2]; CALL arguments handled by the caller. */
static void thumbv7em_insn_use_def_sets(const li_ir_insn *in, int local_count,
                                   uint64_t *def_bits, int *def_slot,
                                   int *uses, int *use_count)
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
        thumbv7em_bitset_set(def_bits, def);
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
}

/* 中文：反向数据流不动点活跃分析，构造每个槽位的活跃区间 [first, last]；循环回边携带的活跃变量会覆盖整个循环范围（与 x86_64 后端同源实现）。 */
/* English: Backward dataflow fixed-point liveness analysis building the live interval [first, last] for each slot; loop-carried live values cover the whole loop (same scheme as the x86_64 backend). */
static bool thumbv7em_compute_intervals(const li_ir_function *irfn,
                                   const li_fn *src, int local_count,
                                   int temp_count, thumbv7em_interval *iv)
{
    int total_slots = local_count + temp_count;
    size_t n = irfn->insn_count;
    size_t words = ((size_t)total_slots + 63u) / 64u;
    if (n == 0 || words == 0) {
        for (size_t i = 0; i < src->param_count; i++) {
            thumbv7em_mark_interval(iv, total_slots, src->params[i].slot, 0);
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
    /* 中文：超大函数回退为全函数区间（保守但正确），避免活跃位图占用过多内存。 */
    /* English: Huge functions fall back to whole-function intervals (conservative but correct) to bound bitmap memory. */
    if (n > 4000000u || n * words > 4u * 1024u * 1024u) {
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
                    thumbv7em_bitset_union(
                        cur, live + (size_t)label_pos[in->dst] * words, words);
                }
                if (in->op != LI_IR_JUMP && (size_t)(i + 1) < n) {
                    thumbv7em_bitset_union(cur, live + (size_t)(i + 1) * words,
                                      words);
                }
            }
            memset(def_bits, 0, words * sizeof(uint64_t));
            int def_slot = -1;
            int uses[3];
            int use_count = 0;
            thumbv7em_insn_use_def_sets(in, local_count, def_bits, &def_slot, uses,
                                   &use_count);
            if (def_slot >= 0) {
                thumbv7em_bitset_clear(cur, def_slot);
            }
            for (int u = 0; u < use_count; u++) {
                if (uses[u] >= 0) {
                    thumbv7em_bitset_set(cur, uses[u]);
                }
            }
            if (in->op == LI_IR_CALL) {
                for (int a = 0; a < in->arg_count; a++) {
                    thumbv7em_bitset_set(cur, local_count + in->args[a]);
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
                    if (slot < total_slots) {
                        thumbv7em_mark_interval(iv, total_slots, slot, (int)i);
                    }
                    bits &= bits - 1u;
                }
            }
            const li_ir_insn *in = &irfn->insns[i];
            int def_slot = -1;
            thumbv7em_insn_use_def_sets(in, local_count, NULL, &def_slot, NULL,
                                   NULL);
            if (def_slot >= 0) {
                thumbv7em_mark_interval(iv, total_slots, def_slot, (int)i);
            }
        }
    }
    if (ok) {
        for (size_t i = 0; i < src->param_count; i++) {
            thumbv7em_mark_interval(iv, total_slots, src->params[i].slot, 0);
        }
    }
    free(label_pos);
    free(live);
    free(cur);
    free(def_bits);
    return ok;
}

/* 中文：活跃区间线性扫描分配 w19–w28；重叠则溢出到 SP 相对栈槽。 */
/* English: Linear-scan allocation over live intervals for w19-w28; overlaps spill to SP-relative stack slots. */
static bool thumbv7em_alloc_slots(thumbv7em_alloc *alloc, const li_ir_function *irfn,
                             const li_fn *src, int local_count,
                             int temp_count)
{
    int total_slots = local_count + temp_count;
    memset(alloc, 0, sizeof(*alloc));
    if (total_slots == 0) {
        return true;
    }
    alloc->slots = (thumbv7em_loc *)calloc((size_t)total_slots, sizeof(thumbv7em_loc));
    thumbv7em_interval *iv =
        (thumbv7em_interval *)malloc((size_t)total_slots * sizeof(thumbv7em_interval));
    int *next = (int *)malloc((size_t)total_slots * sizeof(int));
    size_t bucket_count = irfn->insn_count + 1u;
    int *head = (int *)malloc(bucket_count * sizeof(int));
    if (alloc->slots == NULL || iv == NULL || next == NULL || head == NULL) {
        free(alloc->slots);
        free(iv);
        free(next);
        free(head);
        alloc->slots = NULL;
        return false;
    }
    for (int i = 0; i < total_slots; i++) {
        alloc->slots[i].kind = THUMBV7EM_LOC_STACK;
        alloc->slots[i].reg = -1;
        alloc->slots[i].disp = -1;
        iv[i].first = INT_MAX;
        iv[i].last = -1;
        next[i] = -1;
    }
    for (size_t i = 0; i < bucket_count; i++) {
        head[i] = -1;
    }
    if (!thumbv7em_compute_intervals(irfn, src, local_count, temp_count, iv)) {
        free(alloc->slots);
        free(iv);
        free(next);
        free(head);
        alloc->slots = NULL;
        return false;
    }
    for (int i = total_slots - 1; i >= 0; i--) {
        if (iv[i].first == INT_MAX) {
            continue;
        }
        if (iv[i].first < 0 || (size_t)iv[i].first >= bucket_count) {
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
    int preferred[THUMBV7EM_MAX_REG_SLOTS];
    for (int r = 0; r < THUMBV7EM_MAX_REG_SLOTS; r++) {
        preferred[r] = THUMBV7EM_FIRST_REG + r;
    }
    bool reg_used[THUMBV7EM_MAX_REG_SLOTS];
    bool reg_ever[THUMBV7EM_MAX_REG_SLOTS];
    int reg_last[THUMBV7EM_MAX_REG_SLOTS];
    for (int r = 0; r < THUMBV7EM_MAX_REG_SLOTS; r++) {
        reg_used[r] = false;
        reg_ever[r] = false;
        reg_last[r] = -1;
    }
    for (size_t bkt = 0; bkt < bucket_count; bkt++) {
        for (int slot = head[bkt]; slot >= 0; slot = next[slot]) {
            int chosen = -1;
            for (int r = 0; r < THUMBV7EM_MAX_REG_SLOTS; r++) {
                if (reg_used[r] && reg_last[r] < iv[slot].first) {
                    reg_used[r] = false;
                }
                if (!reg_used[r] && chosen < 0) {
                    chosen = r;
                }
            }
            if (chosen >= 0) {
                alloc->slots[slot].kind = THUMBV7EM_LOC_REG;
                alloc->slots[slot].reg = preferred[chosen];
                reg_used[chosen] = true;
                reg_ever[chosen] = true;
                reg_last[chosen] = iv[slot].last;
            }
        }
    }
    /* 中文：为所有栈槽位分配连续编号；最终偏移在帧大小确定后重写。 */
    /* English: Assign contiguous ids to all stack slots; final offsets are rewritten once the frame size is known. */
    int spill_count = 0;
    for (int i = 0; i < total_slots; i++) {
        if (alloc->slots[i].kind == THUMBV7EM_LOC_STACK) {
            alloc->slots[i].disp = spill_count;
            spill_count++;
        }
    }
    alloc->stack_count = spill_count;
    for (int r = 0; r < THUMBV7EM_MAX_REG_SLOTS; r++) {
        if (reg_ever[r]) {
            alloc->regs[alloc->reg_count++] = preferred[r];
        }
    }
    free(iv);
    free(next);
    free(head);
    return true;
}

static bool thumbv7em_emit_function(thumbv7em_builder *b, size_t fn_index)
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
    thumbv7em_alloc alloc;
    if (!thumbv7em_alloc_slots(&alloc, irfn, src, local_count, temp_count)) {
        return false;
    }
    uint32_t save_base = 8u + (uint32_t)alloc.reg_count * 4u;
    uint32_t frame = ((uint32_t)alloc.stack_count * 4u + 15u) & ~15u;
    uint32_t total = save_base + frame;
    if (total > THUMBV7EM_MAX_SP_OFFSET) {
        free(alloc.slots);
        return false;
    }
    for (int i = 0; i < local_count + temp_count; i++) {
        if (alloc.slots[i].kind == THUMBV7EM_LOC_STACK) {
            alloc.slots[i].disp = (int)(save_base +
                                        (uint32_t)alloc.slots[i].disp * 4u);
        }
    }

    /* 中文：函数间 16 字节对齐（用 2 字节 NOP 0xBF00 填充，保持半字对齐）。 */
    /* English: Align functions to 16 bytes using 2-byte NOP 0xBF00 padding. */
    while ((b->obj->text.len % 16u) != 0) {
        emit_u16(b, 0xBF00u);
    }
    if (b->oom || b->obj->text.len > UINT32_MAX) {
        free(alloc.slots);
        return false;
    }
    b->obj->symbols[b->split ? 0 : (size_t)b->fn_symbols[fn_index]]
        .offset = (uint32_t)b->obj->text.len;

    uint32_t *label_offsets =
        (uint32_t *)malloc((size_t)(label_count + 1) * sizeof(uint32_t));
    if (label_offsets == NULL) {
        b->oom = true;
        free(alloc.slots);
        return false;
    }
    for (int i = 0; i <= label_count; i++) {
        label_offsets[i] = UINT32_MAX;
    }
    uint32_t ret_label = (uint32_t)label_count;
    thumbv7em_fixups fixups = {0};

    /* 中文：序言：SUB.W SP,#total；STR.W fp/lr；MOV fp,sp；保存 r4..r6；
     *      单元返回清 r0；参数从 [fp+total+8i] 读入分配槽位。 */
    /* English: Prologue: SUB.W SP,#total; STR.W fp/lr; MOV fp,sp; save r4..r6;
     *      clear r0 for unit returns; load parameters from [fp+total+8i]. */
    emit_sp_adjust(b, false, total);
    emit_str_sp(b, THUMBV7EM_FP, 0);
    emit_str_sp(b, THUMBV7EM_LR, 4);
    emit_mov_reg(b, THUMBV7EM_FP, THUMBV7EM_SP);
    for (int i = 0; i < alloc.reg_count; i++) {
        emit_str_sp(b, alloc.regs[i], 8u + (uint32_t)i * 4u);
    }
    if (src->return_type != NULL && src->return_type->kind == LI_TK_UNIT) {
        emit_movs_imm8(b, THUMBV7EM_RESULT, 0);
    }
    for (size_t i = 0; i < src->param_count; i++) {
        int slot = src->params[i].slot;
        uint32_t arg_off = total + (uint32_t)i * 8u;
        if (slot < 0 || slot >= local_count ||
            arg_off > THUMBV7EM_MAX_SP_OFFSET - 4u) {
            free(label_offsets);
            free(fixups.items);
            free(alloc.slots);
            return false;
        }
        const thumbv7em_loc *pslot = &alloc.slots[slot];
        if (pslot->kind == THUMBV7EM_LOC_REG) {
            emit_ldr_fp(b, pslot->reg, arg_off);
        } else {
            emit_ldr_fp(b, THUMBV7EM_SCRATCH1, arg_off);
            emit_store_slot(b, pslot, THUMBV7EM_SCRATCH1);
        }
    }

    for (size_t idx = 0; idx < irfn->insn_count && !b->oom; idx++) {
        const li_ir_insn *in = &irfn->insns[idx];
        switch (in->op) {
        case LI_IR_CONST:
            if (!temp_ok(in->dst, temp_count)) {
                goto fail;
            }
            emit_load_const(b, THUMBV7EM_SCRATCH1, in->imm);
            emit_store_slot(b, &alloc.slots[local_count + in->dst],
                            THUMBV7EM_SCRATCH1);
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
        case LI_IR_UNARY: {
            if (!temp_ok(in->dst, temp_count) ||
                !temp_ok(in->src1, temp_count)) {
                goto fail;
            }
            if (in->imm != LI_TT_MINUS && in->imm != LI_TT_BANG) {
                goto fail;
            }
            const thumbv7em_loc *udst = &alloc.slots[local_count + in->dst];
            const thumbv7em_loc *usrc = &alloc.slots[local_count + in->src1];
            emit_load_slot(b, usrc, THUMBV7EM_SCRATCH1);
            if (in->imm == LI_TT_MINUS) {
                emit_neg_reg(b, THUMBV7EM_SCRATCH1, THUMBV7EM_SCRATCH1);
            } else {
                emit_cmp_imm(b, THUMBV7EM_SCRATCH1, 0);
                emit_cset(b, THUMBV7EM_SCRATCH1, THUMBV7EM_EQ);
            }
            emit_store_slot(b, udst, THUMBV7EM_SCRATCH1);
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
            const thumbv7em_loc *bdst = &alloc.slots[local_count + in->dst];
            const thumbv7em_loc *bs1 = &alloc.slots[local_count + in->src1];
            const thumbv7em_loc *bs2 = &alloc.slots[local_count + in->src2];
            emit_load_slot(b, bs1, THUMBV7EM_SCRATCH1);
            emit_load_slot(b, bs2, THUMBV7EM_SCRATCH2);
            switch (in->imm) {
            case LI_TT_PLUS:
                emit_add_reg(b, THUMBV7EM_SCRATCH1, THUMBV7EM_SCRATCH1,
                             THUMBV7EM_SCRATCH2);
                break;
            case LI_TT_MINUS:
                emit_sub_reg(b, THUMBV7EM_SCRATCH1, THUMBV7EM_SCRATCH1,
                             THUMBV7EM_SCRATCH2);
                break;
            case LI_TT_STAR:
                emit_mul_reg(b, THUMBV7EM_SCRATCH1, THUMBV7EM_SCRATCH1,
                             THUMBV7EM_SCRATCH2);
                break;
            case LI_TT_SLASH:
            case LI_TT_PERCENT: {
                /* 中文：调用自研运行时 li_rt_idiv/imod（纯寄存器恢复除法）。
                 *      约定：SUB SP,#16 后在 [SP,#0]/[SP,#8] 放 a/b；
                 *      运行时叶子函数从入口 SP 读取，不触碰调用者保存帧。 */
                /* English: Call self-built runtime li_rt_idiv/imod (register-only
                 *      restoring division). Convention: SUB SP,#16 then a/b at
                 *      [SP,#0]/[SP,#8]; the leaf runtime reads from its entry SP
                 *      and never touches the caller's saved frame. */
                const char *rname = in->imm == LI_TT_SLASH
                                        ? "li_rt_idiv" : "li_rt_imod";
                size_t rlen = 10u;
                int rtsym = li_object_find_symbol(b->obj, rname, rlen);
                if (rtsym < 0) {
                    rtsym = li_object_add_symbol(
                        b->obj, rname, rlen, LI_OBJ_BIND_GLOBAL,
                        LI_OBJ_SEC_UNDEFINED, 0);
                }
                if (rtsym < 0) {
                    b->oom = true;
                    goto fail;
                }
                emit_sp_adjust(b, false, 16u);
                emit_str_sp(b, THUMBV7EM_SCRATCH1, 0);
                emit_str_sp(b, THUMBV7EM_SCRATCH2, 8);
                if (b->obj->text.len > UINT32_MAX - 4u) {
                    goto fail;
                }
                size_t call_pos = b->obj->text.len;
                emit_u32n(b, thumb_bl_word(0));
                if (li_object_add_reloc(b->obj, (uint32_t)call_pos,
                                        (uint32_t)rtsym,
                                        LI_RELOC_THUMB_BL22, 0) < 0) {
                    b->oom = true;
                    goto fail;
                }
                emit_sp_adjust(b, true, 16u);
                emit_mov_reg(b, THUMBV7EM_SCRATCH1, THUMBV7EM_RESULT);
                break;
            }
            case LI_TT_EQEQ:
            case LI_TT_NE:
            case LI_TT_LT:
            case LI_TT_LE:
            case LI_TT_GT:
            case LI_TT_GE: {
                uint32_t cond;
                switch (in->imm) {
                case LI_TT_EQEQ: cond = THUMBV7EM_EQ; break;
                case LI_TT_NE: cond = THUMBV7EM_NE; break;
                case LI_TT_LT: cond = THUMBV7EM_LT; break;
                case LI_TT_LE: cond = THUMBV7EM_LE; break;
                case LI_TT_GT: cond = THUMBV7EM_GT; break;
                default: cond = THUMBV7EM_GE; break;
                }
                emit_cmp_reg(b, THUMBV7EM_SCRATCH1, THUMBV7EM_SCRATCH2);
                emit_cset(b, THUMBV7EM_SCRATCH1, cond);
                break;
            }
            default:
                goto fail;
            }
            emit_store_slot(b, bdst, THUMBV7EM_SCRATCH1);
            break;
        }
        case LI_IR_CALL: {
            if (in->arg_count > 8 ||
                (in->arg_count > 0 && in->args == NULL) ||
                in->callee == NULL || !temp_ok(in->dst, temp_count)) {
                goto fail;
            }
            int callee = find_function_thumbv7em(program, in->callee,
                                                 in->callee_len);
            if (callee < 0 || (size_t)callee >= b->fn_count) {
                goto fail;
            }
            for (int a = 0; a < in->arg_count; a++) {
                if (!temp_ok(in->args[a], temp_count)) {
                    goto fail;
                }
            }
            uint32_t args_bytes = (uint32_t)in->arg_count * 8u;
            emit_sp_adjust(b, false, args_bytes);
            for (int a = 0; a < in->arg_count; a++) {
                uint32_t arg_off = (uint32_t)a * 8u;
                const thumbv7em_loc *argloc =
                    &alloc.slots[local_count + in->args[a]];
                if (argloc->kind == THUMBV7EM_LOC_REG) {
                    emit_str_sp(b, argloc->reg, arg_off);
                } else {
                    emit_ldr_fp(b, THUMBV7EM_SCRATCH1,
                                (uint32_t)argloc->disp);
                    emit_str_sp(b, THUMBV7EM_SCRATCH1, arg_off);
                }
            }
            if (b->oom || b->obj->text.len > UINT32_MAX - 4u) {
                goto fail;
            }
            size_t insn_pos = b->obj->text.len;
            emit_u32n(b, thumb_bl_word(0));
            int callee_sym;
            if (b->split) {
                callee_sym = li_object_find_symbol(b->obj, in->callee,
                                                   in->callee_len);
                if (callee_sym < 0) {
                    callee_sym = li_object_add_symbol(
                        b->obj, in->callee, in->callee_len,
                        LI_OBJ_BIND_GLOBAL, LI_OBJ_SEC_UNDEFINED, 0);
                }
                if (callee_sym < 0) {
                    b->oom = true;
                    goto fail;
                }
            } else {
                callee_sym = b->fn_symbols[callee];
            }
            if (li_object_add_reloc(b->obj, (uint32_t)insn_pos,
                                    (uint32_t)callee_sym,
                                    LI_RELOC_THUMB_BL22, 0) < 0) {
                b->oom = true;
                goto fail;
            }
            emit_sp_adjust(b, true, args_bytes);
            emit_store_slot(b, &alloc.slots[local_count + in->dst],
                            THUMBV7EM_RESULT);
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
                b->obj->text.len > UINT32_MAX - 4u) {
                goto fail;
            }
            emit_fixup_push(&fixups, b->obj->text.len, (uint32_t)in->dst,
                            THUMBV7EM_FIXUP_B, (uint8_t)THUMBV7EM_AL);
            emit_u32n(b, thumb_branch_word(THUMBV7EM_AL, 0));
            break;
        case LI_IR_JUMP_IF_FALSE:
        case LI_IR_JUMP_IF_TRUE:
            if (!temp_ok(in->src1, temp_count) ||
                in->dst < 0 || in->dst >= label_count ||
                b->obj->text.len > UINT32_MAX - 4u) {
                goto fail;
            }
            {
                const thumbv7em_loc *cloc =
                    &alloc.slots[local_count + in->src1];
                int cond_reg = THUMBV7EM_SCRATCH1;
                if (cloc->kind == THUMBV7EM_LOC_REG) {
                    cond_reg = cloc->reg;
                } else {
                    emit_load_slot(b, cloc, THUMBV7EM_SCRATCH1);
                }
                uint32_t cond = in->op == LI_IR_JUMP_IF_FALSE
                                    ? THUMBV7EM_EQ : THUMBV7EM_NE;
                emit_cmp_imm(b, cond_reg, 0);
                emit_fixup_push(&fixups, b->obj->text.len,
                                (uint32_t)in->dst, THUMBV7EM_FIXUP_B,
                                (uint8_t)cond);
                emit_u32n(b, thumb_branch_word(cond, 0));
            }
            break;
        case LI_IR_RETURN:
            if (in->src1 >= 0 && !temp_ok(in->src1, temp_count)) {
                goto fail;
            }
            if (in->src1 < 0) {
                emit_movs_imm8(b, THUMBV7EM_RESULT, 0);
            } else {
                emit_load_slot(b, &alloc.slots[local_count + in->src1],
                               THUMBV7EM_RESULT);
            }
            if (b->obj->text.len > UINT32_MAX - 4u) {
                goto fail;
            }
            emit_fixup_push(&fixups, b->obj->text.len, ret_label,
                            THUMBV7EM_FIXUP_B, (uint8_t)THUMBV7EM_AL);
            emit_u32n(b, thumb_branch_word(THUMBV7EM_AL, 0));
            break;
        default:
            goto fail;
        }
    }
    if (b->oom || fixups.oom || b->obj->text.len > UINT32_MAX - 4u) {
        goto fail;
    }
    label_offsets[ret_label] = (uint32_t)b->obj->text.len;
    /* 中文：收尾：恢复 r4..r6、lr/fp，ADD.W SP,#total，BX LR。 */
    /* English: Epilogue: restore r4..r6, lr/fp, ADD.W SP,#total, BX LR. */
    for (int i = 0; i < alloc.reg_count; i++) {
        emit_ldr_sp(b, alloc.regs[i], 8u + (uint32_t)i * 4u);
    }
    emit_ldr_sp(b, THUMBV7EM_LR, 4);
    emit_ldr_sp(b, THUMBV7EM_FP, 0);
    emit_sp_adjust(b, true, total);
    emit_u16(b, 0x4770u); /* bx lr */
    if (b->oom) {
        goto fail;
    }
    for (size_t i = 0; i < fixups.count; i++) {
        const thumbv7em_fixup_item *f = &fixups.items[i];
        if (f->label > ret_label ||
            label_offsets[f->label] == UINT32_MAX) {
            goto fail;
        }
        size_t pos = f->pos;
        if (pos > b->obj->text.len || b->obj->text.len - pos < 4u ||
            (pos & 1u) != 0u) {
            goto fail;
        }
        int64_t delta = (int64_t)label_offsets[f->label] - (int64_t)pos - 4;
        uint32_t cond = (uint32_t)f->aux;
        int64_t limit = cond == THUMBV7EM_AL ? (1LL << 24) : (1LL << 20);
        if ((delta & 1) != 0 || delta < -limit || delta > limit - 2) {
            goto fail;
        }
        uint32_t word = thumb_branch_word(cond, delta);
        b->obj->text.data[pos + 0] = (uint8_t)(word & 0xFFu);
        b->obj->text.data[pos + 1] = (uint8_t)((word >> 8) & 0xFFu);
        b->obj->text.data[pos + 2] = (uint8_t)((word >> 16) & 0xFFu);
        b->obj->text.data[pos + 3] = (uint8_t)((word >> 24) & 0xFFu);
    }
    free(label_offsets);
    free(fixups.items);
    free(alloc.slots);
    return !b->oom;

fail:
    free(label_offsets);
    free(fixups.items);
    free(alloc.slots);
    return false;
}

bool li_thumbv7em_codegen_object(const li_program *program,
                               const li_ir_module *module, li_object *out)
{
    if (program == NULL || module == NULL || out == NULL) {
        return false;
    }
    li_object_init(out, LI_OBJ_ARCH_THUMBV7EM);
    if (module->oom || module->unsupported ||
        module->fn_count != program->fn_count ||
        module->entry_fn < 0 ||
        (size_t)module->entry_fn >= program->fn_count) {
        li_object_free(out);
        return false;
    }
    thumbv7em_builder b;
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
        if (!thumbv7em_emit_function(&b, i)) {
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

/* 中文：按函数拆分生成目标对象；select 非空时仅生成 select[i] 非零的函数，未选中的 out_objs[i] 保持调用方原状；失败时已初始化对象由调用方统一释放。 */
/* English: Emit per-function objects; when select is non-NULL only functions with select[i] nonzero are emitted and unselected out_objs[i] are left untouched; initialized objects are freed uniformly by the caller on failure. */
bool li_thumbv7em_codegen_objects(const li_program *program,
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
    thumbv7em_builder b;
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
        li_object *obj = &out_objs[i];
        li_object_init(obj, LI_OBJ_ARCH_THUMBV7EM);
        b.obj = obj;
        if (li_object_add_symbol(obj, fn->name, fn->len,
                                 LI_OBJ_BIND_GLOBAL, LI_OBJ_SEC_TEXT,
                                 0) != 0) {
            return false;
        }
        if (!thumbv7em_emit_function(&b, i) || b.oom) {
            return false;
        }
    }
    return true;
}
