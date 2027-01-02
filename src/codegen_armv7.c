/* 中文：ARMv7 Linux 自研后端（M6）：IR -> 自研 LIOBJ1 对象（LI_OBJ_ARCH_ARMV7），
 *      调用重定位 LI_RELOC_ARMV7_CALL24，自研链接器合并为静态 ELF64。
 *      寄存器分配：活跃区间线性扫描，分配 w19–w28（被调用者保存，跨调用存活，
 *      与 x86_64 非易失方案对应）；瞬时草稿寄存器 w9/w10；返回值/参数经 w0。
 *      帧布局（fp=x29，函数体期 SP=fp）：[SP,#0]=x29、[SP,#8]=x30、保存的 W 对自
 *      [SP,#16+16i]、溢出槽 [SP,#16+16*对数+4k]；调用时先 SUB SP,#args 在调用者帧
 *      下方开辟参数区（被调者帧再落于其下，与调用者帧绝不重叠），参数写 [SP,#8a]，
 *      BL 时被调者入口 SP=S、参数位于 S+8a，即被调者 fp+被调者total+8a，返回后
 *      ADD SP,#args 回收。
 *      除零：SDIV 前以 CBZ->BRK 陷阱守卫（近似 panic=abort，LI-PANIC-0002；
 *      MIN/-1 与溢出检查与 x86_64 同为后续工作）。
 * English: Self-built ARMv7 Linux backend (M6): IR -> self-built LIOBJ1 objects
 *      (LI_OBJ_ARCH_ARMV7) with LI_RELOC_ARMV7_CALL24 call relocations, merged
 *      by the self-built linker into a static ELF64 image. Register allocation:
 *      linear scan over live intervals assigning w19-w28 (callee-saved, survive
 *      calls, mirroring the x86_64 non-volatile scheme); transient scratch w9/w10;
 *      return value and parameters flow through w0. Frame layout (fp=x29, body-time
 *      SP=fp): [SP,#0]=x29, [SP,#8]=x30, saved W pairs at [SP,#16+16i], spill slots
 *      at [SP,#16+16*pairs+4k]; at calls SUB SP,#args first opens the argument
 *      area below the caller's frame (the callee's frame lands below it and never
 *      overlaps the caller's frame), arguments go to [SP,#8a]; at BL the callee's
 *      entry SP=S with arguments at S+8a, i.e. callee fp + callee total + 8a; ADD
 *      SP,#args reclaims the area after return.
 *      Divide-by-zero: a CBZ->BRK trap guard precedes SDIV (panic=abort
 *      approximation, LI-PANIC-0002; MIN/-1 and overflow checks remain future work
 *      identically to x86_64). */
#include "li/armv7.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "li/base.h"
#include "li/lexer.h"
#include "li/object.h"

/* 中文：ARMv7（ARM 模式）自研 ABI：r13=sp、r11=fp、r14=lr、r0=返回值；
 *      分配 r4..r10（7 个被调用者保存寄存器）；草稿 r12/r2；全栈传参。
 * English: ARMv7 (ARM mode) self-built ABI: r13=sp, r11=fp, r14=lr, r0=return;
 *      allocate r4..r10 (7 callee-saved registers); scratch r12/r2; stack args. */
#define ARMV7_FIRST_REG 4
#define ARMV7_MAX_REG_SLOTS 7
#define ARMV7_SCRATCH1 12
#define ARMV7_SCRATCH2 2
#define ARMV7_SCRATCH_REM 3
#define ARMV7_RESULT 0
#define ARMV7_FP 11
#define ARMV7_SP 13
#define ARMV7_LR 14
#define ARMV7_MAX_SP_OFFSET 4092u

#define ARMV7_EQ 0u
#define ARMV7_NE 1u
#define ARMV7_GE 10u
#define ARMV7_LT 11u
#define ARMV7_GT 12u
#define ARMV7_LE 13u

typedef enum {
    ARMV7_LOC_STACK = 0,
    ARMV7_LOC_REG
} armv7_loc_kind;

typedef struct {
    armv7_loc_kind kind;
    int reg;   /* 中文：W 寄存器编号（kind==REG）。 / English: W register number (kind==REG). */
    int disp;  /* 中文：SP 相对字节偏移（kind==STACK）。 / English: SP-relative byte offset (kind==STACK). */
} armv7_loc;

typedef struct {
    armv7_loc *slots;
    int regs[ARMV7_MAX_REG_SLOTS];
    int reg_count;
    int stack_count;
} armv7_alloc;

typedef enum {
    ARMV7_FIXUP_B24 = 0 /* 中文：ARM B/B<cond> 24 位字偏移；aux 存条件码。 */
} armv7_fixup_kind;

typedef struct {
    size_t pos;        /* 中文：待回填指令字偏移。 / English: offset of the instruction word to patch. */
    uint32_t label;
    uint8_t kind;
    uint8_t aux;       /* 中文：CBZ/CBNZ 的寄存器编号。 / English: register number for CBZ/CBNZ. */
} armv7_fixup_item;

typedef struct {
    armv7_fixup_item *items;
    size_t count;
    size_t cap;
    bool oom;
} armv7_fixups;

typedef struct {
    li_object *obj;
    const li_program *program;
    const li_ir_module *module;
    int *fn_symbols;
    size_t fn_count;
    bool split; /* 中文：按函数拆分对象模式；调用重定位以被调名导入符号解析。 / English: per-function object mode; call relocations resolve via callee-name import symbols. */
    bool oom;
} armv7_builder;

static void emit_u32n(armv7_builder *b, uint32_t insn)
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

static void emit_fixup_push(armv7_fixups *f, size_t pos, uint32_t label,
                            armv7_fixup_kind kind, uint8_t aux)
{
    if (f->oom) {
        return;
    }
    if (f->count == f->cap) {
        size_t cap = f->cap == 0 ? 16 : f->cap * 2u;
        armv7_fixup_item *items = (armv7_fixup_item *)
            realloc(f->items, cap * sizeof(armv7_fixup_item));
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

static int find_function_armv7(const li_program *program, const char *name,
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

/* 中文：ARMv7（ARM 模式）指令编码辅助。 / English: ARMv7 (ARM-mode) instruction encoders. */
static uint32_t armv7_nop(void)
{
    return 0xE1A00000u; /* MOV r0, r0 */
}

static uint32_t armv7_mov_imm(int rd, uint32_t value)
{
    return 0xE3A00000u | ((uint32_t)(rd & 15) << 12) | (value & 0xFFu);
}

static uint32_t armv7_orr_byte(int rd, uint32_t byte, int rot)
{
    /* 中文：ORR rd, rd, #ROR(byte, 2*rot)。 */
    return 0xE3800000u | ((uint32_t)(rd & 15) << 16) |
           ((uint32_t)(rd & 15) << 12) | ((uint32_t)rot << 8) |
           (byte & 0xFFu);
}

static uint32_t armv7_mov_reg(int rd, int rm)
{
    return 0xE1A00000u | ((uint32_t)(rd & 15) << 12) | (uint32_t)(rm & 15);
}

static uint32_t armv7_add_reg(int rd, int rn, int rm)
{
    return 0xE0800000u | ((uint32_t)(rn & 15) << 16) |
           ((uint32_t)(rd & 15) << 12) | (uint32_t)(rm & 15);
}

static uint32_t armv7_sub_reg(int rd, int rn, int rm)
{
    return 0xE0400000u | ((uint32_t)(rn & 15) << 16) |
           ((uint32_t)(rd & 15) << 12) | (uint32_t)(rm & 15);
}

static uint32_t armv7_rsb_imm(int rd, int rn, uint32_t imm8)
{
    return 0xE2600000u | ((uint32_t)(rn & 15) << 16) |
           ((uint32_t)(rd & 15) << 12) | (imm8 & 0xFFu);
}

static uint32_t armv7_mul_reg(int rd, int rn, int rm)
{
    return 0xE0000090u | ((uint32_t)(rd & 15) << 16) |
           ((uint32_t)(rm & 15) << 8) | (uint32_t)(rn & 15);
}

static uint32_t armv7_cmp_reg(int rn, int rm)
{
    return 0xE1500000u | ((uint32_t)(rn & 15) << 16) |
           (uint32_t)(rm & 15);
}

static uint32_t armv7_cmp_imm(int rn, uint32_t imm8)
{
    return 0xE3500000u | ((uint32_t)(rn & 15) << 16) |
           (imm8 & 0xFFu);
}

static void armv7_emit_cset(armv7_builder *b, int rd, uint32_t cond)
{
    emit_u32n(b, armv7_mov_imm(rd, 0));
    emit_u32n(b, ((cond & 15u) << 28) | 0x03A00001u |
                 ((uint32_t)(rd & 15) << 12)); /* MOV<cond> rd, #1 */
}

static uint32_t armv7_ldr_w_sp(int rt, uint32_t byte_off)
{
    return 0xE59D0000u | ((uint32_t)(rt & 15) << 12) | (byte_off & 0xFFFu);
}

static uint32_t armv7_str_w_sp(int rt, uint32_t byte_off)
{
    return 0xE58D0000u | ((uint32_t)(rt & 15) << 12) | (byte_off & 0xFFFu);
}

static uint32_t armv7_ldr_w_fp(int rt, uint32_t byte_off)
{
    return 0xE59B0000u | ((uint32_t)(rt & 15) << 12) | (byte_off & 0xFFFu);
}

static uint32_t armv7_b(uint32_t cond, int32_t imm24)
{
    return ((cond & 15u) << 28) | 0x0A000000u |
           ((uint32_t)imm24 & 0x00FFFFFFu);
}

static uint32_t armv7_bl(int32_t imm24)
{
    return 0xEB000000u | ((uint32_t)imm24 & 0x00FFFFFFu);
}

static uint32_t armv7_ret(void)
{
    return 0xE12FFF1Eu; /* BX LR */
}

/* 中文：ADD/SUB SP, SP, #N（按 12 位立即数拆分）。 */
/* English: ADD/SUB SP, SP, #N (split into 12-bit immediate chunks). */
static void emit_sp_adjust(armv7_builder *b, bool add, uint32_t value)
{
    uint32_t remaining = value;
    while (remaining != 0) {
        uint32_t chunk = remaining > 1020u ? 1020u : remaining;
        emit_u32n(b, add ? (0xE28DD000u | chunk) : (0xE24DD000u | chunk));
        remaining -= chunk;
    }
    if (value == 0) {
        emit_u32n(b, armv7_nop());
    }
}

/* 中文：逐字节发射 32 位常量（MOV + 至多三条 ORR）。 */
/* English: Emit a 32-bit constant byte-by-byte (MOV + up to three ORRs). */
static void emit_load_const(armv7_builder *b, int rd, uint32_t value)
{
    emit_u32n(b, armv7_mov_imm(rd, value & 0xFFu));
    if ((value >> 8) & 0xFFu) {
        emit_u32n(b, armv7_orr_byte(rd, (value >> 8) & 0xFFu, 12));
    }
    if ((value >> 16) & 0xFFu) {
        emit_u32n(b, armv7_orr_byte(rd, (value >> 16) & 0xFFu, 8));
    }
    if ((value >> 24) & 0xFFu) {
        emit_u32n(b, armv7_orr_byte(rd, (value >> 24) & 0xFFu, 4));
    }
}

static void emit_load_slot(armv7_builder *b, const armv7_loc *loc, int rd)
{
    if (loc->kind == ARMV7_LOC_REG) {
        emit_u32n(b, armv7_mov_reg(rd, loc->reg));
    } else {
        emit_u32n(b, armv7_ldr_w_sp(rd, (uint32_t)loc->disp));
    }
}

static void emit_store_slot(armv7_builder *b, const armv7_loc *loc, int rs)
{
    if (loc->kind == ARMV7_LOC_REG) {
        emit_u32n(b, armv7_mov_reg(loc->reg, rs));
    } else {
        emit_u32n(b, armv7_str_w_sp(rs, (uint32_t)loc->disp));
    }
}

static void emit_copy_slot(armv7_builder *b, const armv7_loc *dst,
                           const armv7_loc *src)
{
    if (dst->kind == ARMV7_LOC_REG && src->kind == ARMV7_LOC_REG) {
        emit_u32n(b, armv7_mov_reg(dst->reg, src->reg));
    } else if (dst->kind == ARMV7_LOC_REG) {
        emit_u32n(b, armv7_ldr_w_sp(dst->reg, (uint32_t)src->disp));
    } else if (src->kind == ARMV7_LOC_REG) {
        emit_u32n(b, armv7_str_w_sp(src->reg, (uint32_t)dst->disp));
    } else {
        emit_u32n(b, armv7_ldr_w_sp(ARMV7_SCRATCH1, (uint32_t)src->disp));
        emit_u32n(b, armv7_str_w_sp(ARMV7_SCRATCH1, (uint32_t)dst->disp));
    }
}

typedef struct {
    int first;
    int last;
} armv7_interval;

static void armv7_mark_interval(armv7_interval *iv, int total_slots, int slot,
                               int pos)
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

static void armv7_bitset_set(uint64_t *bs, int bit)
{
    bs[bit >> 6] |= (uint64_t)1u << (bit & 63);
}

static void armv7_bitset_clear(uint64_t *bs, int bit)
{
    bs[bit >> 6] &= ~((uint64_t)1u << (bit & 63));
}

static void armv7_bitset_union(uint64_t *dst, const uint64_t *src, size_t words)
{
    for (size_t w = 0; w < words; w++) {
        dst[w] |= src[w];
    }
}

/* 中文：按指令读写语义返回 def 槽位号（-1 表示无），use 槽位写入 uses[0..2]；CALL 参数由调用方处理。 */
/* English: Return the def slot id (-1 if none) per instruction read/write semantics, write use slots into uses[0..2]; CALL arguments handled by the caller. */
static void armv7_insn_use_def_sets(const li_ir_insn *in, int local_count,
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
        armv7_bitset_set(def_bits, def);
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
static bool armv7_compute_intervals(const li_ir_function *irfn,
                                   const li_fn *src, int local_count,
                                   int temp_count, armv7_interval *iv)
{
    int total_slots = local_count + temp_count;
    size_t n = irfn->insn_count;
    size_t words = ((size_t)total_slots + 63u) / 64u;
    if (n == 0 || words == 0) {
        for (size_t i = 0; i < src->param_count; i++) {
            armv7_mark_interval(iv, total_slots, src->params[i].slot, 0);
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
                    armv7_bitset_union(
                        cur, live + (size_t)label_pos[in->dst] * words, words);
                }
                if (in->op != LI_IR_JUMP && (size_t)(i + 1) < n) {
                    armv7_bitset_union(cur, live + (size_t)(i + 1) * words,
                                      words);
                }
            }
            memset(def_bits, 0, words * sizeof(uint64_t));
            int def_slot = -1;
            int uses[3];
            int use_count = 0;
            armv7_insn_use_def_sets(in, local_count, def_bits, &def_slot, uses,
                                   &use_count);
            if (def_slot >= 0) {
                armv7_bitset_clear(cur, def_slot);
            }
            for (int u = 0; u < use_count; u++) {
                if (uses[u] >= 0) {
                    armv7_bitset_set(cur, uses[u]);
                }
            }
            if (in->op == LI_IR_CALL) {
                for (int a = 0; a < in->arg_count; a++) {
                    armv7_bitset_set(cur, local_count + in->args[a]);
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
                        armv7_mark_interval(iv, total_slots, slot, (int)i);
                    }
                    bits &= bits - 1u;
                }
            }
            const li_ir_insn *in = &irfn->insns[i];
            int def_slot = -1;
            armv7_insn_use_def_sets(in, local_count, NULL, &def_slot, NULL,
                                   NULL);
            if (def_slot >= 0) {
                armv7_mark_interval(iv, total_slots, def_slot, (int)i);
            }
        }
    }
    if (ok) {
        for (size_t i = 0; i < src->param_count; i++) {
            armv7_mark_interval(iv, total_slots, src->params[i].slot, 0);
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
static bool armv7_alloc_slots(armv7_alloc *alloc, const li_ir_function *irfn,
                             const li_fn *src, int local_count,
                             int temp_count)
{
    int total_slots = local_count + temp_count;
    memset(alloc, 0, sizeof(*alloc));
    if (total_slots == 0) {
        return true;
    }
    alloc->slots = (armv7_loc *)calloc((size_t)total_slots, sizeof(armv7_loc));
    armv7_interval *iv =
        (armv7_interval *)malloc((size_t)total_slots * sizeof(armv7_interval));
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
        alloc->slots[i].kind = ARMV7_LOC_STACK;
        alloc->slots[i].reg = -1;
        alloc->slots[i].disp = -1;
        iv[i].first = INT_MAX;
        iv[i].last = -1;
        next[i] = -1;
    }
    for (size_t i = 0; i < bucket_count; i++) {
        head[i] = -1;
    }
    if (!armv7_compute_intervals(irfn, src, local_count, temp_count, iv)) {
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
    int preferred[ARMV7_MAX_REG_SLOTS];
    for (int r = 0; r < ARMV7_MAX_REG_SLOTS; r++) {
        preferred[r] = ARMV7_FIRST_REG + r;
    }
    bool reg_used[ARMV7_MAX_REG_SLOTS];
    bool reg_ever[ARMV7_MAX_REG_SLOTS];
    int reg_last[ARMV7_MAX_REG_SLOTS];
    for (int r = 0; r < ARMV7_MAX_REG_SLOTS; r++) {
        reg_used[r] = false;
        reg_ever[r] = false;
        reg_last[r] = -1;
    }
    for (size_t bkt = 0; bkt < bucket_count; bkt++) {
        for (int slot = head[bkt]; slot >= 0; slot = next[slot]) {
            int chosen = -1;
            for (int r = 0; r < ARMV7_MAX_REG_SLOTS; r++) {
                if (reg_used[r] && reg_last[r] < iv[slot].first) {
                    reg_used[r] = false;
                }
                if (!reg_used[r] && chosen < 0) {
                    chosen = r;
                }
            }
            if (chosen >= 0) {
                alloc->slots[slot].kind = ARMV7_LOC_REG;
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
        if (alloc->slots[i].kind == ARMV7_LOC_STACK) {
            alloc->slots[i].disp = spill_count;
            spill_count++;
        }
    }
    alloc->stack_count = spill_count;
    for (int r = 0; r < ARMV7_MAX_REG_SLOTS; r++) {
        if (reg_ever[r]) {
            alloc->regs[alloc->reg_count++] = preferred[r];
        }
    }
    free(iv);
    free(next);
    free(head);
    return true;
}

static bool armv7_emit_function(armv7_builder *b, size_t fn_index)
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
    armv7_alloc alloc;
    if (!armv7_alloc_slots(&alloc, irfn, src, local_count, temp_count)) {
        return false;
    }
    uint32_t save_base = 8u + (uint32_t)alloc.reg_count * 4u;
    uint32_t frame = ((uint32_t)alloc.stack_count * 4u + 15u) & ~15u;
    uint32_t total = save_base + frame;
    if (total > ARMV7_MAX_SP_OFFSET) {
        /* 中文：超过 SP 相对 imm12 寻址范围时显式失败。 */
        /* English: Fail explicitly beyond the SP-relative imm12 addressing range. */
        free(alloc.slots);
        return false;
    }
    /* 中文：溢出槽最终偏移 = save_base + 4*k。 */
    /* English: Final spill offset = save_base + 4*k. */
    for (int i = 0; i < local_count + temp_count; i++) {
        if (alloc.slots[i].kind == ARMV7_LOC_STACK) {
            alloc.slots[i].disp = (int)(save_base +
                                        (uint32_t)alloc.slots[i].disp * 4u);
        }
    }

    /* 中文：函数间 16 字节对齐。 / English: Align functions to 16 bytes. */
    while ((b->obj->text.len % 16u) != 0) {
        emit_u32n(b, armv7_nop());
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
    armv7_fixups fixups = {0};

    /* 中文：序言：SUB SP,#total；STR fp,lr；MOV fp,SP；保存 r4..r10；单元返回清 r0。 */
    /* English: Prologue: SUB SP,#total; STR fp,lr; MOV fp,SP; save r4..r10; clear r0 for unit returns. */
    emit_sp_adjust(b, false, total);
    emit_u32n(b, armv7_str_w_sp(ARMV7_FP, 0));
    emit_u32n(b, armv7_str_w_sp(ARMV7_LR, 4));
    emit_u32n(b, armv7_mov_reg(ARMV7_FP, ARMV7_SP));
    for (int i = 0; i < alloc.reg_count; i++) {
        emit_u32n(b, armv7_str_w_sp(alloc.regs[i], 8u + (uint32_t)i * 4u));
    }
    if (src->return_type != NULL && src->return_type->kind == LI_TK_UNIT) {
        emit_u32n(b, armv7_mov_imm(ARMV7_RESULT, 0));
    }
    for (size_t i = 0; i < src->param_count; i++) {
        int slot = src->params[i].slot;
        uint32_t arg_off = total + (uint32_t)i * 8u;
        if (slot < 0 || slot >= local_count || arg_off > ARMV7_MAX_SP_OFFSET - 4u) {
            free(label_offsets);
            free(fixups.items);
            free(alloc.slots);
            return false;
        }
        const armv7_loc *pslot = &alloc.slots[slot];
        if (pslot->kind == ARMV7_LOC_REG) {
            emit_u32n(b, armv7_ldr_w_fp(pslot->reg, arg_off));
        } else {
            emit_u32n(b, armv7_ldr_w_fp(ARMV7_SCRATCH1, arg_off));
            emit_store_slot(b, pslot, ARMV7_SCRATCH1);
        }
    }

    for (size_t idx = 0; idx < irfn->insn_count && !b->oom; idx++) {
        const li_ir_insn *in = &irfn->insns[idx];
        switch (in->op) {
        case LI_IR_CONST:
            if (!temp_ok(in->dst, temp_count)) {
                goto fail;
            }
            emit_load_const(b, ARMV7_SCRATCH1, in->imm);
            emit_store_slot(b, &alloc.slots[local_count + in->dst],
                            ARMV7_SCRATCH1);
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
            const armv7_loc *udst = &alloc.slots[local_count + in->dst];
            const armv7_loc *usrc = &alloc.slots[local_count + in->src1];
            emit_load_slot(b, usrc, ARMV7_SCRATCH1);
            if (in->imm == LI_TT_MINUS) {
                emit_u32n(b, armv7_rsb_imm(ARMV7_SCRATCH1, ARMV7_SCRATCH1, 0));
            } else {
                emit_u32n(b, armv7_cmp_imm(ARMV7_SCRATCH1, 0));
                armv7_emit_cset(b, ARMV7_SCRATCH1, ARMV7_EQ);
            }
            emit_store_slot(b, udst, ARMV7_SCRATCH1);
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
            const armv7_loc *bdst = &alloc.slots[local_count + in->dst];
            const armv7_loc *bs1 = &alloc.slots[local_count + in->src1];
            const armv7_loc *bs2 = &alloc.slots[local_count + in->src2];
            emit_load_slot(b, bs1, ARMV7_SCRATCH1);
            emit_load_slot(b, bs2, ARMV7_SCRATCH2);
            switch (in->imm) {
            case LI_TT_PLUS:
                emit_u32n(b, armv7_add_reg(ARMV7_SCRATCH1, ARMV7_SCRATCH1,
                                           ARMV7_SCRATCH2));
                break;
            case LI_TT_MINUS:
                emit_u32n(b, armv7_sub_reg(ARMV7_SCRATCH1, ARMV7_SCRATCH1,
                                           ARMV7_SCRATCH2));
                break;
            case LI_TT_STAR:
                emit_u32n(b, armv7_mul_reg(ARMV7_SCRATCH1, ARMV7_SCRATCH1,
                                           ARMV7_SCRATCH2));
                break;
            case LI_TT_SLASH:
            case LI_TT_PERCENT: {
                /* 中文：ARMv7-A 无通用硬件除法，调用自研最小运行时 li_rt_idiv/imod
                 * （纯寄存器恢复除法，不依赖系统 libgcc/libc）。 */
                /* English: ARMv7-A has no mandated hardware divide; call the
                 * self-built runtime li_rt_idiv/imod (register-only restoring
                 * division, no libgcc/libc dependency). */
                const char *rname = in->imm == LI_TT_SLASH
                                        ? "li_rt_idiv" : "li_rt_imod";
                size_t rlen = 10u; /* strlen("li_rt_idiv") == strlen("li_rt_imod") == 10 */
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
                /* 中文：预留 24 字节参数区（[SP,#8]/[SP,#16] 供运行时读取），
                 *      避免 [SP,#16] 落到调用者帧首覆盖已保存 fp。 */
                /* English: Reserve 24 bytes (runtime reads [SP,#8]/[SP,#16]) so
                 *      [SP,#16] does not land on the caller frame base and clobber saved fp. */
                emit_sp_adjust(b, false, 24u);
                emit_u32n(b, armv7_str_w_sp(ARMV7_SCRATCH1, 8u));
                emit_u32n(b, armv7_str_w_sp(ARMV7_SCRATCH2, 16u));
                size_t call_pos = b->obj->text.len;
                emit_u32n(b, armv7_bl(0));
                if (li_object_add_reloc(b->obj, (uint32_t)call_pos,
                                        (uint32_t)rtsym,
                                        LI_RELOC_ARMV7_CALL24, -8) < 0) {
                    b->oom = true;
                    goto fail;
                }
                emit_sp_adjust(b, true, 24u);
                emit_u32n(b, armv7_mov_reg(ARMV7_SCRATCH1, ARMV7_RESULT));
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
                case LI_TT_EQEQ: cond = ARMV7_EQ; break;
                case LI_TT_NE: cond = ARMV7_NE; break;
                case LI_TT_LT: cond = ARMV7_LT; break;
                case LI_TT_LE: cond = ARMV7_LE; break;
                case LI_TT_GT: cond = ARMV7_GT; break;
                default: cond = ARMV7_GE; break;
                }
                emit_u32n(b, armv7_cmp_reg(ARMV7_SCRATCH1, ARMV7_SCRATCH2));
                armv7_emit_cset(b, ARMV7_SCRATCH1, cond);
                break;
            }
            default:
                goto fail;
            }
            emit_store_slot(b, bdst, ARMV7_SCRATCH1);
            break;
        }
        case LI_IR_CALL: {
            if (in->arg_count > 8 ||
                (in->arg_count > 0 && in->args == NULL) ||
                in->callee == NULL || !temp_ok(in->dst, temp_count)) {
                goto fail;
            }
            int callee = find_function_armv7(program, in->callee,
                                            in->callee_len);
            if (callee < 0 || (size_t)callee >= b->fn_count) {
                goto fail;
            }
            for (int a = 0; a < in->arg_count; a++) {
                if (!temp_ok(in->args[a], temp_count)) {
                    goto fail;
                }
            }
            /* 中文：先 SUB SP,#args 把被调者入口 SP 降到 S=fp-args（参数区 [S,S+args)
             * 位于调用者帧之下、被调者帧之上，三者互不重叠，保护 x29/x30 与被调者
             * 保存寄存器的溢出槽），参数写入 [SP,#8a]；BL 时被调者入口 SP=S、参数
             * 位于 S+8a，即被调者 fp+被调者total+8a；返回后 ADD SP,#args 回收。
             * 注意：参数中的溢出槽用 fp（x29）相对寻址读取，因为此时 SP 已下移。 */
            /* English: SUB SP,#args first lowers the callee's entry SP to S=fp-args
             * (the argument area [S,S+args) sits below the caller's frame and above
             * the callee's frame — the three never overlap, protecting the x29/x30
             * and callee-saved spill slots), arguments are written to [SP,#8a]; at
             * BL the callee's entry SP=S with arguments at S+8a, i.e. callee fp +
             * callee total + 8a; ADD SP,#args reclaims the area after return.
             * Note: spill slots among the arguments are read fp-relative (x29)
             * because SP has already been lowered. */
            uint32_t args_bytes = (uint32_t)in->arg_count * 8u;
            emit_sp_adjust(b, false, args_bytes);
            for (int a = 0; a < in->arg_count; a++) {
                uint32_t arg_off = (uint32_t)a * 8u;
                if (arg_off > ARMV7_MAX_SP_OFFSET - 4u) {
                    goto fail;
                }
                const armv7_loc *argloc =
                    &alloc.slots[local_count + in->args[a]];
                if (argloc->kind == ARMV7_LOC_REG) {
                    emit_u32n(b, armv7_str_w_sp(argloc->reg, arg_off));
                } else {
                    emit_u32n(b,
                              armv7_ldr_w_fp(ARMV7_SCRATCH1,
                                            (uint32_t)argloc->disp));
                    emit_u32n(b, armv7_str_w_sp(ARMV7_SCRATCH1, arg_off));
                }
            }
            if (b->oom || b->obj->text.len > UINT32_MAX - 4u) {
                goto fail;
            }
            size_t insn_pos = b->obj->text.len;
            emit_u32n(b, armv7_bl(0)); /* 中文：bl 占位；imm26 由链接器回填。 / English: bl placeholder; imm26 patched by the linker. */
            int callee_sym;
            if (b->split) {
                /* 中文：拆分模式下被调符号按名解析（fn_symbols 仅单对象模式分配）；自递归直接命中本对象内的定义符号。 */
                /* English: In split mode the callee symbol resolves by name (fn_symbols is only allocated in whole-module mode); self-recursion hits this object's own defined symbol. */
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
                                    LI_RELOC_ARMV7_CALL24, -8) < 0) {
                b->oom = true;
                goto fail;
            }
            emit_sp_adjust(b, true, args_bytes);
            emit_store_slot(b, &alloc.slots[local_count + in->dst],
                            ARMV7_RESULT);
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
                            ARMV7_FIXUP_B24, 14u);
            emit_u32n(b, armv7_b(14u, 0)); /* 中文：B（无条件，cond=AL=14）。 */
            break;
        case LI_IR_JUMP_IF_FALSE:
        case LI_IR_JUMP_IF_TRUE:
            if (!temp_ok(in->src1, temp_count) ||
                in->dst < 0 || in->dst >= label_count ||
                b->obj->text.len > UINT32_MAX - 4u) {
                goto fail;
            }
            {
                const armv7_loc *cloc =
                    &alloc.slots[local_count + in->src1];
                int cond_reg = ARMV7_SCRATCH1;
                if (cloc->kind == ARMV7_LOC_REG) {
                    cond_reg = cloc->reg;
                } else {
                    emit_load_slot(b, cloc, ARMV7_SCRATCH1);
                }
                uint32_t cond = in->op == LI_IR_JUMP_IF_FALSE
                                    ? ARMV7_EQ : ARMV7_NE;
                emit_u32n(b, armv7_cmp_imm(cond_reg, 0));
                emit_fixup_push(&fixups, b->obj->text.len,
                                (uint32_t)in->dst, ARMV7_FIXUP_B24,
                                (uint8_t)cond);
                emit_u32n(b, armv7_b(cond, 0));
            }
            break;
        case LI_IR_RETURN:
            if (in->src1 >= 0 && !temp_ok(in->src1, temp_count)) {
                goto fail;
            }
            if (in->src1 < 0) {
                emit_u32n(b, armv7_mov_imm(ARMV7_RESULT, 0));
            } else {
                emit_load_slot(b, &alloc.slots[local_count + in->src1],
                               ARMV7_RESULT);
            }
            if (b->obj->text.len > UINT32_MAX - 4u) {
                goto fail;
            }
            emit_fixup_push(&fixups, b->obj->text.len, ret_label,
                            ARMV7_FIXUP_B24, 14u);
            emit_u32n(b, armv7_b(14u, 0));
            break;
        default:
            goto fail;
        }
    }
    if (b->oom || fixups.oom || b->obj->text.len > UINT32_MAX - 4u) {
        goto fail;
    }
    label_offsets[ret_label] = (uint32_t)b->obj->text.len;
    /* 中文：收尾：恢复 r4..r10、lr/fp、ADD SP、BX LR。 */
    /* English: Epilogue: restore r4..r10, lr/fp, ADD SP, BX LR. */
    for (int i = 0; i < alloc.reg_count; i++) {
        emit_u32n(b, armv7_ldr_w_sp(alloc.regs[i], 8u + (uint32_t)i * 4u));
    }
    emit_u32n(b, armv7_ldr_w_sp(ARMV7_LR, 4));
    emit_u32n(b, armv7_ldr_w_sp(ARMV7_FP, 0));
    emit_sp_adjust(b, true, total);
    emit_u32n(b, armv7_ret());
    if (b->oom) {
        goto fail;
    }
    for (size_t i = 0; i < fixups.count; i++) {
        const armv7_fixup_item *f = &fixups.items[i];
        if (f->label > ret_label ||
            label_offsets[f->label] == UINT32_MAX) {
            goto fail;
        }
        size_t pos = f->pos;
        if (pos > b->obj->text.len || b->obj->text.len - pos < 4u ||
            (pos & 3u) != 0u) {
            goto fail;
        }
        int64_t delta = (int64_t)label_offsets[f->label] - (int64_t)pos - 8;
        if (delta < -(1LL << 25) || delta > (1LL << 25) - 4 ||
            (delta & 3) != 0) {
            goto fail;
        }
        uint32_t cond = (uint32_t)f->aux;
        uint32_t insn = ((cond & 15u) << 28) | 0x0A000000u |
                        ((uint32_t)(delta >> 2) & 0x00FFFFFFu);
        b->obj->text.data[pos + 0] = (uint8_t)(insn & 0xFFu);
        b->obj->text.data[pos + 1] = (uint8_t)((insn >> 8) & 0xFFu);
        b->obj->text.data[pos + 2] = (uint8_t)((insn >> 16) & 0xFFu);
        b->obj->text.data[pos + 3] = (uint8_t)((insn >> 24) & 0xFFu);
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

bool li_armv7_codegen_object(const li_program *program,
                               const li_ir_module *module, li_object *out)
{
    if (program == NULL || module == NULL || out == NULL) {
        return false;
    }
    li_object_init(out, LI_OBJ_ARCH_ARMV7);
    if (module->oom || module->unsupported ||
        module->fn_count != program->fn_count ||
        module->entry_fn < 0 ||
        (size_t)module->entry_fn >= program->fn_count) {
        li_object_free(out);
        return false;
    }
    armv7_builder b;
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
        if (!armv7_emit_function(&b, i)) {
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
bool li_armv7_codegen_objects(const li_program *program,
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
    armv7_builder b;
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
        li_object_init(obj, LI_OBJ_ARCH_ARMV7);
        b.obj = obj;
        if (li_object_add_symbol(obj, fn->name, fn->len,
                                 LI_OBJ_BIND_GLOBAL, LI_OBJ_SEC_TEXT,
                                 0) != 0) {
            return false;
        }
        if (!armv7_emit_function(&b, i) || b.oom) {
            return false;
        }
    }
    return true;
}
