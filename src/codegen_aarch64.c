/* 中文：AArch64 Linux 自研后端（M6）：IR -> 自研 LIOBJ1 对象（LI_OBJ_ARCH_AARCH64），
 *      调用重定位 LI_RELOC_AARCH64_CALL26，自研链接器合并为静态 ELF64。
 *      寄存器分配：活跃区间线性扫描，分配 w19–w28（被调用者保存，跨调用存活，
 *      与 x86_64 非易失方案对应）；瞬时草稿寄存器 w9/w10；返回值/参数经 w0。
 *      帧布局（fp=x29，函数体期 SP=fp）：[SP,#0]=x29、[SP,#8]=x30、保存的 W 对自
 *      [SP,#16+16i]、溢出槽 [SP,#16+16*对数+4k]；调用时先 SUB SP,#args 在调用者帧
 *      下方开辟参数区（被调者帧再落于其下，与调用者帧绝不重叠），参数写 [SP,#8a]，
 *      BL 时被调者入口 SP=S、参数位于 S+8a，即被调者 fp+被调者total+8a，返回后
 *      ADD SP,#args 回收。
 *      除零：SDIV 前以 CBZ->BRK 陷阱守卫（近似 panic=abort，LI-PANIC-0002；
 *      MIN/-1 与溢出检查与 x86_64 同为后续工作）。
 * English: Self-built AArch64 Linux backend (M6): IR -> self-built LIOBJ1 objects
 *      (LI_OBJ_ARCH_AARCH64) with LI_RELOC_AARCH64_CALL26 call relocations, merged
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
#include "li/aarch64.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "li/base.h"
#include "li/lexer.h"
#include "li/object.h"

/* 中文：分配的内部寄存器（被调用者保存）。 / English: Allocated internal registers (callee-saved). */
#define AA64_FIRST_REG 19
#define AA64_MAX_REG_SLOTS 10
/* 中文：瞬时草稿寄存器。 / English: Transient scratch registers. */
#define AA64_SCRATCH1 9
#define AA64_SCRATCH2 10
/* 中文：取余序列的商临时寄存器（调用者保存，仅在除法序列内存活）。
 * English: Quotient temp for the remainder sequence (caller-saved, lives only within the division sequence). */
#define AA64_SCRATCH_REM 11
#define AA64_RESULT 0
#define AA64_FP 29
#define AA64_SP 31

/* 中文：SP 相对寻址的 4 字节缩放立即数上限（imm12）。 / English: Max 4-byte-scaled SP-relative offset (imm12). */
#define AA64_MAX_SP_OFFSET 16380u

/* 中文：条件码。 / English: Condition codes. */
#define AA64_EQ 0u
#define AA64_NE 1u
#define AA64_GE 10u
#define AA64_LT 11u
#define AA64_GT 12u
#define AA64_LE 13u

typedef enum {
    AA64_LOC_STACK = 0,
    AA64_LOC_REG
} aa64_loc_kind;

typedef struct {
    aa64_loc_kind kind;
    int reg;   /* 中文：W 寄存器编号（kind==REG）。 / English: W register number (kind==REG). */
    int disp;  /* 中文：SP 相对字节偏移（kind==STACK）。 / English: SP-relative byte offset (kind==STACK). */
} aa64_loc;

typedef struct {
    aa64_loc *slots;
    int regs[AA64_MAX_REG_SLOTS];
    int reg_count;
    int stack_count;
} aa64_alloc;

typedef enum {
    AA64_FIXUP_B26 = 0,
    AA64_FIXUP_CBZ19,
    AA64_FIXUP_CBNZ19
} aa64_fixup_kind;

typedef struct {
    size_t pos;        /* 中文：待回填指令字偏移。 / English: offset of the instruction word to patch. */
    uint32_t label;
    uint8_t kind;
    uint8_t aux;       /* 中文：CBZ/CBNZ 的寄存器编号。 / English: register number for CBZ/CBNZ. */
} aa64_fixup_item;

typedef struct {
    aa64_fixup_item *items;
    size_t count;
    size_t cap;
    bool oom;
} aa64_fixups;

typedef struct {
    li_object *obj;
    const li_program *program;
    const li_ir_module *module;
    int *fn_symbols;
    size_t fn_count;
    bool split; /* 中文：按函数拆分对象模式；调用重定位以被调名导入符号解析。 / English: per-function object mode; call relocations resolve via callee-name import symbols. */
    bool oom;
} aa64_builder;

static void emit_u32n(aa64_builder *b, uint32_t insn)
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

static void emit_fixup_push(aa64_fixups *f, size_t pos, uint32_t label,
                            aa64_fixup_kind kind, uint8_t aux)
{
    if (f->oom) {
        return;
    }
    if (f->count == f->cap) {
        size_t cap = f->cap == 0 ? 16 : f->cap * 2u;
        aa64_fixup_item *items = (aa64_fixup_item *)
            realloc(f->items, cap * sizeof(aa64_fixup_item));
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

static int find_function_aa64(const li_program *program, const char *name,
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

/* 中文：编码辅助。 / English: Encoding helpers. */
static uint32_t aa64_nop(void)
{
    return 0xD503201Fu;
}

static uint32_t aa64_brk(void)
{
    return 0xD4200000u;
}

static uint32_t aa64_movz_w(int rd, uint32_t imm16)
{
    return 0x52800000u | ((imm16 & 0xFFFFu) << 5) | (uint32_t)(rd & 31);
}

static uint32_t aa64_movk_w_hi(int rd, uint32_t imm16)
{
    return 0x72A00000u | ((imm16 & 0xFFFFu) << 5) | (uint32_t)(rd & 31);
}

static uint32_t aa64_mov_w_reg(int rd, int rm)
{
    return 0x2A0003E0u | ((uint32_t)(rm & 31) << 16) | (uint32_t)(rd & 31);
}

static uint32_t aa64_add_reg(int rd, int rn, int rm)
{
    return 0x0B000000u | ((uint32_t)(rm & 31) << 16) |
           ((uint32_t)(rn & 31) << 5) | (uint32_t)(rd & 31);
}

static uint32_t aa64_sub_reg(int rd, int rn, int rm)
{
    return 0x4B000000u | ((uint32_t)(rm & 31) << 16) |
           ((uint32_t)(rn & 31) << 5) | (uint32_t)(rd & 31);
}

static uint32_t aa64_neg(int rd, int rm)
{
    return 0x4B0003E0u | ((uint32_t)(rm & 31) << 16) | (uint32_t)(rd & 31);
}

static uint32_t aa64_cmp_reg(int rn, int rm)
{
    return 0x6B00001Fu | ((uint32_t)(rm & 31) << 16) |
           ((uint32_t)(rn & 31) << 5);
}

static uint32_t aa64_cmp_imm(int rn, uint32_t imm12)
{
    return 0x71000000u | ((imm12 & 0xFFFu) << 10) |
           ((uint32_t)(rn & 31) << 5) | 31u;
}

static uint32_t aa64_madd(int rd, int rn, int rm)
{
    return 0x1B000000u | ((uint32_t)(rm & 31) << 16) | (31u << 10) |
           ((uint32_t)(rn & 31) << 5) | (uint32_t)(rd & 31);
}

static uint32_t aa64_msub(int rd, int rn, int rm, int ra)
{
    return 0x1B008000u | ((uint32_t)(rm & 31) << 16) |
           ((uint32_t)(ra & 31) << 10) | ((uint32_t)(rn & 31) << 5) |
           (uint32_t)(rd & 31);
}

static uint32_t aa64_sdiv(int rd, int rn, int rm)
{
    return 0x1AC00C00u | ((uint32_t)(rm & 31) << 16) |
           ((uint32_t)(rn & 31) << 5) | (uint32_t)(rd & 31);
}

static uint32_t aa64_cset(int rd, uint32_t cond)
{
    /* 中文：CSET Wd, cc = CSINC Wd, WZR, WZR, cc^1（Rn 与 Rm 均为 WZR）。
     * English: CSET Wd, cc = CSINC Wd, WZR, WZR, cc^1 (both Rn and Rm are WZR). */
    return 0x1A800400u | (((cond ^ 1u) & 15u) << 12) | (31u << 16) |
           (31u << 5) | (uint32_t)(rd & 31);
}

static uint32_t aa64_ldr_w_sp(int rt, uint32_t byte_off)
{
    return 0xB9400000u | ((byte_off / 4u) << 10) | (31u << 5) |
           (uint32_t)(rt & 31);
}

static uint32_t aa64_str_w_sp(int rt, uint32_t byte_off)
{
    return 0xB9000000u | ((byte_off / 4u) << 10) | (31u << 5) |
           (uint32_t)(rt & 31);
}

static uint32_t aa64_ldr_w_fp(int rt, uint32_t byte_off)
{
    return 0xB9400000u | ((byte_off / 4u) << 10) |
           ((uint32_t)(AA64_FP & 31) << 5) | (uint32_t)(rt & 31);
}

static uint32_t aa64_stp_x29_x30(void)
{
    return 0xA9000000u | (30u << 10) | (31u << 5) | 29u;
}

static uint32_t aa64_ldp_x29_x30(void)
{
    return 0xA9400000u | (30u << 10) | (31u << 5) | 29u;
}

static uint32_t aa64_mov_x29_sp(void)
{
    return 0x91000000u | (31u << 5) | (uint32_t)(AA64_FP & 31);
}

static uint32_t aa64_stp_w(int rt1, int rt2, uint32_t byte_off)
{
    return 0x29000000u | ((byte_off / 4u) << 15) |
           ((uint32_t)(rt2 & 31) << 10) | (31u << 5) | (uint32_t)(rt1 & 31);
}

static uint32_t aa64_ldp_w(int rt1, int rt2, uint32_t byte_off)
{
    return 0x29400000u | ((byte_off / 4u) << 15) |
           ((uint32_t)(rt2 & 31) << 10) | (31u << 5) | (uint32_t)(rt1 & 31);
}

static uint32_t aa64_ret(void)
{
    return 0xD65F03C0u;
}

/* 中文：ADD/SUB SP, SP, #N；N>4095 时拆为 LSL#12 高位与低位两条。 */
/* English: ADD/SUB SP, SP, #N; split into high (LSL #12) and low instructions when N>4095. */
static void emit_sp_adjust(aa64_builder *b, bool add, uint32_t value)
{
    if (b->oom) {
        return;
    }
    uint32_t hi = value >> 12;
    uint32_t lo = value & 0xFFFu;
    if (hi != 0) {
        uint32_t base = add ? 0x91400000u : 0xD1400000u;
        emit_u32n(b, base | (hi << 10) | (31u << 5) | 31u);
    }
    if (lo != 0 || hi == 0) {
        uint32_t base = add ? 0x91000000u : 0xD1000000u;
        emit_u32n(b, base | (lo << 10) | (31u << 5) | 31u);
    }
}

/* 中文：发射把 32 位常量写入寄存器的 MOVZ/MOVK 序列。 */
/* English: Emit the MOVZ/MOVK sequence writing a 32-bit constant into a register. */
static void emit_load_const(aa64_builder *b, int rd, uint32_t value)
{
    emit_u32n(b, aa64_movz_w(rd, value & 0xFFFFu));
    if ((value >> 16) != 0) {
        emit_u32n(b, aa64_movk_w_hi(rd, value >> 16));
    }
}

/* 中文：槽位读取到寄存器（寄存器槽位直接换名）。 */
/* English: Read a slot into a register (register slots move by name). */
static void emit_load_slot(aa64_builder *b, const aa64_loc *loc, int rd)
{
    if (loc->kind == AA64_LOC_REG) {
        if (loc->reg != rd) {
            emit_u32n(b, aa64_mov_w_reg(rd, loc->reg));
        }
    } else {
        emit_u32n(b, aa64_ldr_w_sp(rd, (uint32_t)loc->disp));
    }
}

/* 中文：寄存器写入槽位。 / English: Write a register into a slot. */
static void emit_store_slot(aa64_builder *b, const aa64_loc *loc, int rs)
{
    if (loc->kind == AA64_LOC_REG) {
        if (loc->reg != rs) {
            emit_u32n(b, aa64_mov_w_reg(loc->reg, rs));
        }
    } else {
        emit_u32n(b, aa64_str_w_sp(rs, (uint32_t)loc->disp));
    }
}

/* 中文：槽位到槽位拷贝。 / English: Slot-to-slot copy. */
static void emit_copy_slot(aa64_builder *b, const aa64_loc *dst,
                           const aa64_loc *src)
{
    if (dst->kind == AA64_LOC_REG && src->kind == AA64_LOC_REG) {
        if (dst->reg != src->reg) {
            emit_u32n(b, aa64_mov_w_reg(dst->reg, src->reg));
        }
        return;
    }
    if (src->kind == AA64_LOC_STACK && dst->kind == AA64_LOC_STACK) {
        emit_u32n(b, aa64_ldr_w_sp(AA64_SCRATCH1, (uint32_t)src->disp));
        emit_u32n(b, aa64_str_w_sp(AA64_SCRATCH1, (uint32_t)dst->disp));
        return;
    }
    if (src->kind == AA64_LOC_STACK) {
        emit_u32n(b, aa64_ldr_w_sp(dst->reg, (uint32_t)src->disp));
        return;
    }
    emit_u32n(b, aa64_str_w_sp(src->reg, (uint32_t)dst->disp));
}

typedef struct {
    int first;
    int last;
} aa64_interval;

static void aa64_mark_interval(aa64_interval *iv, int total_slots, int slot,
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

static void aa64_bitset_set(uint64_t *bs, int bit)
{
    bs[bit >> 6] |= (uint64_t)1u << (bit & 63);
}

static void aa64_bitset_clear(uint64_t *bs, int bit)
{
    bs[bit >> 6] &= ~((uint64_t)1u << (bit & 63));
}

static void aa64_bitset_union(uint64_t *dst, const uint64_t *src, size_t words)
{
    for (size_t w = 0; w < words; w++) {
        dst[w] |= src[w];
    }
}

/* 中文：按指令读写语义返回 def 槽位号（-1 表示无），use 槽位写入 uses[0..2]；CALL 参数由调用方处理。 */
/* English: Return the def slot id (-1 if none) per instruction read/write semantics, write use slots into uses[0..2]; CALL arguments handled by the caller. */
static void aa64_insn_use_def_sets(const li_ir_insn *in, int local_count,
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
        aa64_bitset_set(def_bits, def);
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
static bool aa64_compute_intervals(const li_ir_function *irfn,
                                   const li_fn *src, int local_count,
                                   int temp_count, aa64_interval *iv)
{
    int total_slots = local_count + temp_count;
    size_t n = irfn->insn_count;
    size_t words = ((size_t)total_slots + 63u) / 64u;
    if (n == 0 || words == 0) {
        for (size_t i = 0; i < src->param_count; i++) {
            aa64_mark_interval(iv, total_slots, src->params[i].slot, 0);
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
                    aa64_bitset_union(
                        cur, live + (size_t)label_pos[in->dst] * words, words);
                }
                if (in->op != LI_IR_JUMP && (size_t)(i + 1) < n) {
                    aa64_bitset_union(cur, live + (size_t)(i + 1) * words,
                                      words);
                }
            }
            memset(def_bits, 0, words * sizeof(uint64_t));
            int def_slot = -1;
            int uses[3];
            int use_count = 0;
            aa64_insn_use_def_sets(in, local_count, def_bits, &def_slot, uses,
                                   &use_count);
            if (def_slot >= 0) {
                aa64_bitset_clear(cur, def_slot);
            }
            for (int u = 0; u < use_count; u++) {
                if (uses[u] >= 0) {
                    aa64_bitset_set(cur, uses[u]);
                }
            }
            if (in->op == LI_IR_CALL) {
                for (int a = 0; a < in->arg_count; a++) {
                    aa64_bitset_set(cur, local_count + in->args[a]);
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
                        aa64_mark_interval(iv, total_slots, slot, (int)i);
                    }
                    bits &= bits - 1u;
                }
            }
            const li_ir_insn *in = &irfn->insns[i];
            int def_slot = -1;
            aa64_insn_use_def_sets(in, local_count, NULL, &def_slot, NULL,
                                   NULL);
            if (def_slot >= 0) {
                aa64_mark_interval(iv, total_slots, def_slot, (int)i);
            }
        }
    }
    if (ok) {
        for (size_t i = 0; i < src->param_count; i++) {
            aa64_mark_interval(iv, total_slots, src->params[i].slot, 0);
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
static bool aa64_alloc_slots(aa64_alloc *alloc, const li_ir_function *irfn,
                             const li_fn *src, int local_count,
                             int temp_count)
{
    int total_slots = local_count + temp_count;
    memset(alloc, 0, sizeof(*alloc));
    if (total_slots == 0) {
        return true;
    }
    alloc->slots = (aa64_loc *)calloc((size_t)total_slots, sizeof(aa64_loc));
    aa64_interval *iv =
        (aa64_interval *)malloc((size_t)total_slots * sizeof(aa64_interval));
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
        alloc->slots[i].kind = AA64_LOC_STACK;
        alloc->slots[i].reg = -1;
        alloc->slots[i].disp = -1;
        iv[i].first = INT_MAX;
        iv[i].last = -1;
        next[i] = -1;
    }
    for (size_t i = 0; i < bucket_count; i++) {
        head[i] = -1;
    }
    if (!aa64_compute_intervals(irfn, src, local_count, temp_count, iv)) {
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
    int preferred[AA64_MAX_REG_SLOTS];
    for (int r = 0; r < AA64_MAX_REG_SLOTS; r++) {
        preferred[r] = AA64_FIRST_REG + r;
    }
    bool reg_used[AA64_MAX_REG_SLOTS];
    bool reg_ever[AA64_MAX_REG_SLOTS];
    int reg_last[AA64_MAX_REG_SLOTS];
    for (int r = 0; r < AA64_MAX_REG_SLOTS; r++) {
        reg_used[r] = false;
        reg_ever[r] = false;
        reg_last[r] = -1;
    }
    for (size_t bkt = 0; bkt < bucket_count; bkt++) {
        for (int slot = head[bkt]; slot >= 0; slot = next[slot]) {
            int chosen = -1;
            for (int r = 0; r < AA64_MAX_REG_SLOTS; r++) {
                if (reg_used[r] && reg_last[r] < iv[slot].first) {
                    reg_used[r] = false;
                }
                if (!reg_used[r] && chosen < 0) {
                    chosen = r;
                }
            }
            if (chosen >= 0) {
                alloc->slots[slot].kind = AA64_LOC_REG;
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
        if (alloc->slots[i].kind == AA64_LOC_STACK) {
            alloc->slots[i].disp = spill_count;
            spill_count++;
        }
    }
    alloc->stack_count = spill_count;
    for (int r = 0; r < AA64_MAX_REG_SLOTS; r++) {
        if (reg_ever[r]) {
            alloc->regs[alloc->reg_count++] = preferred[r];
        }
    }
    free(iv);
    free(next);
    free(head);
    return true;
}

static bool aa64_emit_function(aa64_builder *b, size_t fn_index)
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
    aa64_alloc alloc;
    if (!aa64_alloc_slots(&alloc, irfn, src, local_count, temp_count)) {
        return false;
    }
    int saved_pairs = (alloc.reg_count + 1) / 2;
    uint32_t save_base = 16u + (uint32_t)saved_pairs * 16u;
    uint32_t frame = ((uint32_t)alloc.stack_count * 4u + 15u) & ~15u;
    uint32_t total = save_base + frame;
    if (total > AA64_MAX_SP_OFFSET) {
        /* 中文：超过 SP 相对 imm12 寻址范围时显式失败。 */
        /* English: Fail explicitly beyond the SP-relative imm12 addressing range. */
        free(alloc.slots);
        return false;
    }
    /* 中文：溢出槽最终偏移 = save_base + 4*k。 */
    /* English: Final spill offset = save_base + 4*k. */
    for (int i = 0; i < local_count + temp_count; i++) {
        if (alloc.slots[i].kind == AA64_LOC_STACK) {
            alloc.slots[i].disp = (int)(save_base +
                                        (uint32_t)alloc.slots[i].disp * 4u);
        }
    }

    /* 中文：函数间 16 字节对齐。 / English: Align functions to 16 bytes. */
    while ((b->obj->text.len % 16u) != 0) {
        emit_u32n(b, aa64_nop());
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
    aa64_fixups fixups = {0};

    /* 中文：序言：SUB SP,#total；STP x29,x30,[SP]；MOV x29,SP；保存 W 对；单元返回清 w0。 */
    /* English: Prologue: SUB SP,#total; STP x29,x30,[SP]; MOV x29,SP; save W pairs; clear w0 for unit returns. */
    emit_sp_adjust(b, false, total);
    emit_u32n(b, aa64_stp_x29_x30());
    emit_u32n(b, aa64_mov_x29_sp());
    for (int i = 0; i < alloc.reg_count; i += 2) {
        uint32_t off = 16u + (uint32_t)(i / 2) * 16u;
        if (i + 1 < alloc.reg_count) {
            emit_u32n(b, aa64_stp_w(alloc.regs[i], alloc.regs[i + 1], off));
        } else {
            emit_u32n(b, aa64_str_w_sp(alloc.regs[i], off));
        }
    }
    if (src->return_type != NULL && src->return_type->kind == LI_TK_UNIT) {
        emit_u32n(b, aa64_movz_w(AA64_RESULT, 0));
    }
    for (size_t i = 0; i < src->param_count; i++) {
        int slot = src->params[i].slot;
        if (slot < 0 || slot >= local_count) {
            free(label_offsets);
            free(fixups.items);
            free(alloc.slots);
            return false;
        }
        /* 中文：栈上传参布局 [fp+total+8*i]，写入局部槽位。 */
        /* English: Stack argument layout [fp+total+8*i], stored into the local slot. */
        uint32_t arg_off = total + (uint32_t)i * 8u;
        if (arg_off > AA64_MAX_SP_OFFSET - 4u) {
            free(label_offsets);
            free(fixups.items);
            free(alloc.slots);
            return false;
        }
        const aa64_loc *pslot = &alloc.slots[slot];
        if (pslot->kind == AA64_LOC_REG) {
            emit_u32n(b, aa64_ldr_w_fp(pslot->reg, arg_off));
        } else {
            emit_u32n(b, aa64_ldr_w_fp(AA64_SCRATCH1, arg_off));
            emit_store_slot(b, pslot, AA64_SCRATCH1);
        }
    }

    for (size_t idx = 0; idx < irfn->insn_count && !b->oom; idx++) {
        const li_ir_insn *in = &irfn->insns[idx];
        switch (in->op) {
        case LI_IR_CONST:
            if (!temp_ok(in->dst, temp_count)) {
                goto fail;
            }
            emit_load_const(b, AA64_SCRATCH1, in->imm);
            emit_store_slot(b, &alloc.slots[local_count + in->dst],
                            AA64_SCRATCH1);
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
            const aa64_loc *udst = &alloc.slots[local_count + in->dst];
            const aa64_loc *usrc = &alloc.slots[local_count + in->src1];
            emit_load_slot(b, usrc, AA64_SCRATCH1);
            if (in->imm == LI_TT_MINUS) {
                emit_u32n(b, aa64_neg(AA64_SCRATCH1, AA64_SCRATCH1));
            } else {
                emit_u32n(b, aa64_cmp_imm(AA64_SCRATCH1, 0));
                emit_u32n(b, aa64_cset(AA64_SCRATCH1, AA64_EQ));
            }
            emit_store_slot(b, udst, AA64_SCRATCH1);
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
            const aa64_loc *bdst = &alloc.slots[local_count + in->dst];
            const aa64_loc *bs1 = &alloc.slots[local_count + in->src1];
            const aa64_loc *bs2 = &alloc.slots[local_count + in->src2];
            emit_load_slot(b, bs1, AA64_SCRATCH1);
            emit_load_slot(b, bs2, AA64_SCRATCH2);
            switch (in->imm) {
            case LI_TT_PLUS:
                emit_u32n(b, aa64_add_reg(AA64_SCRATCH1, AA64_SCRATCH1,
                                          AA64_SCRATCH2));
                break;
            case LI_TT_MINUS:
                emit_u32n(b, aa64_sub_reg(AA64_SCRATCH1, AA64_SCRATCH1,
                                          AA64_SCRATCH2));
                break;
            case LI_TT_STAR:
                emit_u32n(b, aa64_madd(AA64_SCRATCH1, AA64_SCRATCH1,
                                       AA64_SCRATCH2));
                break;
            case LI_TT_SLASH:
            case LI_TT_PERCENT: {
                /* 中文：除零陷阱守卫（LI-PANIC-0002 近似）：除数为零时 BRK 陷阱。 */
                /* English: Divide-by-zero trap guard (LI-PANIC-0002 approximation): BRK trap when the divisor is zero. */
                /* 中文：除零守卫：CBNZ w10,+8（除数非 0 跳过 BRK），为 0 落入
                 * BRK（panic=abort 近似，LI-PANIC-0002，与 x86_64 idiv 陷阱对齐）。 */
                /* English: Divide-by-zero guard: CBNZ w10,+8 (skip BRK when the
                 * divisor is non-zero); zero falls into BRK (panic=abort
                 * approximation, LI-PANIC-0002, aligned with the x86_64 idiv trap). */
                emit_u32n(b, 0x35000040u |
                              (uint32_t)(AA64_SCRATCH2 & 31));
                emit_u32n(b, aa64_brk());
                if (in->imm == LI_TT_SLASH) {
                    emit_u32n(b, aa64_sdiv(AA64_SCRATCH1, AA64_SCRATCH1,
                                           AA64_SCRATCH2));
                } else {
                    /* 中文：余数 = 被除数 - 商 * 除数（MSUB）；商写入临时寄存器 w11，
                     * 保留除数在 SCRATCH2，避免被覆盖导致 MSUB 乘错。 */
                    /* English: remainder = dividend - quotient * divisor (MSUB); the
                     * quotient goes to temp w11 so the divisor in SCRATCH2 survives
                     * for MSUB. */
                    emit_u32n(b, aa64_sdiv(AA64_SCRATCH_REM, AA64_SCRATCH1,
                                           AA64_SCRATCH2));
                    emit_u32n(b, aa64_msub(AA64_SCRATCH1, AA64_SCRATCH_REM,
                                           AA64_SCRATCH2, AA64_SCRATCH1));
                }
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
                case LI_TT_EQEQ: cond = AA64_EQ; break;
                case LI_TT_NE: cond = AA64_NE; break;
                case LI_TT_LT: cond = AA64_LT; break;
                case LI_TT_LE: cond = AA64_LE; break;
                case LI_TT_GT: cond = AA64_GT; break;
                default: cond = AA64_GE; break;
                }
                emit_u32n(b, aa64_cmp_reg(AA64_SCRATCH1, AA64_SCRATCH2));
                emit_u32n(b, aa64_cset(AA64_SCRATCH1, cond));
                break;
            }
            default:
                goto fail;
            }
            emit_store_slot(b, bdst, AA64_SCRATCH1);
            break;
        }
        case LI_IR_CALL: {
            if (in->arg_count > 8 ||
                (in->arg_count > 0 && in->args == NULL) ||
                in->callee == NULL || !temp_ok(in->dst, temp_count)) {
                goto fail;
            }
            int callee = find_function_aa64(program, in->callee,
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
                if (arg_off > AA64_MAX_SP_OFFSET - 4u) {
                    goto fail;
                }
                const aa64_loc *argloc =
                    &alloc.slots[local_count + in->args[a]];
                if (argloc->kind == AA64_LOC_REG) {
                    emit_u32n(b, aa64_str_w_sp(argloc->reg, arg_off));
                } else {
                    emit_u32n(b,
                              aa64_ldr_w_fp(AA64_SCRATCH1,
                                            (uint32_t)argloc->disp));
                    emit_u32n(b, aa64_str_w_sp(AA64_SCRATCH1, arg_off));
                }
            }
            if (b->oom || b->obj->text.len > UINT32_MAX - 4u) {
                goto fail;
            }
            size_t insn_pos = b->obj->text.len;
            emit_u32n(b, 0x94000000u); /* 中文：bl 占位；imm26 由链接器回填。 / English: bl placeholder; imm26 patched by the linker. */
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
                                    LI_RELOC_AARCH64_CALL26, 0) < 0) {
                b->oom = true;
                goto fail;
            }
            emit_sp_adjust(b, true, args_bytes);
            emit_store_slot(b, &alloc.slots[local_count + in->dst],
                            AA64_RESULT);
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
                            AA64_FIXUP_B26, 0);
            emit_u32n(b, 0x14000000u);
            break;
        case LI_IR_JUMP_IF_FALSE:
        case LI_IR_JUMP_IF_TRUE:
            if (!temp_ok(in->src1, temp_count) ||
                in->dst < 0 || in->dst >= label_count ||
                b->obj->text.len > UINT32_MAX - 4u) {
                goto fail;
            }
            {
                const aa64_loc *cloc =
                    &alloc.slots[local_count + in->src1];
                int cond_reg = AA64_SCRATCH1;
                if (cloc->kind == AA64_LOC_REG) {
                    cond_reg = cloc->reg;
                } else {
                    emit_u32n(b, aa64_ldr_w_sp(AA64_SCRATCH1,
                                               (uint32_t)cloc->disp));
                }
                if (in->op == LI_IR_JUMP_IF_FALSE) {
                    emit_fixup_push(&fixups, b->obj->text.len,
                                    (uint32_t)in->dst, AA64_FIXUP_CBZ19,
                                    (uint8_t)cond_reg);
                } else {
                    emit_fixup_push(&fixups, b->obj->text.len,
                                    (uint32_t)in->dst, AA64_FIXUP_CBNZ19,
                                    (uint8_t)cond_reg);
                }
                emit_u32n(b, aa64_brk()); /* 中文：占位指令字，回填覆盖。 / English: placeholder word overwritten by patching. */
            }
            break;
        case LI_IR_RETURN:
            if (in->src1 >= 0 && !temp_ok(in->src1, temp_count)) {
                goto fail;
            }
            if (in->src1 < 0) {
                emit_u32n(b, aa64_movz_w(AA64_RESULT, 0));
            } else {
                emit_load_slot(b, &alloc.slots[local_count + in->src1],
                               AA64_RESULT);
            }
            if (b->obj->text.len > UINT32_MAX - 4u) {
                goto fail;
            }
            emit_fixup_push(&fixups, b->obj->text.len, ret_label,
                            AA64_FIXUP_B26, 0);
            emit_u32n(b, 0x14000000u);
            break;
        default:
            goto fail;
        }
    }
    if (b->oom || fixups.oom || b->obj->text.len > UINT32_MAX - 4u) {
        goto fail;
    }
    label_offsets[ret_label] = (uint32_t)b->obj->text.len;
    /* 中文：收尾：恢复 W 对、LDP x29,x30、ADD SP、RET。 */
    /* English: Epilogue: restore W pairs, LDP x29,x30, ADD SP, RET. */
    for (int i = alloc.reg_count - 1; i >= 0; i -= 2) {
        uint32_t off = 16u + (uint32_t)(i / 2) * 16u;
        if (i - 1 >= 0) {
            emit_u32n(b, aa64_ldp_w(alloc.regs[i - 1], alloc.regs[i], off));
        } else {
            emit_u32n(b, aa64_ldr_w_sp(alloc.regs[i], off));
        }
    }
    emit_u32n(b, aa64_ldp_x29_x30());
    emit_sp_adjust(b, true, total);
    emit_u32n(b, aa64_ret());
    if (b->oom) {
        goto fail;
    }
    for (size_t i = 0; i < fixups.count; i++) {
        const aa64_fixup_item *f = &fixups.items[i];
        if (f->label > ret_label ||
            label_offsets[f->label] == UINT32_MAX) {
            goto fail;
        }
        size_t pos = f->pos;
        if (pos > b->obj->text.len || b->obj->text.len - pos < 4u ||
            (pos & 3u) != 0u) {
            goto fail;
        }
        int64_t delta = (int64_t)label_offsets[f->label] - (int64_t)pos;
        uint32_t insn;
        if (f->kind == (uint8_t)AA64_FIXUP_B26) {
            if (delta < -(1LL << 27) || delta > (1LL << 27) - 4 ||
                (delta & 3) != 0) {
                goto fail;
            }
            insn = 0x14000000u | (uint32_t)((delta >> 2) & 0x03FFFFFFu);
        } else {
            if (delta < -(1LL << 20) || delta > (1LL << 20) - 4 ||
                (delta & 3) != 0) {
                goto fail;
            }
            uint32_t imm19 = (uint32_t)((delta >> 2) & 0x7FFFFu);
            if (f->kind == (uint8_t)AA64_FIXUP_CBZ19) {
                insn = 0x34000000u | (imm19 << 5) | (uint32_t)f->aux;
            } else if (f->kind == (uint8_t)AA64_FIXUP_CBNZ19) {
                insn = 0x35000000u | (imm19 << 5) | (uint32_t)f->aux;
            } else {
                goto fail;
            }
        }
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

bool li_aarch64_codegen_object(const li_program *program,
                               const li_ir_module *module, li_object *out)
{
    if (program == NULL || module == NULL || out == NULL) {
        return false;
    }
    li_object_init(out, LI_OBJ_ARCH_AARCH64);
    if (module->oom || module->unsupported ||
        module->fn_count != program->fn_count ||
        module->entry_fn < 0 ||
        (size_t)module->entry_fn >= program->fn_count) {
        li_object_free(out);
        return false;
    }
    aa64_builder b;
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
        if (!aa64_emit_function(&b, i)) {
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
bool li_aarch64_codegen_objects(const li_program *program,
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
    aa64_builder b;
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
        li_object_init(obj, LI_OBJ_ARCH_AARCH64);
        b.obj = obj;
        if (li_object_add_symbol(obj, fn->name, fn->len,
                                 LI_OBJ_BIND_GLOBAL, LI_OBJ_SEC_TEXT,
                                 0) != 0) {
            return false;
        }
        if (!aa64_emit_function(&b, i) || b.oom) {
            return false;
        }
    }
    return true;
}
