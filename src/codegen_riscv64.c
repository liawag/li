/* 中文：RISC-V Linux 自研后端（M6）：IR -> 自研 LIOBJ1 对象（LI_OBJ_ARCH_RISCV64），
 *      调用重定位 LI_RELOC_RISCV64_JAL21，自研链接器合并为静态 ELF64。
 *      寄存器分配：活跃区间线性扫描，分配 w19–w28（被调用者保存，跨调用存活，
 *      与 x86_64 非易失方案对应）；瞬时草稿寄存器 w9/w10；返回值/参数经 w0。
 *      帧布局（fp=s0，函数体期 SP=fp）：[SP,#0]=s0、[SP,#8]=ra、保存的 W 对自
 *      [SP,#16+16i]、溢出槽 [SP,#16+16*对数+4k]；调用时先 SUB SP,#args 在调用者帧
 *      下方开辟参数区（被调者帧再落于其下，与调用者帧绝不重叠），参数写 [SP,#8a]，
 *      BL 时被调者入口 SP=S、参数位于 S+8a，即被调者 fp+被调者total+8a，返回后
 *      ADD SP,#args 回收。
 *      除零：SDIV 前以 CBZ->BRK 陷阱守卫（近似 panic=abort，LI-PANIC-0002；
 *      MIN/-1 与溢出检查与 x86_64 同为后续工作）。
 * English: Self-built RISC-V Linux backend (M6): IR -> self-built LIOBJ1 objects
 *      (LI_OBJ_ARCH_RISCV64) with LI_RELOC_RISCV64_JAL21 call relocations, merged
 *      by the self-built linker into a static ELF64 image. Register allocation:
 *      linear scan over live intervals assigning w19-w28 (callee-saved, survive
 *      calls, mirroring the x86_64 non-volatile scheme); transient scratch w9/w10;
 *      return value and parameters flow through w0. Frame layout (fp=s0, body-time
 *      SP=fp): [SP,#0]=s0, [SP,#8]=ra, saved W pairs at [SP,#16+16i], spill slots
 *      at [SP,#16+16*pairs+4k]; at calls SUB SP,#args first opens the argument
 *      area below the caller's frame (the callee's frame lands below it and never
 *      overlaps the caller's frame), arguments go to [SP,#8a]; at BL the callee's
 *      entry SP=S with arguments at S+8a, i.e. callee fp + callee total + 8a; ADD
 *      SP,#args reclaims the area after return.
 *      Divide-by-zero: a CBZ->BRK trap guard precedes SDIV (panic=abort
 *      approximation, LI-PANIC-0002; MIN/-1 and overflow checks remain future work
 *      identically to x86_64). */
#include "li/riscv64.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "li/base.h"
#include "li/lexer.h"
#include "li/object.h"

/* 中文：RISC-V RV64I 后端寄存器约定（自研 ABI，不调用系统 C 库）：
 *      x2=sp、x8=s0(fp)、x1=ra、x10=a0（返回值）；分配 x9(s1) 与 x18..x26(s2..s10)
 *      共 10 个被调用者保存寄存器；瞬时草稿 x5/x6/x7(t0/t1/t2)。
 * English: RISC-V RV64I backend register convention (self-built ABI, no libc calls):
 *      x2=sp, x8=s0(fp), x1=ra, x10=a0 (return value); allocate x9(s1) and
 *      x18..x26(s2..s10) — 10 callee-saved registers; scratch x5/x6/x7. */
#define RV64_ZERO 0
#define RV64_RA 1
#define RV64_SP 2
#define RV64_FP 8
#define RV64_A0 10
#define RV64_FIRST_REG 9
#define RV64_MAX_REG_SLOTS 10
#define RV64_SCRATCH1 5
#define RV64_SCRATCH2 6
#define RV64_SCRATCH_REM 7
#define RV64_RESULT RV64_A0

/* 中文：SP 相对 12 位有符号字节偏移上限（4 字节对齐）。 */
/* English: Max signed 12-bit SP-relative byte offset. */
#define RV64_MAX_SP_OFFSET 2044u

typedef enum {
    RV64_LOC_STACK = 0,
    RV64_LOC_REG
} rv64_loc_kind;

typedef struct {
    rv64_loc_kind kind;
    int reg;   /* 中文：W 寄存器编号（kind==REG）。 / English: W register number (kind==REG). */
    int disp;  /* 中文：SP 相对字节偏移（kind==STACK）。 / English: SP-relative byte offset (kind==STACK). */
} rv64_loc;

typedef struct {
    rv64_loc *slots;
    int regs[RV64_MAX_REG_SLOTS];
    int reg_count;
    int stack_count;
} rv64_alloc;

typedef enum {
    RV64_FIXUP_B12 = 0, /* 中文：B-type 条件分支。 */
    RV64_FIXUP_J20      /* 中文：J-type 无条件跳转。 */
} rv64_fixup_kind;

typedef struct {
    size_t pos;        /* 中文：待回填指令字偏移。 / English: offset of the instruction word to patch. */
    uint32_t label;
    uint8_t kind;
    uint8_t aux;       /* 中文：CBZ/CBNZ 的寄存器编号。 / English: register number for CBZ/CBNZ. */
} rv64_fixup_item;

typedef struct {
    rv64_fixup_item *items;
    size_t count;
    size_t cap;
    bool oom;
} rv64_fixups;

typedef struct {
    li_object *obj;
    const li_program *program;
    const li_ir_module *module;
    int *fn_symbols;
    size_t fn_count;
    bool split; /* 中文：按函数拆分对象模式；调用重定位以被调名导入符号解析。 / English: per-function object mode; call relocations resolve via callee-name import symbols. */
    bool oom;
} rv64_builder;

static void emit_u32n(rv64_builder *b, uint32_t insn)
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

static void emit_fixup_push(rv64_fixups *f, size_t pos, uint32_t label,
                            rv64_fixup_kind kind, uint8_t aux)
{
    if (f->oom) {
        return;
    }
    if (f->count == f->cap) {
        size_t cap = f->cap == 0 ? 16 : f->cap * 2u;
        rv64_fixup_item *items = (rv64_fixup_item *)
            realloc(f->items, cap * sizeof(rv64_fixup_item));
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

static int find_function_rv64(const li_program *program, const char *name,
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

/* 中文：RV64I 基础编码辅助。 / English: RV64I base encoding helpers. */
static uint32_t rv_r(int f7, int rs2, int rs1, int f3, int rd, int op)
{
    return ((uint32_t)(f7 & 0x7F) << 25) | ((uint32_t)(rs2 & 31) << 20) |
           ((uint32_t)(rs1 & 31) << 15) | ((uint32_t)(f3 & 7) << 12) |
           ((uint32_t)(rd & 31) << 7) | (uint32_t)(op & 0x7F);
}

static uint32_t rv_i(int imm, int rs1, int f3, int rd, int op)
{
    return (((uint32_t)imm & 0xFFFu) << 20) | ((uint32_t)(rs1 & 31) << 15) |
           ((uint32_t)(f3 & 7) << 12) | ((uint32_t)(rd & 31) << 7) |
           (uint32_t)(op & 0x7F);
}

static uint32_t rv_s(int imm, int rs2, int rs1, int f3, int op)
{
    uint32_t v = (uint32_t)imm & 0xFFFu;
    return ((v >> 5) << 25) | ((uint32_t)(rs2 & 31) << 20) |
           ((uint32_t)(rs1 & 31) << 15) | ((uint32_t)(f3 & 7) << 12) |
           ((v & 31u) << 7) | (uint32_t)(op & 0x7F);
}

static uint32_t rv_b(int f3, int rs1, int rs2, int imm)
{
    uint32_t v = (uint32_t)imm;
    uint32_t b12 = (v >> 12) & 1u;
    uint32_t b10_5 = (v >> 5) & 0x3Fu;
    uint32_t b4_1 = (v >> 1) & 0xFu;
    uint32_t b11 = (v >> 11) & 1u;
    return (b12 << 31) | (b10_5 << 25) | ((uint32_t)(rs2 & 31) << 20) |
           ((uint32_t)(rs1 & 31) << 15) | ((uint32_t)(f3 & 7) << 12) |
           (b4_1 << 8) | (b11 << 7) | 0x63u;
}

static uint32_t rv_j(int rd, int imm)
{
    uint32_t v = (uint32_t)imm;
    uint32_t b20 = (v >> 20) & 1u;
    uint32_t b10_1 = (v >> 1) & 0x3FFu;
    uint32_t b11 = (v >> 11) & 1u;
    uint32_t b19_12 = (v >> 12) & 0xFFu;
    return (b20 << 31) | (b10_1 << 21) | (b11 << 20) |
           (b19_12 << 12) | ((uint32_t)(rd & 31) << 7) | 0x6Fu;
}

static uint32_t rv64_nop(void)
{
    return 0x00000013u; /* 中文：ADDI x0,x0,0。 / English: ADDI x0,x0,0. */
}

static uint32_t rv64_ebreak(void)
{
    return 0x00100073u; /* 中文：EBREAK 陷阱（近似 panic=abort）。 */
}

static uint32_t rv64_addi(int rd, int rs1, int imm)
{
    return rv_i(imm, rs1, 0, rd, 0x13);
}

static uint32_t rv64_addiw(int rd, int rs1, int imm)
{
    return rv_i(imm, rs1, 0, rd, 0x1B);
}

static uint32_t rv64_lui(int rd, uint32_t imm20)
{
    return ((imm20 & 0xFFFFFu) << 12) | ((uint32_t)(rd & 31) << 7) | 0x37u;
}

static uint32_t rv64_addw(int rd, int rs1, int rs2)
{
    return rv_r(0x00, rs2, rs1, 0, rd, 0x3B);
}

static uint32_t rv64_subw(int rd, int rs1, int rs2)
{
    return rv_r(0x20, rs2, rs1, 0, rd, 0x3B);
}

static uint32_t rv64_mulw(int rd, int rs1, int rs2)
{
    return rv_r(0x01, rs2, rs1, 0, rd, 0x3B);
}

static uint32_t rv64_divw(int rd, int rs1, int rs2)
{
    return rv_r(0x01, rs2, rs1, 4, rd, 0x3B);
}

static uint32_t rv64_remw(int rd, int rs1, int rs2)
{
    return rv_r(0x01, rs2, rs1, 6, rd, 0x3B);
}

static uint32_t rv64_lw(int rd, int rs1, int off)
{
    return rv_i(off, rs1, 2, rd, 0x03);
}

static uint32_t rv64_sw(int rs2, int rs1, int off)
{
    return rv_s(off, rs2, rs1, 2, 0x23);
}

static uint32_t rv64_ld(int rd, int rs1, int off)
{
    return rv_i(off, rs1, 3, rd, 0x03);
}

static uint32_t rv64_sd(int rs2, int rs1, int off)
{
    return rv_s(off, rs2, rs1, 3, 0x23);
}

static uint32_t rv64_jal(int rd, int imm)
{
    return rv_j(rd, imm);
}

static uint32_t rv64_jalr(int rd, int rs1, int off)
{
    return rv_i(off, rs1, 0, rd, 0x67);
}

static uint32_t rv64_branch(int f3, int rs1, int rs2, int imm)
{
    return rv_b(f3, rs1, rs2, imm);
}

static uint32_t rv64_ret(void)
{
    return rv64_jalr(RV64_ZERO, RV64_RA, 0);
}

/* 中文：ADD/SUB SP, SP, #N（按 12 位立即数拆分）。 */
/* English: ADD/SUB SP, SP, #N (split to fit 12-bit immediates). */
static void emit_sp_adjust(rv64_builder *b, bool add, uint32_t value)
{
    int32_t remaining = (int32_t)value;
    while (remaining != 0) {
        int32_t chunk = remaining > 2047 ? 2047
                        : remaining < -2048 ? -2048 : remaining;
        emit_u32n(b, rv64_addi(RV64_SP, RV64_SP, add ? chunk : -chunk));
        remaining -= chunk;
    }
    if (value == 0) {
        emit_u32n(b, rv64_nop());
    }
}

/* 中文：LUI + ADDIW 发射 32 位常量。 / English: LUI + ADDIW emits a 32-bit constant. */
static void emit_load_const(rv64_builder *b, int rd, uint32_t value)
{
    int32_t v = (int32_t)value;
    int32_t lo = (int32_t)((v & 0xFFFu) ^ 0x800u) - 0x800;
    int32_t hi = (v - lo) / 4096;
    emit_u32n(b, rv64_lui(rd, (uint32_t)hi & 0xFFFFFu));
    if (lo != 0) {
        emit_u32n(b, rv64_addiw(rd, rd, lo));
    }
}

static void emit_load_slot(rv64_builder *b, const rv64_loc *loc, int rd)
{
    if (loc->kind == RV64_LOC_REG) {
        emit_u32n(b, rv64_addi(rd, loc->reg, 0));
    } else {
        emit_u32n(b, rv64_lw(rd, RV64_SP, loc->disp));
    }
}

static void emit_store_slot(rv64_builder *b, const rv64_loc *loc, int rs)
{
    if (loc->kind == RV64_LOC_REG) {
        emit_u32n(b, rv64_addi(loc->reg, rs, 0));
    } else {
        emit_u32n(b, rv64_sw(rs, RV64_SP, loc->disp));
    }
}

static void emit_copy_slot(rv64_builder *b, const rv64_loc *dst,
                           const rv64_loc *src)
{
    if (dst->kind == RV64_LOC_REG && src->kind == RV64_LOC_REG) {
        emit_u32n(b, rv64_addi(dst->reg, src->reg, 0));
    } else if (dst->kind == RV64_LOC_REG) {
        emit_u32n(b, rv64_lw(dst->reg, RV64_SP, src->disp));
    } else if (src->kind == RV64_LOC_REG) {
        emit_u32n(b, rv64_sw(src->reg, RV64_SP, dst->disp));
    } else {
        emit_u32n(b, rv64_lw(RV64_SCRATCH1, RV64_SP, src->disp));
        emit_u32n(b, rv64_sw(RV64_SCRATCH1, RV64_SP, dst->disp));
    }
}

typedef struct {
    int first;
    int last;
} rv64_interval;

static void rv64_mark_interval(rv64_interval *iv, int total_slots, int slot,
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

static void rv64_bitset_set(uint64_t *bs, int bit)
{
    bs[bit >> 6] |= (uint64_t)1u << (bit & 63);
}

static void rv64_bitset_clear(uint64_t *bs, int bit)
{
    bs[bit >> 6] &= ~((uint64_t)1u << (bit & 63));
}

static void rv64_bitset_union(uint64_t *dst, const uint64_t *src, size_t words)
{
    for (size_t w = 0; w < words; w++) {
        dst[w] |= src[w];
    }
}

/* 中文：按指令读写语义返回 def 槽位号（-1 表示无），use 槽位写入 uses[0..2]；CALL 参数由调用方处理。 */
/* English: Return the def slot id (-1 if none) per instruction read/write semantics, write use slots into uses[0..2]; CALL arguments handled by the caller. */
static void rv64_insn_use_def_sets(const li_ir_insn *in, int local_count,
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
        rv64_bitset_set(def_bits, def);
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
static bool rv64_compute_intervals(const li_ir_function *irfn,
                                   const li_fn *src, int local_count,
                                   int temp_count, rv64_interval *iv)
{
    int total_slots = local_count + temp_count;
    size_t n = irfn->insn_count;
    size_t words = ((size_t)total_slots + 63u) / 64u;
    if (n == 0 || words == 0) {
        for (size_t i = 0; i < src->param_count; i++) {
            rv64_mark_interval(iv, total_slots, src->params[i].slot, 0);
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
                    rv64_bitset_union(
                        cur, live + (size_t)label_pos[in->dst] * words, words);
                }
                if (in->op != LI_IR_JUMP && (size_t)(i + 1) < n) {
                    rv64_bitset_union(cur, live + (size_t)(i + 1) * words,
                                      words);
                }
            }
            memset(def_bits, 0, words * sizeof(uint64_t));
            int def_slot = -1;
            int uses[3];
            int use_count = 0;
            rv64_insn_use_def_sets(in, local_count, def_bits, &def_slot, uses,
                                   &use_count);
            if (def_slot >= 0) {
                rv64_bitset_clear(cur, def_slot);
            }
            for (int u = 0; u < use_count; u++) {
                if (uses[u] >= 0) {
                    rv64_bitset_set(cur, uses[u]);
                }
            }
            if (in->op == LI_IR_CALL) {
                for (int a = 0; a < in->arg_count; a++) {
                    rv64_bitset_set(cur, local_count + in->args[a]);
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
                        rv64_mark_interval(iv, total_slots, slot, (int)i);
                    }
                    bits &= bits - 1u;
                }
            }
            const li_ir_insn *in = &irfn->insns[i];
            int def_slot = -1;
            rv64_insn_use_def_sets(in, local_count, NULL, &def_slot, NULL,
                                   NULL);
            if (def_slot >= 0) {
                rv64_mark_interval(iv, total_slots, def_slot, (int)i);
            }
        }
    }
    if (ok) {
        for (size_t i = 0; i < src->param_count; i++) {
            rv64_mark_interval(iv, total_slots, src->params[i].slot, 0);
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
static bool rv64_alloc_slots(rv64_alloc *alloc, const li_ir_function *irfn,
                             const li_fn *src, int local_count,
                             int temp_count)
{
    int total_slots = local_count + temp_count;
    memset(alloc, 0, sizeof(*alloc));
    if (total_slots == 0) {
        return true;
    }
    alloc->slots = (rv64_loc *)calloc((size_t)total_slots, sizeof(rv64_loc));
    rv64_interval *iv =
        (rv64_interval *)malloc((size_t)total_slots * sizeof(rv64_interval));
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
        alloc->slots[i].kind = RV64_LOC_STACK;
        alloc->slots[i].reg = -1;
        alloc->slots[i].disp = -1;
        iv[i].first = INT_MAX;
        iv[i].last = -1;
        next[i] = -1;
    }
    for (size_t i = 0; i < bucket_count; i++) {
        head[i] = -1;
    }
    if (!rv64_compute_intervals(irfn, src, local_count, temp_count, iv)) {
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
    int preferred[RV64_MAX_REG_SLOTS];
    for (int r = 0; r < RV64_MAX_REG_SLOTS; r++) {
        preferred[r] = r == 0 ? RV64_FIRST_REG : 17 + r;
    }
    bool reg_used[RV64_MAX_REG_SLOTS];
    bool reg_ever[RV64_MAX_REG_SLOTS];
    int reg_last[RV64_MAX_REG_SLOTS];
    for (int r = 0; r < RV64_MAX_REG_SLOTS; r++) {
        reg_used[r] = false;
        reg_ever[r] = false;
        reg_last[r] = -1;
    }
    for (size_t bkt = 0; bkt < bucket_count; bkt++) {
        for (int slot = head[bkt]; slot >= 0; slot = next[slot]) {
            int chosen = -1;
            for (int r = 0; r < RV64_MAX_REG_SLOTS; r++) {
                if (reg_used[r] && reg_last[r] < iv[slot].first) {
                    reg_used[r] = false;
                }
                if (!reg_used[r] && chosen < 0) {
                    chosen = r;
                }
            }
            if (chosen >= 0) {
                alloc->slots[slot].kind = RV64_LOC_REG;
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
        if (alloc->slots[i].kind == RV64_LOC_STACK) {
            alloc->slots[i].disp = spill_count;
            spill_count++;
        }
    }
    alloc->stack_count = spill_count;
    for (int r = 0; r < RV64_MAX_REG_SLOTS; r++) {
        if (reg_ever[r]) {
            alloc->regs[alloc->reg_count++] = preferred[r];
        }
    }
    free(iv);
    free(next);
    free(head);
    return true;
}

static bool rv64_emit_function(rv64_builder *b, size_t fn_index)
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
    rv64_alloc alloc;
    if (!rv64_alloc_slots(&alloc, irfn, src, local_count, temp_count)) {
        return false;
    }
    uint32_t save_base = 16u + (uint32_t)alloc.reg_count * 8u;
    uint32_t frame = ((uint32_t)alloc.stack_count * 4u + 15u) & ~15u;
    uint32_t total = save_base + frame;
    if (total > RV64_MAX_SP_OFFSET) {
        /* 中文：超过 SP 相对 imm12 寻址范围时显式失败。 */
        /* English: Fail explicitly beyond the SP-relative imm12 addressing range. */
        free(alloc.slots);
        return false;
    }
    /* 中文：溢出槽最终偏移 = save_base + 4*k。 */
    /* English: Final spill offset = save_base + 4*k. */
    for (int i = 0; i < local_count + temp_count; i++) {
        if (alloc.slots[i].kind == RV64_LOC_STACK) {
            alloc.slots[i].disp = (int)(save_base +
                                        (uint32_t)alloc.slots[i].disp * 4u);
        }
    }

    /* 中文：函数间 16 字节对齐。 / English: Align functions to 16 bytes. */
    while ((b->obj->text.len % 16u) != 0) {
        emit_u32n(b, rv64_nop());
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
    rv64_fixups fixups = {0};

    /* 中文：序言：ADDI SP,SP,-total；SD s0/ra；MV s0,SP；保存被调用者保存寄存器；
     * 单元返回清 a0。帧底为 sp=s0，参数在 [s0+total+8i]（入口 SP+8i）。 */
    /* English: Prologue: ADDI SP,SP,-total; SD s0/ra; MV s0,SP; save callee-saved
     * registers; clear a0 for unit returns. Frame bottom is sp=s0, arguments at
     * [s0+total+8i] (entry SP+8i). */
    emit_sp_adjust(b, false, total);
    emit_u32n(b, rv64_sd(RV64_FP, RV64_SP, 0));
    emit_u32n(b, rv64_sd(RV64_RA, RV64_SP, 8));
    emit_u32n(b, rv64_addi(RV64_FP, RV64_SP, 0));
    for (int i = 0; i < alloc.reg_count; i++) {
        emit_u32n(b, rv64_sd(alloc.regs[i], RV64_SP,
                             16 + 8 * i));
    }
    if (src->return_type != NULL && src->return_type->kind == LI_TK_UNIT) {
        emit_u32n(b, rv64_addi(RV64_RESULT, RV64_ZERO, 0));
    }
    for (size_t i = 0; i < src->param_count; i++) {
        int slot = src->params[i].slot;
        if (slot < 0 || slot >= local_count || i > 200) {
            free(label_offsets);
            free(fixups.items);
            free(alloc.slots);
            return false;
        }
        int arg_off = (int)total + (int)i * 8;
        if (arg_off > 2047) {
            free(label_offsets);
            free(fixups.items);
            free(alloc.slots);
            return false;
        }
        const rv64_loc *pslot = &alloc.slots[slot];
        if (pslot->kind == RV64_LOC_REG) {
            emit_u32n(b, rv64_lw(pslot->reg, RV64_FP, arg_off));
        } else {
            emit_u32n(b, rv64_lw(RV64_SCRATCH1, RV64_FP, arg_off));
            emit_store_slot(b, pslot, RV64_SCRATCH1);
        }
    }

    for (size_t idx = 0; idx < irfn->insn_count && !b->oom; idx++) {
        const li_ir_insn *in = &irfn->insns[idx];
        switch (in->op) {
        case LI_IR_CONST:
            if (!temp_ok(in->dst, temp_count)) {
                goto fail;
            }
            emit_load_const(b, RV64_SCRATCH1, in->imm);
            emit_store_slot(b, &alloc.slots[local_count + in->dst],
                            RV64_SCRATCH1);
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
            const rv64_loc *udst = &alloc.slots[local_count + in->dst];
            const rv64_loc *usrc = &alloc.slots[local_count + in->src1];
            emit_load_slot(b, usrc, RV64_SCRATCH1);
            if (in->imm == LI_TT_MINUS) {
                emit_u32n(b, rv64_subw(RV64_SCRATCH1, RV64_ZERO,
                                       RV64_SCRATCH1));
            } else {
                /* 中文：!x = (unsigned)x < 1（SLTIU）。 */
                emit_u32n(b, rv_i(1, RV64_SCRATCH1, 3, RV64_SCRATCH1, 0x13));
            }
            emit_store_slot(b, udst, RV64_SCRATCH1);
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
            const rv64_loc *bdst = &alloc.slots[local_count + in->dst];
            const rv64_loc *bs1 = &alloc.slots[local_count + in->src1];
            const rv64_loc *bs2 = &alloc.slots[local_count + in->src2];
            emit_load_slot(b, bs1, RV64_SCRATCH1);
            emit_load_slot(b, bs2, RV64_SCRATCH2);
            switch (in->imm) {
            case LI_TT_PLUS:
                emit_u32n(b, rv64_addw(RV64_SCRATCH1, RV64_SCRATCH1,
                                       RV64_SCRATCH2));
                break;
            case LI_TT_MINUS:
                emit_u32n(b, rv64_subw(RV64_SCRATCH1, RV64_SCRATCH1,
                                       RV64_SCRATCH2));
                break;
            case LI_TT_STAR:
                emit_u32n(b, rv64_mulw(RV64_SCRATCH1, RV64_SCRATCH1,
                                       RV64_SCRATCH2));
                break;
            case LI_TT_SLASH:
            case LI_TT_PERCENT: {
                /* 中文：除零守卫：BNE t1,x0,+8（非 0 跳过 EBREAK），为 0 落入
                 * EBREAK 陷阱（panic=abort 近似，LI-PANIC-0002）。 */
                /* English: Divide-by-zero guard: BNE t1,x0,+8 skips EBREAK for a
                 * non-zero divisor; zero falls into the EBREAK trap. */
                emit_u32n(b, rv64_branch(1, RV64_SCRATCH2, RV64_ZERO, 8));
                emit_u32n(b, rv64_ebreak());
                emit_u32n(b, in->imm == LI_TT_SLASH
                                 ? rv64_divw(RV64_SCRATCH1, RV64_SCRATCH1,
                                             RV64_SCRATCH2)
                                 : rv64_remw(RV64_SCRATCH1, RV64_SCRATCH1,
                                             RV64_SCRATCH2));
                break;
            }
            case LI_TT_EQEQ:
                emit_u32n(b, rv64_subw(RV64_SCRATCH1, RV64_SCRATCH1,
                                       RV64_SCRATCH2));
                emit_u32n(b, rv_i(1, RV64_SCRATCH1, 3, RV64_SCRATCH1, 0x13));
                break;
            case LI_TT_NE:
                emit_u32n(b, rv64_subw(RV64_SCRATCH1, RV64_SCRATCH1,
                                       RV64_SCRATCH2));
                emit_u32n(b, rv_r(0x00, RV64_SCRATCH1, RV64_ZERO, 3,
                                  RV64_SCRATCH1, 0x33)); /* SLTU */
                break;
            case LI_TT_LT:
                emit_u32n(b, rv_r(0x00, RV64_SCRATCH2, RV64_SCRATCH1, 2,
                                  RV64_SCRATCH1, 0x33)); /* SLT */
                break;
            case LI_TT_GE:
                emit_u32n(b, rv_r(0x00, RV64_SCRATCH1, RV64_SCRATCH2, 2,
                                  RV64_SCRATCH1, 0x33)); /* SLT (swap) */
                break;
            case LI_TT_GT:
                emit_u32n(b, rv_r(0x00, RV64_SCRATCH1, RV64_SCRATCH2, 2,
                                  RV64_SCRATCH1, 0x33)); /* SLT (swap) */
                break;
            case LI_TT_LE:
                emit_u32n(b, rv_r(0x00, RV64_SCRATCH1, RV64_SCRATCH2, 2,
                                  RV64_SCRATCH1, 0x33)); /* SLT (swap) */
                emit_u32n(b, rv_i(1, RV64_SCRATCH1, 4, RV64_SCRATCH1, 0x13));
                break;
            default:
                goto fail;
            }
            emit_store_slot(b, bdst, RV64_SCRATCH1);
            break;
        }
        case LI_IR_CALL: {
            if (in->arg_count > 8 ||
                (in->arg_count > 0 && in->args == NULL) ||
                in->callee == NULL || !temp_ok(in->dst, temp_count)) {
                goto fail;
            }
            int callee = find_function_rv64(program, in->callee,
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
             * 位于调用者帧之下、被调者帧之上，三者互不重叠，保护 s0/ra 与被调者
             * 保存寄存器的溢出槽），参数写入 [SP,#8a]；BL 时被调者入口 SP=S、参数
             * 位于 S+8a，即被调者 fp+被调者total+8a；返回后 ADD SP,#args 回收。
             * 注意：参数中的溢出槽用 fp（s0）相对寻址读取，因为此时 SP 已下移。 */
            /* English: SUB SP,#args first lowers the callee's entry SP to S=fp-args
             * (the argument area [S,S+args) sits below the caller's frame and above
             * the callee's frame — the three never overlap, protecting the s0/ra
             * and callee-saved spill slots), arguments are written to [SP,#8a]; at
             * BL the callee's entry SP=S with arguments at S+8a, i.e. callee fp +
             * callee total + 8a; ADD SP,#args reclaims the area after return.
             * Note: spill slots among the arguments are read fp-relative (s0)
             * because SP has already been lowered. */
            uint32_t args_bytes = (uint32_t)in->arg_count * 8u;
            emit_sp_adjust(b, false, args_bytes);
            for (int a = 0; a < in->arg_count; a++) {
                uint32_t arg_off = (uint32_t)a * 8u;
                if (arg_off > RV64_MAX_SP_OFFSET - 4u) {
                    goto fail;
                }
                const rv64_loc *argloc =
                    &alloc.slots[local_count + in->args[a]];
                if (argloc->kind == RV64_LOC_REG) {
                    emit_u32n(b, rv64_sw(argloc->reg, RV64_SP, (int)arg_off));
                } else {
                    emit_u32n(b, rv64_lw(RV64_SCRATCH1, RV64_FP,
                                         argloc->disp));
                    emit_u32n(b, rv64_sw(RV64_SCRATCH1, RV64_SP,
                                         (int)arg_off));
                }
            }
            if (b->oom || b->obj->text.len > UINT32_MAX - 4u) {
                goto fail;
            }
            size_t insn_pos = b->obj->text.len;
            emit_u32n(b, rv64_jal(RV64_RA, 0)); /* 中文：jal 占位；imm26 由链接器回填。 / English: bl placeholder; imm26 patched by the linker. */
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
                                    LI_RELOC_RISCV64_JAL21, 0) < 0) {
                b->oom = true;
                goto fail;
            }
            emit_sp_adjust(b, true, args_bytes);
            emit_store_slot(b, &alloc.slots[local_count + in->dst],
                            RV64_RESULT);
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
                            RV64_FIXUP_J20, 0);
            emit_u32n(b, rv64_jal(RV64_ZERO, 0));
            break;
        case LI_IR_JUMP_IF_FALSE:
        case LI_IR_JUMP_IF_TRUE:
            if (!temp_ok(in->src1, temp_count) ||
                in->dst < 0 || in->dst >= label_count ||
                b->obj->text.len > UINT32_MAX - 4u) {
                goto fail;
            }
            {
                const rv64_loc *cloc =
                    &alloc.slots[local_count + in->src1];
                int cond_reg = RV64_SCRATCH1;
                if (cloc->kind == RV64_LOC_REG) {
                    cond_reg = cloc->reg;
                } else {
                    emit_load_slot(b, cloc, RV64_SCRATCH1);
                }
                uint8_t f3 = in->op == LI_IR_JUMP_IF_FALSE ? 0u : 1u;
                emit_fixup_push(&fixups, b->obj->text.len,
                                (uint32_t)in->dst, RV64_FIXUP_B12, f3);
                emit_u32n(b, rv64_branch(f3, cond_reg, RV64_ZERO, 0));
            }
            break;
        case LI_IR_RETURN:
            if (in->src1 >= 0 && !temp_ok(in->src1, temp_count)) {
                goto fail;
            }
            if (in->src1 < 0) {
                emit_u32n(b, rv64_addi(RV64_RESULT, RV64_ZERO, 0));
            } else {
                emit_load_slot(b, &alloc.slots[local_count + in->src1],
                               RV64_RESULT);
            }
            if (b->obj->text.len > UINT32_MAX - 4u) {
                goto fail;
            }
            emit_fixup_push(&fixups, b->obj->text.len, ret_label,
                            RV64_FIXUP_J20, 0);
            emit_u32n(b, rv64_jal(RV64_ZERO, 0));
            break;
        default:
            goto fail;
        }
    }
    if (b->oom || fixups.oom || b->obj->text.len > UINT32_MAX - 4u) {
        goto fail;
    }
    label_offsets[ret_label] = (uint32_t)b->obj->text.len;
    /* 中文：收尾：恢复被调用者保存寄存器、ra/s0、ADD SP、RET。 */
    /* English: Epilogue: restore callee-saved registers, ra/s0, ADD SP, RET. */
    for (int i = 0; i < alloc.reg_count; i++) {
        emit_u32n(b, rv64_ld(alloc.regs[i], RV64_SP, 16 + 8 * i));
    }
    emit_u32n(b, rv64_ld(RV64_RA, RV64_SP, 8));
    emit_u32n(b, rv64_ld(RV64_FP, RV64_SP, 0));
    emit_sp_adjust(b, true, total);
    emit_u32n(b, rv64_ret());
    if (b->oom) {
        goto fail;
    }
    for (size_t i = 0; i < fixups.count; i++) {
        const rv64_fixup_item *f = &fixups.items[i];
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
        const uint8_t *raw = b->obj->text.data + pos;
        uint32_t orig = (uint32_t)raw[0] | ((uint32_t)raw[1] << 8) |
                        ((uint32_t)raw[2] << 16) | ((uint32_t)raw[3] << 24);
        uint32_t insn;
        if (f->kind == (uint8_t)RV64_FIXUP_B12) {
            if (delta < -4096 || delta > 4094 || (delta & 3) != 0) {
                goto fail;
            }
            insn = rv_b(f->aux, (int)((orig >> 15) & 31u),
                        (int)((orig >> 20) & 31u), (int)delta);
        } else if (f->kind == (uint8_t)RV64_FIXUP_J20) {
            if (delta < -(1LL << 20) || delta > (1LL << 20) - 4 ||
                (delta & 3) != 0) {
                goto fail;
            }
            insn = rv_j((int)((orig >> 7) & 31u), (int)delta);
        } else {
            goto fail;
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

bool li_riscv64_codegen_object(const li_program *program,
                               const li_ir_module *module, li_object *out)
{
    if (program == NULL || module == NULL || out == NULL) {
        return false;
    }
    li_object_init(out, LI_OBJ_ARCH_RISCV64);
    if (module->oom || module->unsupported ||
        module->fn_count != program->fn_count ||
        module->entry_fn < 0 ||
        (size_t)module->entry_fn >= program->fn_count) {
        li_object_free(out);
        return false;
    }
    rv64_builder b;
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
        if (!rv64_emit_function(&b, i)) {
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
bool li_riscv64_codegen_objects(const li_program *program,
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
    rv64_builder b;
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
        li_object_init(obj, LI_OBJ_ARCH_RISCV64);
        b.obj = obj;
        if (li_object_add_symbol(obj, fn->name, fn->len,
                                 LI_OBJ_BIND_GLOBAL, LI_OBJ_SEC_TEXT,
                                 0) != 0) {
            return false;
        }
        if (!rv64_emit_function(&b, i) || b.oom) {
            return false;
        }
    }
    return true;
}
