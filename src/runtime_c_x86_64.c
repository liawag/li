/* 中文：x86_64 Linux 自研 C 标准库/POSIX 兼容运行时对象生成器（全机器码发射，不依赖系统 C 工具链）。 */
/* English: Self-built C standard library/POSIX compatibility runtime object emitter for x86_64 Linux (all machine code, no system C toolchain). */
#include "li/x86_64.h"

#include <stdlib.h>
#include <string.h>

enum {
    RAX = 0, RCX = 1, RDX = 2, RBX = 3, RSP = 4, RBP = 5, RSI = 6, RDI = 7,
    R8 = 8, R9 = 9, R10 = 10, R11 = 11, R12 = 12, R13 = 13, R14 = 14, R15 = 15
};

#define EMAX_LABELS 4096
#define EMAX_FIX 16384
#define EMAX_SYMS 1024
#define EMAX_RELS 4096

typedef struct {
    char name[64];
    uint32_t offset;
    bool local;
} em_sym;

typedef struct {
    size_t pos;
    int sym;
    int32_t addend;
} em_rel;

typedef struct {
    uint8_t *buf;
    size_t len;
    size_t cap;
    int32_t label_pos[EMAX_LABELS];
    int label_count;
    size_t fix_pos[EMAX_FIX];
    int fix_label[EMAX_FIX];
    size_t fix_count;
    em_sym syms[EMAX_SYMS];
    size_t sym_count;
    em_rel rels[EMAX_RELS];
    size_t rel_count;
    bool oom;
} em_t;

static void em_grow(em_t *em, size_t need)
{
    if (em->oom) {
        return;
    }
    if (em->len + need <= em->cap) {
        return;
    }
    size_t cap = em->cap == 0 ? 4096 : em->cap;
    while (cap < em->len + need) {
        cap *= 2;
    }
    uint8_t *nb = (uint8_t *)realloc(em->buf, cap);
    if (nb == NULL) {
        em->oom = true;
        return;
    }
    em->buf = nb;
    em->cap = cap;
}

static void e8(em_t *em, uint8_t v)
{
    em_grow(em, 1);
    if (!em->oom) {
        em->buf[em->len++] = v;
    }
}

static void e32(em_t *em, uint32_t v)
{
    e8(em, (uint8_t)(v & 0xFFu));
    e8(em, (uint8_t)((v >> 8) & 0xFFu));
    e8(em, (uint8_t)((v >> 16) & 0xFFu));
    e8(em, (uint8_t)((v >> 24) & 0xFFu));
}

static void e64(em_t *em, uint64_t v)
{
    e32(em, (uint32_t)(v & 0xFFFFFFFFu));
    e32(em, (uint32_t)(v >> 32));
}

static void erex(em_t *em, int w, int r, int x, int b, bool force)
{
    uint8_t v = 0x40;
    if (w) {
        v |= 8;
    }
    if (r >= 8) {
        v |= 4;
    }
    if (x >= 8) {
        v |= 2;
    }
    if (b >= 8) {
        v |= 1;
    }
    if (v != 0x40 || force) {
        e8(em, v);
    }
}

static void emodrm(em_t *em, int reg, int rm)
{
    e8(em, (uint8_t)(0xC0 | ((reg & 7) << 3) | (rm & 7)));
}

static void emem(em_t *em, int reg, int base, int32_t disp)
{
    int mod;
    if (disp == 0 && (base & 7) != 5) {
        mod = 0;
    } else if (disp >= -128 && disp <= 127) {
        mod = 1;
    } else {
        mod = 2;
    }
    e8(em, (uint8_t)((mod << 6) | ((reg & 7) << 3) | (base & 7)));
    if ((base & 7) == 4) {
        e8(em, 0x24);
    }
    if (mod == 1) {
        e8(em, (uint8_t)(int8_t)disp);
    } else if (mod == 2) {
        e32(em, (uint32_t)disp);
    }
}

static int new_label(em_t *em)
{
    if (em->label_count >= EMAX_LABELS) {
        em->oom = true;
        return 0;
    }
    em->label_pos[em->label_count] = -1;
    return em->label_count++;
}

static void bind_label(em_t *em, int label)
{
    if (label < 0 || label >= em->label_count) {
        return;
    }
    em->label_pos[label] = (int32_t)em->len;
    for (size_t i = 0; i < em->fix_count; i++) {
        if (em->fix_label[i] == label) {
            size_t pos = em->fix_pos[i];
            int32_t rel = (int32_t)em->len - (int32_t)(pos + 4);
            em->buf[pos + 0] = (uint8_t)(rel & 0xFF);
            em->buf[pos + 1] = (uint8_t)((rel >> 8) & 0xFF);
            em->buf[pos + 2] = (uint8_t)((rel >> 16) & 0xFF);
            em->buf[pos + 3] = (uint8_t)((rel >> 24) & 0xFF);
        }
    }
}

static void add_fix(em_t *em, int label)
{
    size_t pos = em->len;
    e32(em, 0);
    if (label >= 0 && label < em->label_count &&
        em->label_pos[label] >= 0) {
        int32_t rel = em->label_pos[label] - (int32_t)(pos + 4);
        em->buf[pos + 0] = (uint8_t)(rel & 0xFF);
        em->buf[pos + 1] = (uint8_t)((rel >> 8) & 0xFF);
        em->buf[pos + 2] = (uint8_t)((rel >> 16) & 0xFF);
        em->buf[pos + 3] = (uint8_t)((rel >> 24) & 0xFF);
        return;
    }
    if (em->fix_count >= EMAX_FIX) {
        em->oom = true;
        return;
    }
    em->fix_pos[em->fix_count] = pos;
    em->fix_label[em->fix_count] = label;
    em->fix_count++;
}

static int declare_sym(em_t *em, const char *name, bool local)
{
    for (size_t i = 0; i < em->sym_count; i++) {
        if (strcmp(em->syms[i].name, name) == 0) {
            return (int)i;
        }
    }
    if (em->sym_count >= EMAX_SYMS) {
        em->oom = true;
        return 0;
    }
    int idx = (int)em->sym_count++;
    memset(&em->syms[idx], 0, sizeof(em->syms[idx]));
    strncpy(em->syms[idx].name, name, sizeof(em->syms[idx].name) - 1);
    em->syms[idx].local = local;
    return idx;
}

static void add_rel(em_t *em, int sym, int32_t addend)
{
    if (em->rel_count >= EMAX_RELS) {
        em->oom = true;
        return;
    }
    em->rels[em->rel_count].pos = em->len;
    em->rels[em->rel_count].sym = sym;
    em->rels[em->rel_count].addend = addend;
    em->rel_count++;
}

/* 中文：基础指令发射辅助。 / English: basic instruction emit helpers. */
static void em_push(em_t *em, int r)
{
    erex(em, 0, 0, 0, r, false);
    e8(em, (uint8_t)(0x50 + (r & 7)));
}

static void em_pop(em_t *em, int r)
{
    erex(em, 0, 0, 0, r, false);
    e8(em, (uint8_t)(0x58 + (r & 7)));
}

static void em_ret(em_t *em)
{
    e8(em, 0xC3);
}

static void em_leave(em_t *em)
{
    e8(em, 0xC9);
}

static void em_syscall(em_t *em)
{
    e8(em, 0x0F);
    e8(em, 0x05);
}

static void em_mov_ri64(em_t *em, int dst, uint64_t imm)
{
    erex(em, 1, 0, 0, dst, false);
    e8(em, (uint8_t)(0xB8 + (dst & 7)));
    e64(em, imm);
}

static void em_mov_ri32(em_t *em, int dst, uint32_t imm)
{
    erex(em, 0, 0, 0, dst, false);
    e8(em, (uint8_t)(0xB8 + (dst & 7)));
    e32(em, imm);
}

static void em_mov_rr(em_t *em, int w, int dst, int src)
{
    erex(em, w, src, 0, dst, false);
    e8(em, 0x89);
    emodrm(em, src, dst);
}

static void em_mov_rm(em_t *em, int w, int dst, int base, int32_t disp)
{
    erex(em, w, dst, 0, base, false);
    e8(em, 0x8B);
    emem(em, dst, base, disp);
}

static void em_mov_mr(em_t *em, int w, int base, int32_t disp, int src)
{
    erex(em, w, src, 0, base, false);
    e8(em, 0x89);
    emem(em, src, base, disp);
}

static void em_movzx_r32_m8(em_t *em, int dst, int base, int32_t disp)
{
    erex(em, 0, dst, 0, base, false);
    e8(em, 0x0F);
    e8(em, 0xB6);
    emem(em, dst, base, disp);
}

static void em_mov_m8_r8(em_t *em, int base, int32_t disp, int src)
{
    erex(em, 0, src, 0, base, src >= 4 || base >= 8);
    e8(em, 0x88);
    emem(em, src, base, disp);
}

static void em_alu_rr(em_t *em, int w, uint8_t op, int dst, int src)
{
    erex(em, w, src, 0, dst, false);
    e8(em, op);
    emodrm(em, src, dst);
}

static void em_add_rr(em_t *em, int w, int dst, int src) { em_alu_rr(em, w, 0x01, dst, src); }
static void em_sub_rr(em_t *em, int w, int dst, int src) { em_alu_rr(em, w, 0x29, dst, src); }
static void em_cmp_rr(em_t *em, int w, int lhs, int rhs) { em_alu_rr(em, w, 0x39, lhs, rhs); }
static void em_test_rr(em_t *em, int w, int a, int b) { em_alu_rr(em, w, 0x85, a, b); }

static void em_alu_ri(em_t *em, int w, int ext, int dst, int32_t imm)
{
    erex(em, w, 0, 0, dst, false);
    e8(em, 0x81);
    emodrm(em, ext, dst);
    e32(em, (uint32_t)imm);
}

static void em_add_ri(em_t *em, int w, int dst, int32_t imm) { em_alu_ri(em, w, 0, dst, imm); }
static void em_sub_ri(em_t *em, int w, int dst, int32_t imm) { em_alu_ri(em, w, 5, dst, imm); }
static void em_and_ri(em_t *em, int w, int dst, int32_t imm) { em_alu_ri(em, w, 4, dst, imm); }
static void em_cmp_ri(em_t *em, int w, int reg, int32_t imm) { em_alu_ri(em, w, 7, reg, imm); }
static void em_or_ri(em_t *em, int w, int dst, int32_t imm) { em_alu_ri(em, w, 1, dst, imm); }

static void em_shift_ri(em_t *em, int w, int ext, int dst, uint8_t imm)
{
    erex(em, w, 0, 0, dst, false);
    e8(em, 0xC1);
    emodrm(em, ext, dst);
    e8(em, imm);
}

static void em_imul_rr(em_t *em, int w, int dst, int src)
{
    erex(em, w, dst, 0, src, false);
    e8(em, 0x0F);
    e8(em, 0xAF);
    emodrm(em, dst, src);
}

static void em_imul_rri(em_t *em, int w, int dst, int src, int32_t imm)
{
    erex(em, w, dst, 0, src, false);
    e8(em, 0x69);
    emodrm(em, dst, src);
    e32(em, (uint32_t)imm);
}

static void em_div_r(em_t *em, int w, int reg) { erex(em, w, 0, 0, reg, false); e8(em, 0xF7); emodrm(em, 6, reg); }
static void em_neg_r(em_t *em, int w, int reg) { erex(em, w, 0, 0, reg, false); e8(em, 0xF7); emodrm(em, 3, reg); }

static void em_movsxd(em_t *em, int dst, int src) { erex(em, 1, dst, 0, src, false); e8(em, 0x63); emodrm(em, dst, src); }

static void em_lea(em_t *em, int dst, int base, int32_t disp)
{
    erex(em, 1, dst, 0, base, false);
    e8(em, 0x8D);
    emem(em, dst, base, disp);
}

static void em_lea_sym(em_t *em, int dst, const char *sym)
{
    int s = declare_sym(em, sym, true);
    erex(em, 1, dst, 0, 0, false);
    e8(em, 0x8D);
    e8(em, (uint8_t)(((dst & 7) << 3) | 5));
    add_rel(em, s, -4);
    e32(em, 0);
}

static void em_call_sym(em_t *em, const char *sym)
{
    int s = declare_sym(em, sym, false);
    e8(em, 0xE8);
    add_rel(em, s, -4);
    e32(em, 0);
}

static void em_call_reg(em_t *em, int reg)
{
    erex(em, 0, 0, 0, reg, false);
    e8(em, 0xFF);
    emodrm(em, 2, reg);
}

static void em_jmp(em_t *em, int label)
{
    e8(em, 0xE9);
    add_fix(em, label);
}

static void em_jcc(em_t *em, int cond, int label)
{
    e8(em, 0x0F);
    e8(em, (uint8_t)(0x80 | cond));
    add_fix(em, label);
}

static void em_jz(em_t *em, int label) { em_jcc(em, 4, label); }
static void em_jnz(em_t *em, int label) { em_jcc(em, 5, label); }
static void em_js(em_t *em, int label) { em_jcc(em, 8, label); }
static void em_jns(em_t *em, int label) { em_jcc(em, 9, label); }
static void em_jl(em_t *em, int label) { em_jcc(em, 12, label); }
static void em_jge(em_t *em, int label) { em_jcc(em, 13, label); }
static void em_jle(em_t *em, int label) { em_jcc(em, 14, label); }
static void em_jg(em_t *em, int label) { em_jcc(em, 15, label); }
static void em_jb(em_t *em, int label) { em_jcc(em, 2, label); }
static void em_jae(em_t *em, int label) { em_jcc(em, 3, label); }
static void em_jbe(em_t *em, int label) { em_jcc(em, 6, label); }
static void em_ja(em_t *em, int label) { em_jcc(em, 7, label); }

static void em_begin(em_t *em, int sym, uint32_t frame)
{
    em->syms[sym].offset = (uint32_t)em->len;
    em_push(em, RBP);
    em_mov_rr(em, 1, RBP, RSP);
    if (frame != 0) {
        em_sub_ri(em, 1, RSP, (int32_t)frame);
    }
}

static void em_end(em_t *em)
{
    em_leave(em);
    em_ret(em);
}

/* 中文：生成期全局状态基址（固定虚拟地址，mmap NOREPLACE 惰性映射；errno/rand/heap 状态）。 */
/* English: generation-time global state base (fixed virtual address lazily mapped with mmap NOREPLACE; errno/rand/heap state). */
#define LI_C_GLOBAL_ADDR 0x200000000000ULL

static void emit_globals(em_t *em)
{
    int sym = declare_sym(em, "li_rt_globals", true);
    em_begin(em, sym, 0);
    em_push(em, RCX);
    em_push(em, R11);
    em_mov_ri32(em, RAX, 9);
    em_mov_ri64(em, RDI, LI_C_GLOBAL_ADDR);
    em_mov_ri32(em, RSI, 4096);
    em_mov_ri32(em, RDX, 3);
    em_mov_ri32(em, R10, 0x100022);
    em_mov_ri64(em, R8, (uint64_t)-1);
    em_mov_ri32(em, R9, 0);
    em_syscall(em);
    em_pop(em, R11);
    em_pop(em, RCX);
    em_mov_ri64(em, RAX, LI_C_GLOBAL_ADDR);
    em_end(em);
}

/* 中文：把系统调用返回值转换为 C 约定：负 in [-4095,-1] 时设置 errno 并返回 -1。 */
/* English: convert a syscall result to C convention: negative in [-4095,-1] sets errno and returns -1. */
static void emit_sysret(em_t *em)
{
    int sym = declare_sym(em, "li_rt_sysret", true);
    em_begin(em, sym, 0);
    int ok = new_label(em);
    em_test_rr(em, 1, RAX, RAX);
    em_jns(em, ok);
    em_cmp_ri(em, 1, RAX, -4095);
    em_jl(em, ok);
    em_neg_r(em, 0, RAX);
    em_mov_rr(em, 0, RCX, RAX);
    em_call_sym(em, "li_rt_globals");
    em_mov_mr(em, 0, RAX, 0, RCX);
    em_mov_ri64(em, RAX, (uint64_t)-1);
    bind_label(em, ok);
    em_end(em);
}

/* 中文：无参 C ABI 包装的简单系统调用：rdi 等参数已就位时使用。 */
/* English: Simple syscall wrappers following the C ABI; arguments are already in registers. */
static void emit_syscall_wrapper(em_t *em, const char *name, uint32_t nr,
                                 bool arg_result_i32, uint32_t frame)
{
    int sym = declare_sym(em, name, false);
    em_begin(em, sym, frame);
    if (frame != 0) {
        em_mov_ri32(em, RAX, nr);
        em_syscall(em);
        em_call_sym(em, "li_rt_sysret");
        if (arg_result_i32) {
            em_mov_rr(em, 0, RAX, RAX);
        }
        em_end(em);
        return;
    }
    em_mov_ri32(em, RAX, nr);
    em_syscall(em);
    em_call_sym(em, "li_rt_sysret");
    em_end(em);
}

static void emit_abs(em_t *em, const char *name, int width)
{
    int sym = declare_sym(em, name, false);
    em_begin(em, sym, 0);
    if (width == 32) {
        em_mov_rr(em, 0, RAX, RDI);
        int done = new_label(em);
        em_test_rr(em, 0, RAX, RAX);
        em_jns(em, done);
        em_neg_r(em, 0, RAX);
        bind_label(em, done);
    } else {
        em_mov_rr(em, 1, RAX, RDI);
        int done = new_label(em);
        em_test_rr(em, 1, RAX, RAX);
        em_jns(em, done);
        em_neg_r(em, 1, RAX);
        bind_label(em, done);
    }
    em_end(em);
}

static void emit_rand(em_t *em)
{
    int sym = declare_sym(em, "rand", false);
    em_begin(em, sym, 0);
    em_call_sym(em, "li_rt_globals");
    em_mov_rm(em, 0, RCX, RAX, 8);
    em_imul_rri(em, 0, RCX, RCX, 1103515245);
    em_add_ri(em, 0, RCX, 12345);
    em_mov_mr(em, 0, RAX, 8, RCX);
    em_mov_rr(em, 0, RAX, RCX);
    em_shift_ri(em, 0, 5, RAX, 16);
    em_and_ri(em, 0, RAX, 0x7FFF);
    em_end(em);
}

static void emit_srand(em_t *em)
{
    int sym = declare_sym(em, "srand", false);
    em_begin(em, sym, 16);
    em_mov_mr(em, 0, RBP, -8, RDI);
    em_call_sym(em, "li_rt_globals");
    em_mov_rm(em, 0, RDI, RBP, -8);
    em_mov_mr(em, 0, RAX, 8, RDI);
    em_end(em);
}

static void emit_errno_location(em_t *em)
{
    int sym = declare_sym(em, "__errno_location", false);
    em_begin(em, sym, 0);
    em_call_sym(em, "li_rt_globals");
    em_end(em);
}

static void emit_getpid_like(em_t *em, const char *name, uint32_t nr)
{
    int sym = declare_sym(em, name, false);
    em_begin(em, sym, 0);
    em_mov_ri32(em, RAX, nr);
    em_syscall(em);
    em_end(em);
}

static void emit_write_read(em_t *em, const char *name, uint32_t nr)
{
    int sym = declare_sym(em, name, false);
    em_begin(em, sym, 16);
    em_mov_ri32(em, RAX, nr);
    em_syscall(em);
    em_call_sym(em, "li_rt_sysret");
    em_end(em);
}

static void emit_close(em_t *em)
{
    int sym = declare_sym(em, "close", false);
    em_begin(em, sym, 16);
    em_mov_ri32(em, RAX, 3);
    em_syscall(em);
    em_call_sym(em, "li_rt_sysret");
    em_mov_rr(em, 0, RAX, RAX);
    em_end(em);
}

static void emit_getpagesize(em_t *em)
{
    int sym = declare_sym(em, "getpagesize", false);
    em_begin(em, sym, 0);
    em_mov_ri32(em, RAX, 4096);
    em_end(em);
}

static void emit_putchar(em_t *em)
{
    int sym = declare_sym(em, "putchar", false);
    em_begin(em, sym, 16);
    em_mov_m8_r8(em, RBP, -8, RDI);
    em_mov_ri32(em, RAX, 1);
    em_mov_ri32(em, RDI, 1);
    em_lea(em, RSI, RBP, -8);
    em_mov_ri32(em, RDX, 1);
    em_syscall(em);
    em_movzx_r32_m8(em, RAX, RBP, -8);
    em_end(em);
}

static void emit_strlen(em_t *em)
{
    int sym = declare_sym(em, "strlen", false);
    em_begin(em, sym, 0);
    em_mov_rr(em, 0, RAX, RAX);
    em_mov_ri64(em, RAX, 0);
    int loop = new_label(em);
    int done = new_label(em);
    bind_label(em, loop);
    em_movzx_r32_m8(em, RCX, RDI, 0);
    em_test_rr(em, 0, RCX, RCX);
    em_jz(em, done);
    em_add_ri(em, 1, RDI, 1);
    em_add_ri(em, 1, RAX, 1);
    em_jmp(em, loop);
    bind_label(em, done);
    em_end(em);
}

static void emit_strcmp(em_t *em)
{
    int sym = declare_sym(em, "strcmp", false);
    em_begin(em, sym, 0);
    int loop = new_label(em);
    int done = new_label(em);
    bind_label(em, loop);
    em_movzx_r32_m8(em, RAX, RDI, 0);
    em_movzx_r32_m8(em, RCX, RSI, 0);
    em_sub_rr(em, 0, RAX, RCX);
    em_jnz(em, done);
    em_test_rr(em, 0, RCX, RCX);
    em_jz(em, done);
    em_add_ri(em, 1, RDI, 1);
    em_add_ri(em, 1, RSI, 1);
    em_jmp(em, loop);
    bind_label(em, done);
    em_end(em);
}

static void emit_strncmp(em_t *em)
{
    int sym = declare_sym(em, "strncmp", false);
    em_begin(em, sym, 0);
    int loop = new_label(em);
    int eq = new_label(em);
    int done = new_label(em);
    em_test_rr(em, 1, RDX, RDX);
    em_jz(em, eq);
    bind_label(em, loop);
    em_movzx_r32_m8(em, RAX, RDI, 0);
    em_movzx_r32_m8(em, RCX, RSI, 0);
    em_sub_rr(em, 0, RAX, RCX);
    em_jnz(em, done);
    em_test_rr(em, 0, RCX, RCX);
    em_jz(em, eq);
    em_sub_ri(em, 1, RDX, 1);
    em_jz(em, eq);
    em_add_ri(em, 1, RDI, 1);
    em_add_ri(em, 1, RSI, 1);
    em_jmp(em, loop);
    bind_label(em, eq);
    em_mov_ri32(em, RAX, 0);
    bind_label(em, done);
    em_end(em);
}

static void emit_strcpy(em_t *em)
{
    int sym = declare_sym(em, "strcpy", false);
    em_begin(em, sym, 0);
    em_mov_rr(em, 1, R8, RDI);
    int loop = new_label(em);
    int done = new_label(em);
    bind_label(em, loop);
    em_movzx_r32_m8(em, RDX, RSI, 0);
    em_mov_m8_r8(em, RDI, 0, RDX);
    em_test_rr(em, 0, RDX, RDX);
    em_jz(em, done);
    em_add_ri(em, 1, RDI, 1);
    em_add_ri(em, 1, RSI, 1);
    em_jmp(em, loop);
    bind_label(em, done);
    em_mov_rr(em, 1, RAX, R8);
    em_end(em);
}

static void emit_strncpy(em_t *em)
{
    int sym = declare_sym(em, "strncpy", false);
    em_begin(em, sym, 0);
    em_mov_rr(em, 1, R8, RDI);
    int loop = new_label(em);
    int pad = new_label(em);
    int done = new_label(em);
    bind_label(em, loop);
    em_test_rr(em, 1, RDX, RDX);
    em_jz(em, done);
    em_movzx_r32_m8(em, RCX, RSI, 0);
    em_mov_m8_r8(em, RDI, 0, RCX);
    em_add_ri(em, 1, RDI, 1);
    em_sub_ri(em, 1, RDX, 1);
    em_test_rr(em, 0, RCX, RCX);
    em_jz(em, pad);
    em_add_ri(em, 1, RSI, 1);
    em_jmp(em, loop);
    bind_label(em, pad);
    em_test_rr(em, 1, RDX, RDX);
    em_jz(em, done);
    em_mov_ri32(em, RCX, 0);
    em_mov_m8_r8(em, RDI, 0, RCX);
    em_add_ri(em, 1, RDI, 1);
    em_sub_ri(em, 1, RDX, 1);
    em_jmp(em, pad);
    bind_label(em, done);
    em_mov_rr(em, 1, RAX, R8);
    em_end(em);
}

static void emit_strcat(em_t *em)
{
    int sym = declare_sym(em, "strcat", false);
    em_begin(em, sym, 0);
    em_mov_rr(em, 1, RAX, RDI);
    int scan = new_label(em);
    int copy = new_label(em);
    int done = new_label(em);
    bind_label(em, scan);
    em_movzx_r32_m8(em, RCX, RDI, 0);
    em_test_rr(em, 0, RCX, RCX);
    em_jz(em, copy);
    em_add_ri(em, 1, RDI, 1);
    em_jmp(em, scan);
    bind_label(em, copy);
    em_movzx_r32_m8(em, RCX, RSI, 0);
    em_mov_m8_r8(em, RDI, 0, RCX);
    em_test_rr(em, 0, RCX, RCX);
    em_jz(em, done);
    em_add_ri(em, 1, RDI, 1);
    em_add_ri(em, 1, RSI, 1);
    em_jmp(em, copy);
    bind_label(em, done);
    em_end(em);
}

static void emit_strncat(em_t *em)
{
    int sym = declare_sym(em, "strncat", false);
    em_begin(em, sym, 0);
    em_mov_rr(em, 1, R8, RDI);
    int scan = new_label(em);
    int copy = new_label(em);
    int term = new_label(em);
    int done = new_label(em);
    bind_label(em, scan);
    em_movzx_r32_m8(em, RCX, RDI, 0);
    em_test_rr(em, 0, RCX, RCX);
    em_jz(em, copy);
    em_add_ri(em, 1, RDI, 1);
    em_jmp(em, scan);
    bind_label(em, copy);
    em_test_rr(em, 1, RDX, RDX);
    em_jz(em, term);
    em_movzx_r32_m8(em, RCX, RSI, 0);
    em_mov_m8_r8(em, RDI, 0, RCX);
    em_test_rr(em, 0, RCX, RCX);
    em_jz(em, done);
    em_add_ri(em, 1, RDI, 1);
    em_add_ri(em, 1, RSI, 1);
    em_sub_ri(em, 1, RDX, 1);
    em_jmp(em, copy);
    bind_label(em, term);
    em_mov_ri32(em, RCX, 0);
    em_mov_m8_r8(em, RDI, 0, RCX);
    bind_label(em, done);
    em_mov_rr(em, 1, RAX, R8);
    em_end(em);
}

static void emit_strchr(em_t *em)
{
    int sym = declare_sym(em, "strchr", false);
    em_begin(em, sym, 0);
    int loop = new_label(em);
    int found = new_label(em);
    int notfound = new_label(em);
    bind_label(em, loop);
    em_movzx_r32_m8(em, RAX, RDI, 0);
    em_cmp_rr(em, 0, RAX, RSI);
    em_jz(em, found);
    em_test_rr(em, 0, RAX, RAX);
    em_jz(em, notfound);
    em_add_ri(em, 1, RDI, 1);
    em_jmp(em, loop);
    bind_label(em, found);
    em_mov_rr(em, 1, RAX, RDI);
    int done = new_label(em);
    em_jmp(em, done);
    bind_label(em, notfound);
    em_mov_ri64(em, RAX, 0);
    bind_label(em, done);
    em_end(em);
}

static void emit_strrchr(em_t *em)
{
    int sym = declare_sym(em, "strrchr", false);
    em_begin(em, sym, 0);
    em_mov_ri64(em, R8, 0);
    int loop = new_label(em);
    int no = new_label(em);
    int done = new_label(em);
    bind_label(em, loop);
    em_movzx_r32_m8(em, RAX, RDI, 0);
    em_cmp_rr(em, 0, RAX, RSI);
    em_jnz(em, no);
    em_mov_rr(em, 1, R8, RDI);
    bind_label(em, no);
    em_test_rr(em, 0, RAX, RAX);
    em_jz(em, done);
    em_add_ri(em, 1, RDI, 1);
    em_jmp(em, loop);
    bind_label(em, done);
    em_mov_rr(em, 1, RAX, R8);
    em_end(em);
}

static void emit_strstr(em_t *em)
{
    int sym = declare_sym(em, "strstr", false);
    em_begin(em, sym, 0);
    int empty = new_label(em);
    int nonempty = new_label(em);
    int outer = new_label(em);
    int inner = new_label(em);
    int next = new_label(em);
    int found = new_label(em);
    int notfound = new_label(em);
    int done = new_label(em);
    em_movzx_r32_m8(em, RAX, RSI, 0);
    em_test_rr(em, 0, RAX, RAX);
    em_jz(em, empty);
    bind_label(em, nonempty);
    em_mov_rr(em, 1, R9, RDI);
    bind_label(em, outer);
    em_movzx_r32_m8(em, RAX, R9, 0);
    em_test_rr(em, 0, RAX, RAX);
    em_jz(em, notfound);
    em_mov_rr(em, 1, R10, R9);
    em_mov_rr(em, 1, R11, RSI);
    bind_label(em, inner);
    em_movzx_r32_m8(em, RAX, R10, 0);
    em_movzx_r32_m8(em, RCX, R11, 0);
    em_cmp_rr(em, 0, RAX, RCX);
    em_jnz(em, next);
    em_test_rr(em, 0, RCX, RCX);
    em_jz(em, found);
    em_add_ri(em, 1, R10, 1);
    em_add_ri(em, 1, R11, 1);
    em_jmp(em, inner);
    bind_label(em, next);
    em_add_ri(em, 1, R9, 1);
    em_jmp(em, outer);
    bind_label(em, empty);
    em_mov_rr(em, 1, RAX, RDI);
    em_jmp(em, done);
    bind_label(em, found);
    em_mov_rr(em, 1, RAX, R9);
    em_jmp(em, done);
    bind_label(em, notfound);
    em_mov_ri64(em, RAX, 0);
    bind_label(em, done);
    em_end(em);
}

static void emit_memset(em_t *em)
{
    int sym = declare_sym(em, "memset", false);
    em_begin(em, sym, 0);
    em_mov_rr(em, 1, RAX, RDI);
    int loop = new_label(em);
    int done = new_label(em);
    em_test_rr(em, 1, RDX, RDX);
    em_jz(em, done);
    bind_label(em, loop);
    em_mov_m8_r8(em, RDI, 0, RSI);
    em_add_ri(em, 1, RDI, 1);
    em_sub_ri(em, 1, RDX, 1);
    em_jnz(em, loop);
    bind_label(em, done);
    em_end(em);
}

static void emit_memcpy(em_t *em)
{
    int sym = declare_sym(em, "memcpy", false);
    em_begin(em, sym, 0);
    em_mov_rr(em, 1, RAX, RDI);
    int loop = new_label(em);
    int done = new_label(em);
    em_test_rr(em, 1, RDX, RDX);
    em_jz(em, done);
    bind_label(em, loop);
    em_movzx_r32_m8(em, R8, RSI, 0);
    em_mov_m8_r8(em, RDI, 0, R8);
    em_add_ri(em, 1, RSI, 1);
    em_add_ri(em, 1, RDI, 1);
    em_sub_ri(em, 1, RDX, 1);
    em_jnz(em, loop);
    bind_label(em, done);
    em_end(em);
}

static void emit_memmove(em_t *em)
{
    int sym = declare_sym(em, "memmove", false);
    em_begin(em, sym, 0);
    em_mov_rr(em, 1, RAX, RDI);
    int forward = new_label(em);
    int done = new_label(em);
    int floop = new_label(em);
    int bloop = new_label(em);
    em_test_rr(em, 1, RDX, RDX);
    em_jz(em, done);
    em_cmp_rr(em, 1, RDI, RSI);
    em_jbe(em, forward);
    em_mov_rr(em, 1, R8, RSI);
    em_add_rr(em, 1, R8, RDX);
    em_cmp_rr(em, 1, RDI, R8);
    em_jae(em, forward);
    em_add_rr(em, 1, RDI, RDX);
    em_add_rr(em, 1, RSI, RDX);
    em_mov_rr(em, 1, RCX, RDX);
    bind_label(em, bloop);
    em_sub_ri(em, 1, RDI, 1);
    em_sub_ri(em, 1, RSI, 1);
    em_movzx_r32_m8(em, R9, RSI, 0);
    em_mov_m8_r8(em, RDI, 0, R9);
    em_sub_ri(em, 1, RCX, 1);
    em_jnz(em, bloop);
    em_jmp(em, done);
    bind_label(em, forward);
    em_mov_rr(em, 1, RCX, RDX);
    bind_label(em, floop);
    em_movzx_r32_m8(em, R9, RSI, 0);
    em_mov_m8_r8(em, RDI, 0, R9);
    em_add_ri(em, 1, RSI, 1);
    em_add_ri(em, 1, RDI, 1);
    em_sub_ri(em, 1, RCX, 1);
    em_jnz(em, floop);
    bind_label(em, done);
    em_end(em);
}

static void emit_memcmp(em_t *em)
{
    int sym = declare_sym(em, "memcmp", false);
    em_begin(em, sym, 0);
    int loop = new_label(em);
    int eq = new_label(em);
    int done = new_label(em);
    em_test_rr(em, 1, RDX, RDX);
    em_jz(em, eq);
    bind_label(em, loop);
    em_movzx_r32_m8(em, RAX, RDI, 0);
    em_movzx_r32_m8(em, RCX, RSI, 0);
    em_sub_rr(em, 0, RAX, RCX);
    em_jnz(em, done);
    em_add_ri(em, 1, RDI, 1);
    em_add_ri(em, 1, RSI, 1);
    em_sub_ri(em, 1, RDX, 1);
    em_jnz(em, loop);
    bind_label(em, eq);
    em_mov_ri32(em, RAX, 0);
    bind_label(em, done);
    em_end(em);
}

static void emit_memchr(em_t *em)
{
    int sym = declare_sym(em, "memchr", false);
    em_begin(em, sym, 0);
    int loop = new_label(em);
    int found = new_label(em);
    int notfound = new_label(em);
    int done = new_label(em);
    em_test_rr(em, 1, RDX, RDX);
    em_jz(em, notfound);
    bind_label(em, loop);
    em_movzx_r32_m8(em, RAX, RDI, 0);
    em_cmp_rr(em, 0, RAX, RSI);
    em_jz(em, found);
    em_add_ri(em, 1, RDI, 1);
    em_sub_ri(em, 1, RDX, 1);
    em_jnz(em, loop);
    bind_label(em, notfound);
    em_mov_ri64(em, RAX, 0);
    em_jmp(em, done);
    bind_label(em, found);
    em_mov_rr(em, 1, RAX, RDI);
    bind_label(em, done);
    em_end(em);
}

static void emit_atoi(em_t *em)
{
    int sym = declare_sym(em, "atoi", false);
    em_begin(em, sym, 0);
    em_mov_ri32(em, RAX, 0);
    int skip = new_label(em);
    int signdone = new_label(em);
    int loop = new_label(em);
    int done = new_label(em);
    em_mov_ri64(em, R8, 1);
    bind_label(em, skip);
    em_movzx_r32_m8(em, RCX, RDI, 0);
    em_cmp_ri(em, 0, RCX, 32);
    em_jnz(em, signdone);
    em_add_ri(em, 1, RDI, 1);
    em_jmp(em, skip);
    bind_label(em, signdone);
    em_movzx_r32_m8(em, RCX, RDI, 0);
    em_cmp_ri(em, 0, RCX, 45);
    int chkplus = new_label(em);
    em_jnz(em, chkplus);
    em_mov_ri64(em, R8, (uint64_t)-1);
    em_add_ri(em, 1, RDI, 1);
    em_jmp(em, loop);
    bind_label(em, chkplus);
    em_cmp_ri(em, 0, RCX, 43);
    em_jnz(em, loop);
    em_add_ri(em, 1, RDI, 1);
    bind_label(em, loop);
    em_movzx_r32_m8(em, RCX, RDI, 0);
    em_mov_rr(em, 0, RDX, RCX);
    em_sub_ri(em, 0, RDX, 48);
    em_cmp_ri(em, 0, RDX, 9);
    em_ja(em, done);
    em_imul_rri(em, 0, RAX, RAX, 10);
    em_add_rr(em, 0, RAX, RDX);
    em_add_ri(em, 1, RDI, 1);
    em_jmp(em, loop);
    bind_label(em, done);
    em_cmp_ri(em, 1, R8, 1);
    int pos = new_label(em);
    em_jz(em, pos);
    em_neg_r(em, 0, RAX);
    bind_label(em, pos);
    em_end(em);
}

static void emit_malloc_free(em_t *em)
{
    int msym = declare_sym(em, "malloc", false);
    em_begin(em, msym, 64);
    /* locals: [rbp-8]=total(包含16字节头), [rbp-16]=globals, [rbp-32]=chunk, [rbp-40]=user size */
    em_add_ri(em, 1, RDI, 15);
    em_and_ri(em, 1, RDI, -16);
    em_mov_mr(em, 1, RBP, -40, RDI);
    em_add_ri(em, 1, RDI, 16);
    em_mov_mr(em, 1, RBP, -8, RDI);
    em_call_sym(em, "li_rt_globals");
    em_mov_mr(em, 1, RBP, -16, RAX);
    em_mov_rm(em, 1, RDX, RAX, 16);
    em_mov_rm(em, 1, R8, RAX, 24);
    em_mov_rm(em, 1, RCX, RBP, -8);
    int newchunk = new_label(em);
    int have = new_label(em);
    em_test_rr(em, 1, RDX, RDX);
    em_jz(em, newchunk);
    em_mov_rr(em, 1, R9, RDX);
    em_add_rr(em, 1, R9, RCX);
    em_cmp_rr(em, 1, R9, R8);
    em_jbe(em, have);
    bind_label(em, newchunk);
    /* chunk = max(1MiB, align4096(total)) */
    em_mov_rr(em, 1, RSI, RCX);
    em_add_ri(em, 1, RSI, 4095);
    em_and_ri(em, 1, RSI, -4096);
    int szok = new_label(em);
    em_cmp_ri(em, 1, RSI, 1048576);
    em_jae(em, szok);
    em_mov_ri64(em, RSI, 1048576);
    bind_label(em, szok);
    em_mov_mr(em, 1, RBP, -32, RSI);
    em_mov_ri32(em, RAX, 9);
    em_mov_ri64(em, RDI, 0);
    em_mov_ri32(em, RDX, 3);
    em_mov_ri32(em, R10, 0x22);
    em_mov_ri64(em, R8, (uint64_t)-1);
    em_mov_ri32(em, R9, 0);
    em_syscall(em);
    int fail = new_label(em);
    em_test_rr(em, 1, RAX, RAX);
    em_js(em, fail);
    em_mov_rr(em, 1, RDX, RAX);
    em_mov_rm(em, 1, R8, RBP, -32);
    em_add_rr(em, 1, R8, RAX);
    em_mov_rm(em, 1, RCX, RBP, -16);
    em_mov_mr(em, 1, RCX, 16, RDX);
    em_mov_mr(em, 1, RCX, 24, R8);
    em_mov_rm(em, 1, RCX, RBP, -8);
    bind_label(em, have);
    em_mov_rr(em, 1, R9, RDX);
    em_add_rr(em, 1, R9, RCX);
    em_mov_rm(em, 1, R10, RBP, -16);
    em_mov_mr(em, 1, R10, 16, R9);
    em_mov_rm(em, 1, R9, RBP, -40);
    em_mov_mr(em, 1, RDX, 0, R9);
    em_lea(em, RAX, RDX, 16);
    em_end(em);
    bind_label(em, fail);
    em_mov_ri64(em, RAX, 0);
    em_end(em);

    int fsym = declare_sym(em, "free", false);
    em_begin(em, fsym, 0);
    em_end(em);
}

static void emit_calloc_realloc(em_t *em)
{
    int csym = declare_sym(em, "calloc", false);
    em_begin(em, csym, 32);
    em_mov_rr(em, 1, RAX, RDI);
    em_imul_rr(em, 1, RAX, RSI);
    em_mov_mr(em, 1, RBP, -8, RAX);
    em_mov_rr(em, 1, RDI, RAX);
    em_call_sym(em, "malloc");
    int done = new_label(em);
    em_test_rr(em, 1, RAX, RAX);
    em_jz(em, done);
    em_mov_mr(em, 1, RBP, -16, RAX);
    em_mov_rr(em, 1, RDI, RAX);
    em_mov_ri32(em, RSI, 0);
    em_mov_rm(em, 1, RDX, RBP, -8);
    em_call_sym(em, "memset");
    em_mov_rm(em, 1, RAX, RBP, -16);
    bind_label(em, done);
    em_end(em);

    int rsym = declare_sym(em, "realloc", false);
    em_begin(em, rsym, 48);
    int nullp = new_label(em);
    int fail = new_label(em);
    em_test_rr(em, 1, RDI, RDI);
    em_jz(em, nullp);
    em_mov_mr(em, 1, RBP, -8, RDI);   /* old ptr */
    em_mov_rm(em, 1, RCX, RDI, -16);  /* old size */
    em_mov_mr(em, 1, RBP, -16, RCX);
    em_mov_mr(em, 1, RBP, -24, RSI);  /* new size */
    em_mov_rr(em, 1, RDI, RSI);
    em_call_sym(em, "malloc");
    em_test_rr(em, 1, RAX, RAX);
    em_jz(em, fail);
    em_mov_mr(em, 1, RBP, -32, RAX);
    em_mov_rr(em, 1, RDI, RAX);
    em_mov_rm(em, 1, RSI, RBP, -8);
    em_mov_rm(em, 1, RDX, RBP, -16);
    em_mov_rm(em, 1, RCX, RBP, -24);
    em_cmp_rr(em, 1, RDX, RCX);
    int minok = new_label(em);
    em_jbe(em, minok);
    em_mov_rr(em, 1, RDX, RCX);
    bind_label(em, minok);
    em_call_sym(em, "memcpy");
    em_mov_rm(em, 1, RAX, RBP, -32);
    em_jmp(em, fail);
    bind_label(em, nullp);
    em_mov_rr(em, 1, RDI, RSI);
    em_call_sym(em, "malloc");
    bind_label(em, fail);
    em_end(em);

    int dsym = declare_sym(em, "strdup", false);
    em_begin(em, dsym, 32);
    em_mov_mr(em, 1, RBP, -8, RDI);
    em_call_sym(em, "strlen");
    em_add_ri(em, 1, RAX, 1);
    em_mov_rr(em, 1, RDI, RAX);
    em_call_sym(em, "malloc");
    int sdone = new_label(em);
    em_test_rr(em, 1, RAX, RAX);
    em_jz(em, sdone);
    em_mov_mr(em, 1, RBP, -16, RAX);
    em_mov_rr(em, 1, RDI, RAX);
    em_mov_rm(em, 1, RSI, RBP, -8);
    em_call_sym(em, "strcpy");
    em_mov_rm(em, 1, RAX, RBP, -16);
    bind_label(em, sdone);
    em_end(em);
}

static void emit_puts(em_t *em)
{
    int sym = declare_sym(em, "puts", false);
    em_begin(em, sym, 32);
    em_mov_mr(em, 1, RBP, -8, RDI);
    em_call_sym(em, "strlen");
    em_mov_mr(em, 1, RBP, -16, RAX);
    em_mov_rr(em, 1, RDX, RAX);
    em_mov_rm(em, 1, RSI, RBP, -8);
    em_mov_ri32(em, RDI, 1);
    em_mov_ri32(em, RAX, 1);
    em_syscall(em);
    em_mov_ri32(em, RCX, 10);
    em_mov_m8_r8(em, RBP, -20, RCX);
    em_mov_ri32(em, RAX, 1);
    em_mov_ri32(em, RDI, 1);
    em_lea(em, RSI, RBP, -20);
    em_mov_ri32(em, RDX, 1);
    em_syscall(em);
    em_mov_ri32(em, RAX, 0);
    em_end(em);
}

/* 中文：向 format 输出单个 al 字符（r12=dst 游标，r13=剩余容量，r14=总计数）。 */
/* English: emit one character in al to the formatter (r12=dst cursor, r13=remaining capacity, r14=total count). */
static void emit_fmt_put_al(em_t *em)
{
    int skip = new_label(em);
    int noskip = new_label(em);
    em_test_rr(em, 1, R13, R13);
    em_jz(em, skip);
    em_mov_m8_r8(em, R12, 0, RAX);
    em_add_ri(em, 1, R12, 1);
    em_sub_ri(em, 1, R13, 1);
    bind_label(em, noskip);
    em_add_ri(em, 1, R14, 1);
    bind_label(em, skip);
}

/* 中文：从变参数组（[rbp-40] 指向当前元素）取出一个 64 位参数到 dst。 */
/* English: Fetch one 64-bit argument from the vararg array ([rbp-40] points at the current element) into dst. */
static void emit_fetch_arg(em_t *em, int dst)
{
    em_mov_rm(em, 1, R10, RBP, -40);
    em_mov_rm(em, 1, dst, R10, 0);
    em_add_ri(em, 1, R10, 8);
    em_mov_mr(em, 1, RBP, -40, R10);
}

static void emit_format(em_t *em)
{
    int sym = declare_sym(em, "li_rt_format", true);
    /* 参数：rdi=dst, rsi=cap, rdx=fmt, rcx=args */
    em_begin(em, sym, 0);
    em_push(em, R12);
    em_push(em, R13);
    em_push(em, R14);
    em_push(em, R15);
    em_sub_ri(em, 1, RSP, 160);
    em_mov_rr(em, 1, R12, RDI);
    em_mov_rr(em, 1, R13, RSI);
    em_mov_rr(em, 1, R15, RDX);
    em_mov_mr(em, 1, RBP, -40, RCX);
    em_mov_ri64(em, R14, 0);

    int mainloop = new_label(em);
    int done = new_label(em);
    bind_label(em, mainloop);
    em_movzx_r32_m8(em, RAX, R15, 0);
    em_test_rr(em, 0, RAX, RAX);
    em_jz(em, done);
    em_add_ri(em, 1, R15, 1);
    em_cmp_ri(em, 0, RAX, 37);
    int pct = new_label(em);
    em_jz(em, pct);
    emit_fmt_put_al(em);
    em_jmp(em, mainloop);

    bind_label(em, pct);
    /* 处理 '%' */
    em_movzx_r32_m8(em, RAX, R15, 0);
    em_test_rr(em, 0, RAX, RAX);
    em_jz(em, done);
    em_add_ri(em, 1, R15, 1);
    int notpct = new_label(em);
    em_cmp_ri(em, 0, RAX, 37);
    em_jnz(em, notpct);
    em_mov_ri32(em, RAX, 37);
    emit_fmt_put_al(em);
    em_jmp(em, mainloop);
    bind_label(em, notpct);
    /* 宽度与零填充标志 */
    em_mov_ri64(em, R8, 0); /* width */
    em_mov_ri64(em, R9, 0); /* zero flag */
    int flg = new_label(em);
    em_cmp_ri(em, 0, RAX, 48);
    em_jnz(em, flg);
    em_mov_ri64(em, R9, 1);
    em_movzx_r32_m8(em, RAX, R15, 0);
    em_add_ri(em, 1, R15, 1);
    bind_label(em, flg);
    int wloop = new_label(em);
    int wdone = new_label(em);
    bind_label(em, wloop);
    em_mov_rr(em, 0, RCX, RAX);
    em_sub_ri(em, 0, RCX, 48);
    em_cmp_ri(em, 0, RCX, 9);
    em_ja(em, wdone);
    em_imul_rri(em, 1, R8, R8, 10);
    em_add_rr(em, 1, R8, RCX);
    em_movzx_r32_m8(em, RAX, R15, 0);
    em_add_ri(em, 1, R15, 1);
    em_jmp(em, wloop);
    bind_label(em, wdone);
    /* 长度修饰 l/ll/z */
    em_mov_ri64(em, R10, 0);
    int notl = new_label(em);
    em_cmp_ri(em, 0, RAX, 108);
    em_jnz(em, notl);
    em_mov_ri64(em, R10, 1);
    em_movzx_r32_m8(em, RAX, R15, 0);
    em_add_ri(em, 1, R15, 1);
    em_cmp_ri(em, 0, RAX, 108);
    int notll = new_label(em);
    em_jnz(em, notll);
    em_movzx_r32_m8(em, RAX, R15, 0);
    em_add_ri(em, 1, R15, 1);
    bind_label(em, notll);
    em_jmp(em, wdone);
    bind_label(em, notl);
    em_cmp_ri(em, 0, RAX, 122);
    int notz = new_label(em);
    em_jnz(em, notz);
    em_mov_ri64(em, R10, 1);
    em_movzx_r32_m8(em, RAX, R15, 0);
    em_add_ri(em, 1, R15, 1);
    bind_label(em, notz);
    /* 保存 width/zero/long 到栈局部 */
    em_mov_mr(em, 1, RBP, -48, R8);
    em_mov_mr(em, 1, RBP, -56, R9);
    em_mov_mr(em, 1, RBP, -96, R10);
    /* 分发转换符（当前 RAX 低位为字符） */
    int is_s = new_label(em);
    int is_c = new_label(em);
    int is_u = new_label(em);
    int is_x = new_label(em);
    int is_X = new_label(em);
    int is_o = new_label(em);
    int is_signed = new_label(em);
    em_cmp_ri(em, 0, RAX, 115);
    em_jz(em, is_s);
    em_cmp_ri(em, 0, RAX, 99);
    em_jz(em, is_c);
    em_cmp_ri(em, 0, RAX, 100);
    em_jz(em, is_signed);
    em_cmp_ri(em, 0, RAX, 105);
    em_jz(em, is_signed);
    em_cmp_ri(em, 0, RAX, 117);
    em_jz(em, is_u);
    em_cmp_ri(em, 0, RAX, 120);
    em_jz(em, is_x);
    em_cmp_ri(em, 0, RAX, 88);
    em_jz(em, is_X);
    em_cmp_ri(em, 0, RAX, 111);
    em_jz(em, is_o);
    /* 未知转换符：原样输出字符 */
    emit_fmt_put_al(em);
    em_jmp(em, mainloop);

    /* %s */
    bind_label(em, is_s);
    emit_fetch_arg(em, RSI);
    em_test_rr(em, 1, RSI, RSI);
    int s_ok = new_label(em);
    em_jnz(em, s_ok);
    em_lea_sym(em, RSI, "_li_c_null");
    bind_label(em, s_ok);
    int s_loop = new_label(em);
    int s_done = new_label(em);
    bind_label(em, s_loop);
    em_movzx_r32_m8(em, RAX, RSI, 0);
    em_test_rr(em, 0, RAX, RAX);
    em_jz(em, s_done);
    em_push(em, RSI);
    emit_fmt_put_al(em);
    em_pop(em, RSI);
    em_add_ri(em, 1, RSI, 1);
    em_jmp(em, s_loop);
    bind_label(em, s_done);
    em_jmp(em, mainloop);

    /* %c */
    bind_label(em, is_c);
    emit_fetch_arg(em, RAX);
    emit_fmt_put_al(em);
    em_jmp(em, mainloop);

    /* 公共整数出口：进入时 value 在 RAX，signed 标志由标签决定，base/uppercase 预置 */
    int int_common = new_label(em);
    /* %d/%i */
    bind_label(em, is_signed);
    emit_fetch_arg(em, RAX);
    em_mov_rm(em, 1, R10, RBP, -96);
    em_test_rr(em, 1, R10, R10);
    int d_is_long = new_label(em);
    em_jnz(em, d_is_long);
    em_movsxd(em, RAX, RAX);
    bind_label(em, d_is_long);
    em_mov_ri64(em, R11, 1);
    em_mov_mr(em, 1, RBP, -104, R11);
    em_mov_ri64(em, R11, 10);
    em_mov_mr(em, 1, RBP, -112, R11);
    em_mov_ri64(em, R11, 0);
    em_mov_mr(em, 1, RBP, -88, R11);
    em_jmp(em, int_common);

    /* %u */
    bind_label(em, is_u);
    emit_fetch_arg(em, RAX);
    em_mov_rm(em, 1, R10, RBP, -96);
    em_test_rr(em, 1, R10, R10);
    int u_is_long = new_label(em);
    em_jnz(em, u_is_long);
    em_mov_rr(em, 0, RAX, RAX);
    bind_label(em, u_is_long);
    em_mov_ri64(em, R11, 0);
    em_mov_mr(em, 1, RBP, -104, R11);
    em_mov_ri64(em, R11, 10);
    em_mov_mr(em, 1, RBP, -112, R11);
    em_mov_ri64(em, R11, 0);
    em_mov_mr(em, 1, RBP, -88, R11);
    em_jmp(em, int_common);

    /* %x */
    bind_label(em, is_x);
    emit_fetch_arg(em, RAX);
    em_mov_rm(em, 1, R10, RBP, -96);
    em_test_rr(em, 1, R10, R10);
    int x_is_long = new_label(em);
    em_jnz(em, x_is_long);
    em_mov_rr(em, 0, RAX, RAX);
    bind_label(em, x_is_long);
    em_mov_ri64(em, R11, 0);
    em_mov_mr(em, 1, RBP, -104, R11);
    em_mov_ri64(em, R11, 16);
    em_mov_mr(em, 1, RBP, -112, R11);
    em_mov_ri64(em, R11, 0);
    em_mov_mr(em, 1, RBP, -88, R11);
    em_jmp(em, int_common);

    /* %X */
    bind_label(em, is_X);
    emit_fetch_arg(em, RAX);
    em_mov_rm(em, 1, R10, RBP, -96);
    em_test_rr(em, 1, R10, R10);
    int X_is_long = new_label(em);
    em_jnz(em, X_is_long);
    em_mov_rr(em, 0, RAX, RAX);
    bind_label(em, X_is_long);
    em_mov_ri64(em, R11, 0);
    em_mov_mr(em, 1, RBP, -104, R11);
    em_mov_ri64(em, R11, 16);
    em_mov_mr(em, 1, RBP, -112, R11);
    em_mov_ri64(em, R11, 1);
    em_mov_mr(em, 1, RBP, -88, R11);
    em_jmp(em, int_common);

    /* %o */
    bind_label(em, is_o);
    emit_fetch_arg(em, RAX);
    em_mov_rm(em, 1, R10, RBP, -96);
    em_test_rr(em, 1, R10, R10);
    int o_is_long = new_label(em);
    em_jnz(em, o_is_long);
    em_mov_rr(em, 0, RAX, RAX);
    bind_label(em, o_is_long);
    em_mov_ri64(em, R11, 0);
    em_mov_mr(em, 1, RBP, -104, R11);
    em_mov_ri64(em, R11, 8);
    em_mov_mr(em, 1, RBP, -112, R11);
    em_mov_ri64(em, R11, 0);
    em_mov_mr(em, 1, RBP, -88, R11);
    em_jmp(em, int_common);

    /* 整数公共逻辑：RAX=无符号绝对值，[-104]=signed，[-112]=base，[-88]=uppercase */
    bind_label(em, int_common);
    em_mov_ri64(em, R10, 0);
    em_mov_mr(em, 1, RBP, -64, R10);
    em_mov_rm(em, 1, R10, RBP, -104);
    em_test_rr(em, 1, R10, R10);
    int not_neg = new_label(em);
    em_jz(em, not_neg);
    em_test_rr(em, 1, RAX, RAX);
    em_jns(em, not_neg);
    em_neg_r(em, 1, RAX);
    em_mov_ri64(em, R10, 1);
    em_mov_mr(em, 1, RBP, -64, R10);
    bind_label(em, not_neg);
    em_mov_mr(em, 1, RBP, -120, RAX);
    em_lea(em, R8, RBP, -161);
    em_mov_mr(em, 1, RBP, -128, R8);
    em_mov_ri64(em, RCX, 0);
    em_mov_mr(em, 1, RBP, -72, RCX);
    em_mov_rm(em, 1, R11, RBP, -112);
    int dloop = new_label(em);
    bind_label(em, dloop);
    em_mov_rm(em, 1, RAX, RBP, -120);
    em_mov_ri64(em, RDX, 0);
    em_div_r(em, 1, R11);
    em_mov_mr(em, 1, RBP, -120, RAX);
    em_mov_rr(em, 0, RCX, RDX);
    em_cmp_ri(em, 0, RCX, 10);
    int d_lt10 = new_label(em);
    int d_char = new_label(em);
    em_jb(em, d_lt10);
    em_mov_rm(em, 1, R9, RBP, -88);
    em_test_rr(em, 1, R9, R9);
    int d_upper = new_label(em);
    em_jnz(em, d_upper);
    em_add_ri(em, 0, RCX, 87);
    em_jmp(em, d_char);
    bind_label(em, d_upper);
    em_add_ri(em, 0, RCX, 55);
    em_jmp(em, d_char);
    bind_label(em, d_lt10);
    em_add_ri(em, 0, RCX, 48);
    bind_label(em, d_char);
    em_mov_rm(em, 1, R8, RBP, -128);
    em_mov_m8_r8(em, R8, 0, RCX);
    em_sub_ri(em, 1, R8, 1);
    em_mov_mr(em, 1, RBP, -128, R8);
    em_mov_rm(em, 1, RCX, RBP, -72);
    em_add_ri(em, 1, RCX, 1);
    em_mov_mr(em, 1, RBP, -72, RCX);
    em_mov_rm(em, 1, RAX, RBP, -120);
    em_test_rr(em, 1, RAX, RAX);
    em_jnz(em, dloop);
    em_mov_rm(em, 1, R8, RBP, -128);
    em_add_ri(em, 1, R8, 1);
    em_mov_mr(em, 1, RBP, -80, R8);
    /* 输出：pad spaces, sign, zero pad, digits */
    em_mov_rm(em, 1, RCX, RBP, -48);
    em_mov_rm(em, 1, RDX, RBP, -72);
    em_mov_rm(em, 1, R9, RBP, -64);
    em_add_rr(em, 1, RDX, R9);
    em_mov_ri64(em, R10, 0);
    int nopad = new_label(em);
    em_cmp_rr(em, 1, RCX, RDX);
    em_jbe(em, nopad);
    em_mov_rr(em, 1, R10, RCX);
    em_sub_rr(em, 1, R10, RDX);
    bind_label(em, nopad);
    em_mov_mr(em, 1, RBP, -136, R10);
    em_mov_rm(em, 1, R9, RBP, -56);
    int zero_pad = new_label(em);
    int after_spaces = new_label(em);
    em_test_rr(em, 1, R9, R9);
    em_jnz(em, zero_pad);
    em_mov_rm(em, 1, RCX, RBP, -136);
    int sp_loop = new_label(em);
    bind_label(em, sp_loop);
    em_test_rr(em, 1, RCX, RCX);
    em_jz(em, after_spaces);
    em_mov_ri32(em, RAX, 32);
    em_push(em, RCX);
    emit_fmt_put_al(em);
    em_pop(em, RCX);
    em_sub_ri(em, 1, RCX, 1);
    em_jmp(em, sp_loop);
    bind_label(em, after_spaces);
    bind_label(em, zero_pad);
    em_mov_rm(em, 1, R9, RBP, -64);
    int no_sign = new_label(em);
    em_test_rr(em, 1, R9, R9);
    em_jz(em, no_sign);
    em_mov_ri32(em, RAX, 45);
    emit_fmt_put_al(em);
    bind_label(em, no_sign);
    em_mov_rm(em, 1, R9, RBP, -56);
    int no_zpad = new_label(em);
    em_test_rr(em, 1, R9, R9);
    em_jz(em, no_zpad);
    em_mov_rm(em, 1, RCX, RBP, -136);
    int zp_loop = new_label(em);
    bind_label(em, zp_loop);
    em_test_rr(em, 1, RCX, RCX);
    em_jz(em, no_zpad);
    em_mov_ri32(em, RAX, 48);
    em_push(em, RCX);
    emit_fmt_put_al(em);
    em_pop(em, RCX);
    em_sub_ri(em, 1, RCX, 1);
    em_jmp(em, zp_loop);
    bind_label(em, no_zpad);
    em_mov_rm(em, 1, R10, RBP, -80);
    em_mov_rm(em, 1, RCX, RBP, -72);
    int dg_loop = new_label(em);
    int dg_done = new_label(em);
    bind_label(em, dg_loop);
    em_test_rr(em, 1, RCX, RCX);
    em_jz(em, dg_done);
    em_movzx_r32_m8(em, RAX, R10, 0);
    em_push(em, RCX);
    em_push(em, R10);
    emit_fmt_put_al(em);
    em_pop(em, R10);
    em_pop(em, RCX);
    em_add_ri(em, 1, R10, 1);
    em_sub_ri(em, 1, RCX, 1);
    em_jmp(em, dg_loop);
    bind_label(em, dg_done);
    em_jmp(em, mainloop);

    bind_label(em, done);
    em_mov_rr(em, 1, RAX, R14);
    em_lea(em, RSP, RBP, -32);
    em_pop(em, R15);
    em_pop(em, R14);
    em_pop(em, R13);
    em_pop(em, R12);
    em_pop(em, RBP);
    em_ret(em);
}

static void emit_snprintf(em_t *em)
{
    int sym = declare_sym(em, "snprintf", false);
    em_begin(em, sym, 160);
    /* 参数：rdi=dst, rsi=cap, rdx=fmt, rcx,r8,r9=前三个变参 */
    em_mov_mr(em, 1, RBP, -8, RDI);
    em_mov_mr(em, 1, RBP, -16, RSI);
    em_mov_mr(em, 1, RBP, -24, RDX);
    em_mov_mr(em, 1, RBP, -152, RCX);
    em_mov_mr(em, 1, RBP, -144, R8);
    em_mov_mr(em, 1, RBP, -136, R9);
    /* 复制栈变参 [rbp+16+8k] 到 argbuf[3+k] k=0..12 */
    for (int k = 0; k < 13; k++) {
        em_mov_rm(em, 1, RAX, RBP, 16 + 8 * k);
        em_mov_mr(em, 1, RBP, -128 + 8 * k, RAX);
    }
    em_mov_rm(em, 1, RDI, RBP, -8);
    em_mov_rm(em, 1, RSI, RBP, -16);
    em_mov_rm(em, 1, RDX, RBP, -24);
    em_lea(em, RCX, RBP, -152);
    em_call_sym(em, "li_rt_format");
    em_mov_mr(em, 1, RBP, -24, RAX);
    em_mov_rm(em, 1, RCX, RBP, -16);
    int sn_skip = new_label(em);
    em_test_rr(em, 1, RCX, RCX);
    em_jz(em, sn_skip);
    em_sub_ri(em, 1, RCX, 1);
    int sn_idxok = new_label(em);
    em_cmp_rr(em, 1, RAX, RCX);
    em_jbe(em, sn_idxok);
    em_mov_rr(em, 1, RAX, RCX);
    bind_label(em, sn_idxok);
    em_mov_rm(em, 1, RDI, RBP, -8);
    em_add_rr(em, 1, RDI, RAX);
    em_mov_ri32(em, RCX, 0);
    em_mov_m8_r8(em, RDI, 0, RCX);
    bind_label(em, sn_skip);
    em_mov_rm(em, 1, RAX, RBP, -24);
    em_end(em);
}

static void emit_sprintf(em_t *em)
{
    int sym = declare_sym(em, "sprintf", false);
    em_begin(em, sym, 160);
    /* 参数：rdi=dst, rsi=fmt, rdx,rcx,r8,r9 四个寄存器变参 */
    em_mov_mr(em, 1, RBP, -8, RDI);
    em_mov_mr(em, 1, RBP, -16, RSI);
    em_mov_mr(em, 1, RBP, -152, RDX);
    em_mov_mr(em, 1, RBP, -144, RCX);
    em_mov_mr(em, 1, RBP, -136, R8);
    em_mov_mr(em, 1, RBP, -128, R9);
    for (int k = 0; k < 12; k++) {
        em_mov_rm(em, 1, RAX, RBP, 16 + 8 * k);
        em_mov_mr(em, 1, RBP, -120 + 8 * k, RAX);
    }
    em_mov_rm(em, 1, RDI, RBP, -8);
    em_mov_ri64(em, RSI, 0x7FFFFFFF);
    em_mov_rm(em, 1, RDX, RBP, -16);
    em_lea(em, RCX, RBP, -152);
    em_call_sym(em, "li_rt_format");
    em_mov_mr(em, 1, RBP, -24, RAX);
    em_mov_rm(em, 1, RDI, RBP, -8);
    em_add_rr(em, 1, RDI, RAX);
    em_mov_ri32(em, RCX, 0);
    em_mov_m8_r8(em, RDI, 0, RCX);
    em_mov_rm(em, 1, RAX, RBP, -24);
    em_end(em);
}

static void emit_printf(em_t *em)
{
    int sym = declare_sym(em, "printf", false);
    em_begin(em, sym, 1200);
    /* 参数：rdi=fmt, rsi,rdx,rcx,r8,r9 五个寄存器变参 */
    em_mov_mr(em, 1, RBP, -8, RDI);
    em_mov_mr(em, 1, RBP, -152, RSI);
    em_mov_mr(em, 1, RBP, -144, RDX);
    em_mov_mr(em, 1, RBP, -136, RCX);
    em_mov_mr(em, 1, RBP, -128, R8);
    em_mov_mr(em, 1, RBP, -120, R9);
    for (int k = 0; k < 11; k++) {
        em_mov_rm(em, 1, RAX, RBP, 16 + 8 * k);
        em_mov_mr(em, 1, RBP, -112 + 8 * k, RAX);
    }
    em_lea(em, RDI, RBP, -1200);
    em_mov_ri64(em, RSI, 1024);
    em_mov_rm(em, 1, RDX, RBP, -8);
    em_lea(em, RCX, RBP, -152);
    em_call_sym(em, "li_rt_format");
    em_mov_mr(em, 1, RBP, -16, RAX);
    em_mov_rr(em, 1, RDX, RAX);
    int lenok = new_label(em);
    em_cmp_ri(em, 1, RDX, 1024);
    em_jbe(em, lenok);
    em_mov_ri64(em, RDX, 1024);
    bind_label(em, lenok);
    em_lea(em, RSI, RBP, -1200);
    em_mov_ri32(em, RDI, 1);
    em_mov_ri32(em, RAX, 1);
    em_syscall(em);
    em_mov_rm(em, 1, RAX, RBP, -16);
    em_end(em);
}

static void emit_syscall_generic(em_t *em)
{
    int sym = declare_sym(em, "syscall", false);
    em_begin(em, sym, 16);
    /* rdi=nr, rsi=a1, rdx=a2, rcx=a3, r8=a4, r9=a5, [rbp+16]=a6 */
    em_mov_rr(em, 1, RAX, RDI);
    em_mov_rr(em, 1, RDI, RSI);
    em_mov_rr(em, 1, RSI, RDX);
    em_mov_rr(em, 1, RDX, RCX);
    em_mov_rr(em, 1, R10, R8);
    em_mov_rr(em, 1, R8, R9);
    em_mov_rm(em, 1, R9, RBP, 16);
    em_syscall(em);
    em_call_sym(em, "li_rt_sysret");
    em_end(em);
}

static void emit_exit_like(em_t *em, const char *name)
{
    int sym = declare_sym(em, name, false);
    em_begin(em, sym, 0);
    em_mov_rr(em, 0, RDI, RDI);
    em_mov_ri32(em, RAX, 231);
    em_syscall(em);
    e8(em, 0x0F);
    e8(em, 0x0B);
    em_end(em);
}

static void emit_isatty(em_t *em)
{
    int sym = declare_sym(em, "isatty", false);
    em_begin(em, sym, 64);
    /* ioctl(fd, TCGETS, &termios) */
    em_mov_rr(em, 1, RSI, RDI);
    em_mov_ri32(em, RAX, 16);
    em_mov_ri32(em, RSI, 0x5401);
    em_lea(em, RDX, RBP, -64);
    em_syscall(em);
    em_test_rr(em, 1, RAX, RAX);
    int ok = new_label(em);
    int done = new_label(em);
    em_jns(em, ok);
    em_mov_ri32(em, RAX, 0);
    em_jmp(em, done);
    bind_label(em, ok);
    em_mov_ri32(em, RAX, 1);
    bind_label(em, done);
    em_end(em);
}

static void emit_qsort(em_t *em)
{
    int cmp = declare_sym(em, "li_rt_cmp_int", true);
    em_begin(em, cmp, 0);
    em_mov_rm(em, 0, RAX, RDI, 0);
    em_mov_rm(em, 0, RCX, RSI, 0);
    em_sub_rr(em, 0, RAX, RCX);
    em_end(em);

    int sym = declare_sym(em, "qsort", false);
    em_begin(em, sym, 0);
    em_push(em, RBX);
    em_push(em, R12);
    em_push(em, R13);
    em_push(em, R14);
    em_push(em, R15);
    em_sub_ri(em, 1, RSP, 40);
    em_mov_rr(em, 1, R12, RDI); /* base */
    em_mov_mr(em, 1, RBP, -72, RSI); /* n */
    em_mov_rr(em, 1, R13, RDX); /* size */
    em_mov_rr(em, 1, R14, RCX); /* compar */
    em_mov_rr(em, 1, RDI, RDX);
    em_call_sym(em, "malloc");
    em_mov_mr(em, 1, RBP, -48, RAX); /* temp */
    em_mov_ri64(em, R15, 1);         /* i=1 */
    int outer = new_label(em);
    int outer_done = new_label(em);
    bind_label(em, outer);
    em_mov_rm(em, 1, RAX, RBP, -72);
    em_cmp_rr(em, 1, R15, RAX);
    em_jae(em, outer_done);
    /* key_ptr = base + i*size */
    em_mov_rr(em, 1, RAX, R15);
    em_imul_rr(em, 1, RAX, R13);
    em_add_rr(em, 1, RAX, R12);
    em_mov_mr(em, 1, RBP, -56, RAX);
    em_mov_rm(em, 1, RDI, RBP, -48);
    em_mov_rr(em, 1, RSI, RAX);
    em_mov_rr(em, 1, RDX, R13);
    em_call_sym(em, "memcpy");
    em_mov_rr(em, 1, RBX, R15);
    em_sub_ri(em, 1, RBX, 1); /* j = i-1 */
    int inner = new_label(em);
    int shift = new_label(em);
    int inner_done = new_label(em);
    bind_label(em, inner);
    em_test_rr(em, 1, RBX, RBX);
    em_js(em, inner_done);
    em_mov_rr(em, 1, RAX, RBX);
    em_imul_rr(em, 1, RAX, R13);
    em_add_rr(em, 1, RAX, R12);
    em_mov_mr(em, 1, RBP, -64, RAX);
    /* compare(elem, temp) */
    em_mov_rr(em, 1, RDI, RAX);
    em_mov_rm(em, 1, RSI, RBP, -48);
    em_call_reg(em, R14);
    em_test_rr(em, 0, RAX, RAX);
    em_jle(em, inner_done);
    bind_label(em, shift);
    /* memcpy(elem+size, elem, size) */
    em_mov_rm(em, 1, RAX, RBP, -64);
    em_mov_rr(em, 1, RDI, RAX);
    em_add_rr(em, 1, RDI, R13);
    em_mov_rr(em, 1, RSI, RAX);
    em_mov_rr(em, 1, RDX, R13);
    em_call_sym(em, "memcpy");
    em_sub_ri(em, 1, RBX, 1);
    em_jmp(em, inner);
    bind_label(em, inner_done);
    /* dst = base + (j+1)*size; memcpy(dst, temp, size) */
    em_mov_ri64(em, RAX, 1);
    em_add_rr(em, 1, RAX, RBX);
    em_imul_rr(em, 1, RAX, R13);
    em_add_rr(em, 1, RAX, R12);
    em_mov_rr(em, 1, RDI, RAX);
    em_mov_rm(em, 1, RSI, RBP, -48);
    em_mov_rr(em, 1, RDX, R13);
    em_call_sym(em, "memcpy");
    em_add_ri(em, 1, R15, 1);
    em_jmp(em, outer);
    bind_label(em, outer_done);
    em_mov_rm(em, 1, RDI, RBP, -48);
    em_call_sym(em, "free");
    em_add_ri(em, 1, RSP, 40);
    em_pop(em, R15);
    em_pop(em, R14);
    em_pop(em, R13);
    em_pop(em, R12);
    em_pop(em, RBX);
    em_pop(em, RBP);
    em_ret(em);
}

static void add_data(em_t *em, const char *name, const char *s, size_t len)
{
    int idx = declare_sym(em, name, true);
    em->syms[idx].offset = (uint32_t)em->len;
    for (size_t i = 0; i < len; i++) {
        e8(em, (uint8_t)s[i]);
    }
    e8(em, 0);
}

/* 中文：生成 strtol/strtoul 系列整数解析函数（64 位 long，支持 2..36 进制、endptr、溢出 ERANGE）。 */
/* English: emit the strtol/strtoul family of integer parsers (64-bit long, bases 2..36, endptr, ERANGE on overflow). */
static void emit_strtox(em_t *em, const char *name, bool is_signed)
{
    int sym = declare_sym(em, name, false);
    em_begin(em, sym, 128);
    /* 局部槽：-8 nptr, -16 endptr, -24 base, -32 neg, -40 overflow, -48 acc,
     * -56 cutoff, -64 cutlim, -72 digits_start, -80 cur, -88 digit, -96 initial */
    em_mov_mr(em, 1, RBP, -8, RDI);
    em_mov_mr(em, 1, RBP, -16, RSI);
    em_mov_rr(em, 0, RAX, RDX);
    em_mov_mr(em, 1, RBP, -24, RAX);
    em_mov_mr(em, 1, RBP, -96, RDI);

    /* base == 0 时按 C 规则推导：0x 前缀为 16，前导 0 为 8，否则 10。 */
    int base_zero_skip = new_label(em);
    em_cmp_ri(em, 1, RAX, 0);
    em_jnz(em, base_zero_skip);
    em_movzx_r32_m8(em, RCX, RDI, 0);
    em_cmp_ri(em, 0, RCX, 48);
    int bz_not0 = new_label(em);
    int bz_oct2 = new_label(em);
    em_jnz(em, bz_not0);
    em_movzx_r32_m8(em, RCX, RDI, 1);
    em_cmp_ri(em, 0, RCX, 120); /* 'x' */
    int bz_chkX = new_label(em);
    int bz_oct = new_label(em);
    em_jz(em, bz_chkX);
    em_cmp_ri(em, 0, RCX, 88);  /* 'X' */
    em_jnz(em, bz_oct);
    bind_label(em, bz_chkX);
    /* 检查 0x 后是否至少有一个十六进制数字；否则按前导 0（八进制）处理。 */
    em_movzx_r32_m8(em, RCX, RDI, 2);
    em_mov_rr(em, 0, RDX, RCX);
    em_sub_ri(em, 0, RDX, 48);
    int hx_ok = new_label(em);
    em_cmp_ri(em, 0, RDX, 9);
    em_jbe(em, hx_ok);
    /* 大小写十六进制字母 */
    em_mov_rr(em, 0, RDX, RCX);
    em_or_ri(em, 0, RDX, 32);
    em_sub_ri(em, 0, RDX, 97);
    em_cmp_ri(em, 0, RDX, 5);
    em_ja(em, bz_oct2);
    bind_label(em, hx_ok);
    em_mov_ri64(em, RCX, 16);
    em_mov_mr(em, 1, RBP, -24, RCX);
    em_add_ri(em, 1, RDI, 2);
    em_mov_mr(em, 1, RBP, -8, RDI);
    em_jmp(em, base_zero_skip);
    bind_label(em, bz_oct);
    bind_label(em, bz_oct2);
    em_mov_ri64(em, RCX, 8);
    em_mov_mr(em, 1, RBP, -24, RCX);
    em_jmp(em, base_zero_skip);
    bind_label(em, bz_not0);
    em_mov_ri64(em, RCX, 10);
    em_mov_mr(em, 1, RBP, -24, RCX);
    bind_label(em, base_zero_skip);

    /* base 合法性：2..36。 */
    em_mov_rm(em, 1, RCX, RBP, -24);
    int base_ok = new_label(em);
    em_cmp_ri(em, 1, RCX, 2);
    int base_bad = new_label(em);
    em_jl(em, base_bad);
    em_cmp_ri(em, 1, RCX, 36);
    em_jle(em, base_ok);
    bind_label(em, base_bad);
    em_call_sym(em, "li_rt_globals");
    em_mov_ri32(em, RCX, 22);
    em_mov_mr(em, 0, RAX, 0, RCX);
    em_mov_rm(em, 1, RAX, RBP, -16);
    em_test_rr(em, 1, RAX, RAX);
    int bad_no_end = new_label(em);
    em_jz(em, bad_no_end);
    em_mov_rm(em, 1, RCX, RBP, -8);
    em_mov_mr(em, 1, RAX, 0, RCX);
    bind_label(em, bad_no_end);
    em_mov_ri64(em, RAX, 0);
    em_end(em);
    bind_label(em, base_ok);

    /* 跳过前导空白。 */
    em_mov_rm(em, 1, RCX, RBP, -8);
    int skip = new_label(em);
    int skip_done = new_label(em);
    bind_label(em, skip);
    em_movzx_r32_m8(em, RAX, RCX, 0);
    em_cmp_ri(em, 0, RAX, 32);
    int skip_adv = new_label(em);
    em_jz(em, skip_adv);
    em_cmp_ri(em, 0, RAX, 9);
    em_jl(em, skip_done);
    em_cmp_ri(em, 0, RAX, 13);
    em_jg(em, skip_done);
    bind_label(em, skip_adv);
    em_add_ri(em, 1, RCX, 1);
    em_jmp(em, skip);
    bind_label(em, skip_done);
    em_mov_mr(em, 1, RBP, -80, RCX);

    /* 符号位。 */
    em_mov_ri64(em, R8, 0);
    em_mov_mr(em, 1, RBP, -32, R8);
    em_movzx_r32_m8(em, RAX, RCX, 0);
    em_cmp_ri(em, 0, RAX, 45); /* '-' */
    int sign_plus = new_label(em);
    int sign_done = new_label(em);
    em_jnz(em, sign_plus);
    em_mov_ri64(em, R8, 1);
    em_mov_mr(em, 1, RBP, -32, R8);
    em_add_ri(em, 1, RCX, 1);
    em_jmp(em, sign_done);
    bind_label(em, sign_plus);
    em_cmp_ri(em, 0, RAX, 43); /* '+' */
    em_jnz(em, sign_done);
    em_add_ri(em, 1, RCX, 1);
    bind_label(em, sign_done);
    em_mov_mr(em, 1, RBP, -72, RCX);
    em_mov_mr(em, 1, RBP, -80, RCX);

    /* cutoff = UINT64_MAX / base, cutlim = UINT64_MAX % base。 */
    em_mov_ri64(em, RAX, (uint64_t)-1);
    em_mov_ri32(em, RDX, 0);
    em_mov_rm(em, 1, RCX, RBP, -24);
    em_div_r(em, 1, RCX);
    em_mov_mr(em, 1, RBP, -56, RAX);
    em_mov_mr(em, 1, RBP, -64, RDX);

    em_mov_ri64(em, RAX, 0);
    em_mov_mr(em, 1, RBP, -48, RAX);
    em_mov_ri64(em, RAX, 0);
    em_mov_mr(em, 1, RBP, -40, RAX);

    /* 数字循环。 */
    int dloop = new_label(em);
    int ddone = new_label(em);
    bind_label(em, dloop);
    em_mov_rm(em, 1, RCX, RBP, -80);
    em_movzx_r32_m8(em, RAX, RCX, 0);
    /* digit = -1 默认；'0'..'9'、'a'..'z'、'A'..'Z' */
    em_mov_ri64(em, R8, (uint64_t)-1);
    int got_digit = new_label(em);
    em_mov_rr(em, 0, RDX, RAX);
    em_sub_ri(em, 0, RDX, 48);
    int chk_alpha = new_label(em);
    em_cmp_ri(em, 0, RDX, 9);
    em_ja(em, chk_alpha);
    em_mov_rr(em, 0, R8, RDX);
    em_jmp(em, got_digit);
    bind_label(em, chk_alpha);
    em_mov_rr(em, 0, RDX, RAX);
    em_or_ri(em, 0, RDX, 32);
    em_mov_rr(em, 0, R9, RDX);
    em_sub_ri(em, 0, R9, 97);
    int chk_upper = new_label(em);
    em_cmp_ri(em, 0, R9, 0);
    em_jl(em, chk_upper);
    em_cmp_ri(em, 0, R9, 25);
    em_jg(em, chk_upper);
    em_mov_rr(em, 0, R8, R9);
    em_add_ri(em, 0, R8, 10);
    em_jmp(em, got_digit);
    bind_label(em, chk_upper);
    em_mov_rr(em, 0, RDX, RAX);
    int gd_done = new_label(em);
    em_cmp_ri(em, 0, RDX, 65);
    em_jl(em, ddone);
    em_cmp_ri(em, 0, RDX, 90);
    em_jg(em, ddone);
    em_sub_ri(em, 0, RDX, 65);
    em_mov_rr(em, 0, R8, RDX);
    em_add_ri(em, 0, R8, 10);
    bind_label(em, got_digit);
    em_mov_rm(em, 1, R9, RBP, -24);
    em_cmp_rr(em, 1, R8, R9);
    em_jae(em, ddone);
    em_mov_mr(em, 1, RBP, -88, R8);
    /* 已溢出则仅消耗剩余数字。 */
    em_mov_rm(em, 1, RAX, RBP, -40);
    int acc_ok = new_label(em);
    em_test_rr(em, 1, RAX, RAX);
    em_jnz(em, acc_ok);
    em_mov_rm(em, 1, RAX, RBP, -48);
    em_mov_rm(em, 1, RCX, RBP, -56);
    em_cmp_rr(em, 1, RAX, RCX);
    int do_mul = new_label(em);
    em_jb(em, do_mul);
    int check_eq = new_label(em);
    em_ja(em, check_eq);
    int mark_ovf = new_label(em);
    em_jmp(em, check_eq);
    bind_label(em, do_mul);
    em_imul_rr(em, 1, RAX, R9);
    em_mov_rm(em, 1, RCX, RBP, -88);
    em_add_rr(em, 1, RAX, RCX);
    em_mov_mr(em, 1, RBP, -48, RAX);
    em_jmp(em, acc_ok);
    bind_label(em, check_eq);
    em_cmp_rr(em, 1, RAX, RCX);
    em_jnz(em, mark_ovf);
    em_mov_rm(em, 1, RDX, RBP, -64);
    em_mov_rm(em, 1, R8, RBP, -88);
    em_cmp_rr(em, 1, R8, RDX);
    em_jbe(em, do_mul);
    bind_label(em, mark_ovf);
    em_mov_ri64(em, RAX, 1);
    em_mov_mr(em, 1, RBP, -40, RAX);
    bind_label(em, acc_ok);
    em_mov_rm(em, 1, RCX, RBP, -80);
    em_add_ri(em, 1, RCX, 1);
    em_mov_mr(em, 1, RBP, -80, RCX);
    em_jmp(em, dloop);
    bind_label(em, gd_done);
    bind_label(em, ddone);

    /* endptr：未读入数字时回填 nptr（即初始 nptr）。 */
    em_mov_rm(em, 1, RAX, RBP, -16);
    em_test_rr(em, 1, RAX, RAX);
    int no_endp = new_label(em);
    em_jz(em, no_endp);
    em_mov_rm(em, 1, RCX, RBP, -80);
    em_mov_rm(em, 1, RDX, RBP, -72);
    int use_cur = new_label(em);
    em_cmp_rr(em, 1, RCX, RDX);
    em_jnz(em, use_cur);
    em_mov_rm(em, 1, RDX, RBP, -96);
    em_mov_mr(em, 1, RAX, 0, RDX);
    em_jmp(em, no_endp);
    bind_label(em, use_cur);
    em_mov_mr(em, 1, RAX, 0, RCX);
    bind_label(em, no_endp);

    /* 溢出处理。 */
    em_mov_rm(em, 1, RAX, RBP, -40);
    int no_ovf = new_label(em);
    em_test_rr(em, 1, RAX, RAX);
    em_jz(em, no_ovf);
    em_call_sym(em, "li_rt_globals");
    em_mov_ri32(em, RCX, 34);
    em_mov_mr(em, 0, RAX, 0, RCX);
    if (is_signed) {
        em_mov_rm(em, 1, RCX, RBP, -32);
        em_test_rr(em, 1, RCX, RCX);
        int ovf_pos = new_label(em);
        em_jz(em, ovf_pos);
        em_mov_ri64(em, RAX, 0x8000000000000000ULL);
        em_end(em);
        bind_label(em, ovf_pos);
        em_mov_ri64(em, RAX, 0x7FFFFFFFFFFFFFFFULL);
        em_end(em);
    } else {
        em_mov_ri64(em, RAX, (uint64_t)-1);
        em_end(em);
    }
    bind_label(em, no_ovf);

    em_mov_rm(em, 1, RAX, RBP, -48);
    if (is_signed) {
        em_mov_rm(em, 1, RCX, RBP, -32);
        em_test_rr(em, 1, RCX, RCX);
        int pos_sign = new_label(em);
        em_jz(em, pos_sign);
        /* 负号：绝对值 > 2^63 视为 ERANGE。 */
        em_mov_ri64(em, R9, 0x8000000000000000ULL);
        em_cmp_rr(em, 1, RAX, R9);
        int neg_ovf = new_label(em);
        em_ja(em, neg_ovf);
        em_neg_r(em, 1, RAX);
        em_end(em);
        bind_label(em, neg_ovf);
        em_call_sym(em, "li_rt_globals");
        em_mov_ri32(em, RCX, 34);
        em_mov_mr(em, 0, RAX, 0, RCX);
        em_mov_ri64(em, RAX, 0x8000000000000000ULL);
        em_end(em);
        bind_label(em, pos_sign);
        em_mov_ri64(em, R9, 0x7FFFFFFFFFFFFFFFULL);
        em_cmp_rr(em, 1, RAX, R9);
        int pos_ovf = new_label(em);
        em_ja(em, pos_ovf);
        em_end(em);
        bind_label(em, pos_ovf);
        em_call_sym(em, "li_rt_globals");
        em_mov_ri32(em, RCX, 34);
        em_mov_mr(em, 0, RAX, 0, RCX);
        em_mov_ri64(em, RAX, 0x7FFFFFFFFFFFFFFFULL);
        em_end(em);
    } else {
        em_mov_rm(em, 1, RCX, RBP, -32);
        em_test_rr(em, 1, RCX, RCX);
        int u_pos = new_label(em);
        em_jz(em, u_pos);
        em_neg_r(em, 1, RAX);
        em_end(em);
        bind_label(em, u_pos);
        em_end(em);
    }
}

static void emit_atol_like(em_t *em, const char *name)
{
    int sym = declare_sym(em, name, false);
    em_begin(em, sym, 0);
    em_mov_ri64(em, RSI, 0);
    em_mov_ri64(em, RDX, 10);
    em_call_sym(em, "strtol");
    em_end(em);
}

/* 中文：生成 bsearch：有符号 32 位比较器返回值的二分查找。 */
/* English: emit bsearch: binary search over a signed 32-bit comparator result. */
static void emit_bsearch(em_t *em)
{
    int sym = declare_sym(em, "bsearch", false);
    em_begin(em, sym, 96);
    int push_regs = 1;
    em_push(em, RBX);
    em_push(em, R12);
    em_push(em, R13);
    em_sub_ri(em, 1, RSP, 8);
    (void)push_regs;
    em_mov_rr(em, 1, RBX, RDI); /* key */
    em_mov_rr(em, 1, R12, RSI); /* base */
    em_mov_mr(em, 1, RBP, -56, RDX); /* nmemb (hi) */
    em_mov_rr(em, 1, R13, RCX); /* size */
    em_mov_mr(em, 1, RBP, -48, R8);  /* compar */
    em_mov_ri64(em, RAX, 0);
    em_mov_mr(em, 1, RBP, -64, RAX); /* lo */
    int loop = new_label(em);
    int not_found = new_label(em);
    int found = new_label(em);
    bind_label(em, loop);
    em_mov_rm(em, 1, RAX, RBP, -64);
    em_mov_rm(em, 1, RCX, RBP, -56);
    em_cmp_rr(em, 1, RAX, RCX);
    em_jae(em, not_found);
    em_mov_rr(em, 1, RDX, RCX);
    em_sub_rr(em, 1, RDX, RAX);
    em_shift_ri(em, 1, 5, RDX, 1); /* hi-lo >> 1 */
    em_add_rr(em, 1, RAX, RDX);    /* mid */
    em_mov_mr(em, 1, RBP, -72, RAX);
    em_imul_rr(em, 1, RAX, R13);
    em_add_rr(em, 1, RAX, R12);
    em_mov_mr(em, 1, RBP, -80, RAX); /* elem */
    em_mov_rr(em, 1, RDI, RBX);
    em_mov_rr(em, 1, RSI, RAX);
    em_mov_rm(em, 1, RCX, RBP, -48);
    em_call_reg(em, RCX);
    em_movsxd(em, RAX, RAX);
    em_test_rr(em, 0, RAX, RAX);
    int go_left = new_label(em);
    int go_right = new_label(em);
    em_js(em, go_left);
    em_jnz(em, go_right);
    em_mov_rm(em, 1, RAX, RBP, -80);
    em_jmp(em, found);
    bind_label(em, go_left);
    em_mov_rm(em, 1, RAX, RBP, -72);
    em_mov_mr(em, 1, RBP, -56, RAX);
    em_jmp(em, loop);
    bind_label(em, go_right);
    em_mov_rm(em, 1, RAX, RBP, -72);
    em_add_ri(em, 1, RAX, 1);
    em_mov_mr(em, 1, RBP, -64, RAX);
    em_jmp(em, loop);
    bind_label(em, not_found);
    em_mov_ri64(em, RAX, 0);
    bind_label(em, found);
    em_add_ri(em, 1, RSP, 8);
    em_pop(em, R13);
    em_pop(em, R12);
    em_pop(em, RBX);
    em_end(em);
}

static void emit_strnlen(em_t *em)
{
    int sym = declare_sym(em, "strnlen", false);
    em_begin(em, sym, 0);
    em_mov_ri64(em, RAX, 0);
    int loop = new_label(em);
    int done = new_label(em);
    bind_label(em, loop);
    em_cmp_rr(em, 1, RAX, RSI);
    em_jae(em, done);
    em_movzx_r32_m8(em, RCX, RDI, 0);
    em_test_rr(em, 0, RCX, RCX);
    em_jz(em, done);
    em_add_ri(em, 1, RDI, 1);
    em_add_ri(em, 1, RAX, 1);
    em_jmp(em, loop);
    bind_label(em, done);
    em_end(em);
}

static void emit_abort(em_t *em)
{
    int sym = declare_sym(em, "abort", false);
    em_begin(em, sym, 0);
    em_mov_ri32(em, RDI, 134);
    em_mov_ri32(em, RAX, 231);
    em_syscall(em);
    e8(em, 0x0F);
    e8(em, 0x0B);
    em_end(em);
}

/* 中文：生成 C/POSIX 测试钩子函数（返回 0 通过，非零失败点编号）。 */
/* English: emit C/POSIX test hook functions (return 0 on pass, nonzero failure-point id). */
static void emit_selftests(em_t *em)
{
    /* li_c_test_core */
    int sym = declare_sym(em, "li_c_test_core", false);
    em_begin(em, sym, 0);
    em_mov_ri32(em, RDI, (uint32_t)-5);
    em_call_sym(em, "abs");
    em_cmp_ri(em, 0, RAX, 5);
    int c1 = new_label(em);
    int c1ok = new_label(em);
    em_jz(em, c1ok);
    em_mov_ri32(em, RAX, 1);
    em_jmp(em, c1);
    bind_label(em, c1ok);
    em_lea_sym(em, RDI, "_li_c_num");
    em_call_sym(em, "atoi");
    em_cmp_ri(em, 0, RAX, 123);
    int c2ok = new_label(em);
    em_jz(em, c2ok);
    em_mov_ri32(em, RAX, 2);
    em_jmp(em, c1);
    bind_label(em, c2ok);
    em_mov_ri32(em, RDI, 7);
    em_call_sym(em, "srand");
    em_call_sym(em, "rand");
    em_test_rr(em, 0, RAX, RAX);
    int c3ok = new_label(em);
    em_jns(em, c3ok);
    em_mov_ri32(em, RAX, 3);
    em_jmp(em, c1);
    bind_label(em, c3ok);
    em_call_sym(em, "getpid");
    em_cmp_ri(em, 1, RAX, 0);
    int c4ok = new_label(em);
    em_jg(em, c4ok);
    em_mov_ri32(em, RAX, 4);
    em_jmp(em, c1);
    bind_label(em, c4ok);
    em_call_sym(em, "getpagesize");
    em_cmp_ri(em, 0, RAX, 4096);
    int c5ok = new_label(em);
    em_jz(em, c5ok);
    em_mov_ri32(em, RAX, 5);
    em_jmp(em, c1);
    bind_label(em, c5ok);
    em_call_sym(em, "__errno_location");
    em_test_rr(em, 1, RAX, RAX);
    int c6ok = new_label(em);
    em_jnz(em, c6ok);
    em_mov_ri32(em, RAX, 6);
    em_jmp(em, c1);
    bind_label(em, c6ok);
    em_mov_ri32(em, RAX, 0);
    bind_label(em, c1);
    em_end(em);

    /* li_c_test_strings */
    sym = declare_sym(em, "li_c_test_strings", false);
    em_begin(em, sym, 96);
    int fail = new_label(em);
    int ok_end = new_label(em);
    /* strlen("hello")==5 */
    em_lea_sym(em, RDI, "_li_c_hello");
    em_call_sym(em, "strlen");
    em_cmp_ri(em, 1, RAX, 5);
    int t1 = new_label(em);
    em_jz(em, t1);
    em_mov_ri32(em, RAX, 11);
    em_jmp(em, fail);
    bind_label(em, t1);
    /* strcmp */
    em_lea_sym(em, RDI, "_li_c_abc");
    em_lea_sym(em, RSI, "_li_c_abc");
    em_call_sym(em, "strcmp");
    int t2 = new_label(em);
    em_test_rr(em, 0, RAX, RAX);
    em_jz(em, t2);
    em_mov_ri32(em, RAX, 12);
    em_jmp(em, fail);
    bind_label(em, t2);
    em_lea_sym(em, RDI, "_li_c_abc");
    em_lea_sym(em, RSI, "_li_c_abd");
    em_call_sym(em, "strcmp");
    int t3 = new_label(em);
    em_test_rr(em, 0, RAX, RAX);
    em_js(em, t3);
    em_mov_ri32(em, RAX, 13);
    em_jmp(em, fail);
    bind_label(em, t3);
    /* strcpy + strcat into local buffer */
    em_lea(em, RDI, RBP, -64);
    em_lea_sym(em, RSI, "_li_c_hello");
    em_call_sym(em, "strcpy");
    em_lea(em, RDI, RBP, -64);
    em_lea_sym(em, RSI, "_li_c_world");
    em_call_sym(em, "strcat");
    em_lea(em, RDI, RBP, -64);
    em_lea_sym(em, RSI, "_li_c_helloworld");
    em_call_sym(em, "strcmp");
    int t4 = new_label(em);
    em_test_rr(em, 0, RAX, RAX);
    em_jz(em, t4);
    em_mov_ri32(em, RAX, 14);
    em_jmp(em, fail);
    bind_label(em, t4);
    /* strchr */
    em_lea_sym(em, RDI, "_li_c_hello");
    em_mov_ri32(em, RSI, 108);
    em_call_sym(em, "strchr");
    em_test_rr(em, 1, RAX, RAX);
    int t5 = new_label(em);
    em_jnz(em, t5);
    em_mov_ri32(em, RAX, 15);
    em_jmp(em, fail);
    bind_label(em, t5);
    /* strstr */
    em_lea_sym(em, RDI, "_li_c_hello");
    em_lea_sym(em, RSI, "_li_c_llo");
    em_call_sym(em, "strstr");
    em_test_rr(em, 1, RAX, RAX);
    int t6 = new_label(em);
    em_jnz(em, t6);
    em_mov_ri32(em, RAX, 16);
    em_jmp(em, fail);
    bind_label(em, t6);
    em_mov_rr(em, 1, RDI, RAX);
    em_lea_sym(em, RSI, "_li_c_llo");
    em_call_sym(em, "strcmp");
    int t6b = new_label(em);
    em_test_rr(em, 0, RAX, RAX);
    em_jz(em, t6b);
    em_mov_ri32(em, RAX, 16);
    em_jmp(em, fail);
    bind_label(em, t6b);
    /* strdup */
    em_lea_sym(em, RDI, "_li_c_hello");
    em_call_sym(em, "strdup");
    em_test_rr(em, 1, RAX, RAX);
    int t7 = new_label(em);
    em_jnz(em, t7);
    em_mov_ri32(em, RAX, 17);
    em_jmp(em, fail);
    bind_label(em, t7);
    em_mov_mr(em, 1, RBP, -8, RAX);
    em_mov_rr(em, 1, RDI, RAX);
    em_lea_sym(em, RSI, "_li_c_hello");
    em_call_sym(em, "strcmp");
    em_mov_mr(em, 0, RBP, -16, RAX);
    em_mov_rm(em, 1, RDI, RBP, -8);
    em_call_sym(em, "free");
    em_mov_rm(em, 0, RAX, RBP, -16);
    int t8 = new_label(em);
    em_test_rr(em, 0, RAX, RAX);
    em_jz(em, t8);
    em_mov_ri32(em, RAX, 18);
    em_jmp(em, fail);
    bind_label(em, t8);
    em_mov_ri32(em, RAX, 0);
    em_jmp(em, ok_end);
    bind_label(em, fail);
    bind_label(em, ok_end);
    em_end(em);

    /* li_c_test_mem */
    sym = declare_sym(em, "li_c_test_mem", false);
    em_begin(em, sym, 96);
    fail = new_label(em);
    ok_end = new_label(em);
    em_lea(em, RDI, RBP, -64);
    em_mov_ri32(em, RSI, 65);
    em_mov_ri32(em, RDX, 8);
    em_call_sym(em, "memset");
    em_movzx_r32_m8(em, RAX, RBP, -64);
    em_cmp_ri(em, 0, RAX, 65);
    int m1 = new_label(em);
    em_jz(em, m1);
    em_mov_ri32(em, RAX, 21);
    em_jmp(em, fail);
    bind_label(em, m1);
    em_lea(em, RDI, RBP, -80);
    em_lea(em, RSI, RBP, -64);
    em_mov_ri32(em, RDX, 8);
    em_call_sym(em, "memcpy");
    em_lea(em, RDI, RBP, -64);
    em_lea(em, RSI, RBP, -80);
    em_mov_ri32(em, RDX, 8);
    em_call_sym(em, "memcmp");
    int m2 = new_label(em);
    em_test_rr(em, 0, RAX, RAX);
    em_jz(em, m2);
    em_mov_ri32(em, RAX, 22);
    em_jmp(em, fail);
    bind_label(em, m2);
    /* overlapping memmove: bytes 0..7 = A, shift to 2..9 */
    em_lea(em, RDI, RBP, -62); /* buf+2 */
    em_lea(em, RSI, RBP, -64);
    em_mov_ri32(em, RDX, 8);
    em_call_sym(em, "memmove");
    em_movzx_r32_m8(em, RAX, RBP, -62);
    em_cmp_ri(em, 0, RAX, 65);
    int m3 = new_label(em);
    em_jz(em, m3);
    em_mov_ri32(em, RAX, 23);
    em_jmp(em, fail);
    bind_label(em, m3);
    em_lea(em, RDI, RBP, -64);
    em_mov_ri32(em, RSI, 65);
    em_mov_ri32(em, RDX, 8);
    em_call_sym(em, "memchr");
    em_test_rr(em, 1, RAX, RAX);
    int m4 = new_label(em);
    em_jnz(em, m4);
    em_mov_ri32(em, RAX, 24);
    em_jmp(em, fail);
    bind_label(em, m4);
    em_mov_ri32(em, RAX, 0);
    em_jmp(em, ok_end);
    bind_label(em, fail);
    bind_label(em, ok_end);
    em_end(em);

    /* li_c_test_alloc */
    sym = declare_sym(em, "li_c_test_alloc", false);
    em_begin(em, sym, 64);
    fail = new_label(em);
    ok_end = new_label(em);
    em_mov_ri64(em, RDI, 64);
    em_call_sym(em, "malloc");
    em_test_rr(em, 1, RAX, RAX);
    int a1 = new_label(em);
    em_jnz(em, a1);
    em_mov_ri32(em, RAX, 31);
    em_jmp(em, fail);
    bind_label(em, a1);
    em_mov_mr(em, 1, RBP, -8, RAX);
    em_mov_rr(em, 1, RDI, RAX);
    em_mov_ri32(em, RSI, 66);
    em_mov_ri32(em, RDX, 16);
    em_call_sym(em, "memset");
    em_mov_ri64(em, RDI, 2);
    em_mov_ri64(em, RSI, 16);
    em_call_sym(em, "calloc");
    em_test_rr(em, 1, RAX, RAX);
    int a2 = new_label(em);
    em_jnz(em, a2);
    em_mov_ri32(em, RAX, 32);
    em_jmp(em, fail);
    bind_label(em, a2);
    em_mov_mr(em, 1, RBP, -16, RAX);
    em_movzx_r32_m8(em, RAX, RAX, 0);
    int a3 = new_label(em);
    em_test_rr(em, 0, RAX, RAX);
    em_jz(em, a3);
    em_mov_ri32(em, RAX, 33);
    em_jmp(em, fail);
    bind_label(em, a3);
    em_mov_rm(em, 1, RDI, RBP, -8);
    em_mov_ri64(em, RSI, 128);
    em_call_sym(em, "realloc");
    em_test_rr(em, 1, RAX, RAX);
    int a4 = new_label(em);
    em_jnz(em, a4);
    em_mov_ri32(em, RAX, 34);
    em_jmp(em, fail);
    bind_label(em, a4);
    em_mov_mr(em, 1, RBP, -24, RAX);
    em_movzx_r32_m8(em, RAX, RAX, 0);
    em_cmp_ri(em, 0, RAX, 66);
    int a5 = new_label(em);
    em_jz(em, a5);
    em_mov_ri32(em, RAX, 35);
    em_jmp(em, fail);
    bind_label(em, a5);
    em_mov_rm(em, 1, RDI, RBP, -16);
    em_call_sym(em, "free");
    em_mov_rm(em, 1, RDI, RBP, -24);
    em_call_sym(em, "free");
    em_mov_ri32(em, RAX, 0);
    em_jmp(em, ok_end);
    bind_label(em, fail);
    bind_label(em, ok_end);
    em_end(em);

    /* li_c_test_printf */
    sym = declare_sym(em, "li_c_test_printf", false);
    em_begin(em, sym, 160);
    fail = new_label(em);
    ok_end = new_label(em);
    em_lea(em, RDI, RBP, -128);
    em_mov_ri64(em, RSI, 64);
    em_lea_sym(em, RDX, "_li_c_fmt1");
    em_mov_ri32(em, RCX, (uint32_t)-123);
    em_lea_sym(em, R8, "_li_c_ok");
    em_mov_ri32(em, R9, 255);
    /* 第 5 个变参 'Z' 入栈：先 sub rsp,16 再写 [rsp] */
    em_sub_ri(em, 1, RSP, 16);
    em_mov_ri32(em, RAX, 90);
    em_mov_mr(em, 1, RSP, 0, RAX);
    em_call_sym(em, "snprintf");
    em_add_ri(em, 1, RSP, 16);
    em_lea(em, RDI, RBP, -128);
    em_lea_sym(em, RSI, "_li_c_exp1");
    em_call_sym(em, "strcmp");
    int p1 = new_label(em);
    em_test_rr(em, 0, RAX, RAX);
    em_jz(em, p1);
    em_mov_ri32(em, RAX, 41);
    em_jmp(em, fail);
    bind_label(em, p1);
    /* width zero pad: "%05d" of 42 */
    em_lea(em, RDI, RBP, -128);
    em_mov_ri64(em, RSI, 64);
    em_lea_sym(em, RDX, "_li_c_fmt2");
    em_mov_ri32(em, RCX, 42);
    em_call_sym(em, "snprintf");
    em_lea(em, RDI, RBP, -128);
    em_lea_sym(em, RSI, "_li_c_exp2");
    em_call_sym(em, "strcmp");
    int p2 = new_label(em);
    em_test_rr(em, 0, RAX, RAX);
    em_jz(em, p2);
    em_mov_ri32(em, RAX, 42);
    em_jmp(em, fail);
    bind_label(em, p2);
    em_mov_ri32(em, RAX, 0);
    em_jmp(em, ok_end);
    bind_label(em, fail);
    bind_label(em, ok_end);
    em_end(em);

    /* li_c_test_posix */
    sym = declare_sym(em, "li_c_test_posix", false);
    em_begin(em, sym, 128);
    fail = new_label(em);
    ok_end = new_label(em);
    /* open(path, O_CREAT|O_WRONLY|O_TRUNC=0x241, 0644) */
    em_lea_sym(em, RDI, "_li_c_tmpfile");
    em_mov_ri32(em, RSI, 0x241);
    em_mov_ri32(em, RDX, 420);
    em_call_sym(em, "open");
    em_cmp_ri(em, 0, RAX, 0);
    int f1 = new_label(em);
    em_jge(em, f1);
    em_mov_ri32(em, RAX, 51);
    em_jmp(em, fail);
    bind_label(em, f1);
    em_mov_mr(em, 0, RBP, -8, RAX); /* fd */
    em_mov_rr(em, 0, RDI, RAX);
    em_lea_sym(em, RSI, "_li_c_hello");
    em_mov_ri64(em, RDX, 5);
    em_call_sym(em, "write");
    em_cmp_ri(em, 1, RAX, 5);
    int f2 = new_label(em);
    em_jz(em, f2);
    em_mov_ri32(em, RAX, 52);
    em_jmp(em, fail);
    bind_label(em, f2);
    em_mov_rm(em, 0, RDI, RBP, -8);
    em_call_sym(em, "close");
    /* open read */
    em_lea_sym(em, RDI, "_li_c_tmpfile");
    em_mov_ri32(em, RSI, 0);
    em_call_sym(em, "open");
    em_cmp_ri(em, 0, RAX, 0);
    int f3 = new_label(em);
    em_jge(em, f3);
    em_mov_ri32(em, RAX, 53);
    em_jmp(em, fail);
    bind_label(em, f3);
    em_mov_mr(em, 0, RBP, -16, RAX);
    em_mov_rr(em, 0, RDI, RAX);
    em_lea(em, RSI, RBP, -80);
    em_mov_ri64(em, RDX, 5);
    em_call_sym(em, "read");
    em_cmp_ri(em, 1, RAX, 5);
    int f4 = new_label(em);
    em_jz(em, f4);
    em_mov_ri32(em, RAX, 54);
    em_jmp(em, fail);
    bind_label(em, f4);
    em_mov_rm(em, 0, RDI, RBP, -16);
    em_call_sym(em, "close");
    em_lea(em, RDI, RBP, -80);
    em_mov_ri32(em, RSI, 0);
    em_mov_m8_r8(em, RBP, -75, RSI);
    em_lea_sym(em, RSI, "_li_c_hello");
    em_call_sym(em, "strcmp");
    int f5 = new_label(em);
    em_test_rr(em, 0, RAX, RAX);
    em_jz(em, f5);
    em_mov_ri32(em, RAX, 55);
    em_jmp(em, fail);
    bind_label(em, f5);
    /* unlink */
    em_lea_sym(em, RDI, "_li_c_tmpfile");
    em_call_sym(em, "unlink");
    int f6 = new_label(em);
    em_test_rr(em, 0, RAX, RAX);
    em_jz(em, f6);
    em_mov_ri32(em, RAX, 56);
    em_jmp(em, fail);
    bind_label(em, f6);
    /* errno: open missing file -> -1 and errno 2 */
    em_lea_sym(em, RDI, "_li_c_missing");
    em_mov_ri32(em, RSI, 0);
    em_call_sym(em, "open");
    em_cmp_ri(em, 0, RAX, (uint32_t)-1);
    int f7 = new_label(em);
    em_jz(em, f7);
    em_mov_ri32(em, RAX, 57);
    em_jmp(em, fail);
    bind_label(em, f7);
    em_call_sym(em, "__errno_location");
    em_mov_rm(em, 0, RAX, RAX, 0);
    em_cmp_ri(em, 0, RAX, 2);
    int f8 = new_label(em);
    em_jz(em, f8);
    em_mov_ri32(em, RAX, 58);
    em_jmp(em, fail);
    bind_label(em, f8);
    em_mov_ri32(em, RAX, 0);
    em_jmp(em, ok_end);
    bind_label(em, fail);
    bind_label(em, ok_end);
    em_end(em);

    /* li_c_test_qsort */
    sym = declare_sym(em, "li_c_test_qsort", false);
    em_begin(em, sym, 64);
    fail = new_label(em);
    ok_end = new_label(em);
    em_lea(em, RDI, RBP, -64);
    em_lea_sym(em, RSI, "_li_c_qdata");
    for (int k = 0; k < 5; k++) {
        em_mov_rm(em, 0, RAX, RSI, k * 4);
        em_mov_mr(em, 0, RDI, k * 4, RAX);
    }
    em_lea(em, RDI, RBP, -64);
    em_mov_ri64(em, RSI, 5);
    em_mov_ri64(em, RDX, 4);
    em_lea_sym(em, RCX, "li_rt_cmp_int");
    em_call_sym(em, "qsort");
    for (int k = 1; k < 5; k++) {
        em_mov_rm(em, 0, RAX, RBP, -64 + (k - 1) * 4);
        em_mov_rm(em, 0, RCX, RBP, -64 + k * 4);
        em_cmp_rr(em, 0, RAX, RCX);
        int qok = new_label(em);
        em_jle(em, qok);
        em_mov_ri32(em, RAX, 61);
        em_jmp(em, fail);
        bind_label(em, qok);
    }
    em_mov_ri32(em, RAX, 0);
    em_jmp(em, ok_end);
    bind_label(em, fail);
    bind_label(em, ok_end);
    em_end(em);

    /* li_c_test_more：strtol 系列、bsearch、strnlen 与扩展 POSIX 接口。 */
    sym = declare_sym(em, "li_c_test_more", false);
    em_begin(em, sym, 160);
    fail = new_label(em);
    ok_end = new_label(em);
    /* 1. strtol("  -123x", &end, 10) == -123 且 end 指向 'x' */
    em_lea_sym(em, RDI, "_li_c_neg");
    em_lea(em, RSI, RBP, -8);
    em_mov_ri64(em, RDX, 10);
    em_call_sym(em, "strtol");
    em_cmp_ri(em, 1, RAX, (int32_t)-123);
    int mm1 = new_label(em);
    em_jz(em, mm1);
    em_mov_ri32(em, RAX, 101);
    em_jmp(em, fail);
    bind_label(em, mm1);
    em_mov_rm(em, 1, RAX, RBP, -8);
    em_movzx_r32_m8(em, RAX, RAX, 0);
    em_cmp_ri(em, 0, RAX, 120);
    int mm1b = new_label(em);
    em_jz(em, mm1b);
    em_mov_ri32(em, RAX, 102);
    em_jmp(em, fail);
    bind_label(em, mm1b);
    /* 2. 进制自动推导：0xff -> 255，0755 -> 493 */
    em_lea_sym(em, RDI, "_li_c_hex");
    em_mov_ri64(em, RSI, 0);
    em_mov_ri64(em, RDX, 0);
    em_call_sym(em, "strtol");
    em_cmp_ri(em, 1, RAX, 255);
    int mm2 = new_label(em);
    em_jz(em, mm2);
    em_mov_ri32(em, RAX, 103);
    em_jmp(em, fail);
    bind_label(em, mm2);
    em_lea_sym(em, RDI, "_li_c_oct");
    em_mov_ri64(em, RSI, 0);
    em_mov_ri64(em, RDX, 0);
    em_call_sym(em, "strtol");
    em_cmp_ri(em, 1, RAX, 493);
    int mm3 = new_label(em);
    em_jz(em, mm3);
    em_mov_ri32(em, RAX, 104);
    em_jmp(em, fail);
    bind_label(em, mm3);
    /* 3. 36 进制与自定义基数 */
    em_lea_sym(em, RDI, "_li_c_b36");
    em_mov_ri64(em, RSI, 0);
    em_mov_ri64(em, RDX, 36);
    em_call_sym(em, "strtol");
    em_cmp_ri(em, 1, RAX, 1295);
    int mm4 = new_label(em);
    em_jz(em, mm4);
    em_mov_ri32(em, RAX, 105);
    em_jmp(em, fail);
    bind_label(em, mm4);
    /* 4. 溢出一律返回 INT64_MAX 并置 errno=ERANGE */
    em_lea_sym(em, RDI, "_li_c_big");
    em_mov_ri64(em, RSI, 0);
    em_mov_ri64(em, RDX, 10);
    em_call_sym(em, "strtol");
    em_mov_ri64(em, RCX, 0x7FFFFFFFFFFFFFFFULL);
    em_cmp_rr(em, 1, RAX, RCX);
    int mm5 = new_label(em);
    em_jz(em, mm5);
    em_mov_ri32(em, RAX, 106);
    em_jmp(em, fail);
    bind_label(em, mm5);
    em_call_sym(em, "__errno_location");
    em_mov_rm(em, 0, RAX, RAX, 0);
    em_cmp_ri(em, 0, RAX, 34);
    int mm5b = new_label(em);
    em_jz(em, mm5b);
    em_mov_ri32(em, RAX, 107);
    em_jmp(em, fail);
    bind_label(em, mm5b);
    /* atol / atoll */
    em_lea_sym(em, RDI, "_li_c_neg2");
    em_call_sym(em, "atol");
    em_cmp_ri(em, 1, RAX, (int32_t)-77);
    int mm6 = new_label(em);
    em_jz(em, mm6);
    em_mov_ri32(em, RAX, 108);
    em_jmp(em, fail);
    bind_label(em, mm6);
    em_lea_sym(em, RDI, "_li_c_neg2");
    em_call_sym(em, "atoll");
    em_cmp_ri(em, 1, RAX, (int32_t)-77);
    int mm6b = new_label(em);
    em_jz(em, mm6b);
    em_mov_ri32(em, RAX, 109);
    em_jmp(em, fail);
    bind_label(em, mm6b);
    /* 5. strnlen */
    em_lea_sym(em, RDI, "_li_c_hello");
    em_mov_ri64(em, RSI, 3);
    em_call_sym(em, "strnlen");
    em_cmp_ri(em, 1, RAX, 3);
    int mm7 = new_label(em);
    em_jz(em, mm7);
    em_mov_ri32(em, RAX, 110);
    em_jmp(em, fail);
    bind_label(em, mm7);
    em_lea_sym(em, RDI, "_li_c_hello");
    em_mov_ri64(em, RSI, 50);
    em_call_sym(em, "strnlen");
    em_cmp_ri(em, 1, RAX, 5);
    int mm8 = new_label(em);
    em_jz(em, mm8);
    em_mov_ri32(em, RAX, 111);
    em_jmp(em, fail);
    bind_label(em, mm8);
    /* 6. bsearch：5 元素升序表 {1,3,5,7,9} */
    em_lea(em, RDI, RBP, -48);
    em_mov_ri32(em, RAX, 1);
    em_mov_mr(em, 0, RDI, 0, RAX);
    em_mov_ri32(em, RAX, 3);
    em_mov_mr(em, 0, RDI, 4, RAX);
    em_mov_ri32(em, RAX, 5);
    em_mov_mr(em, 0, RDI, 8, RAX);
    em_mov_ri32(em, RAX, 7);
    em_mov_mr(em, 0, RDI, 12, RAX);
    em_mov_ri32(em, RAX, 9);
    em_mov_mr(em, 0, RDI, 16, RAX);
    em_mov_ri32(em, RDX, 7);
    em_mov_mr(em, 0, RBP, -56, RDX);
    em_lea(em, RDI, RBP, -56);
    em_lea(em, RSI, RBP, -48);
    em_mov_ri64(em, RDX, 5);
    em_mov_ri64(em, RCX, 4);
    em_lea_sym(em, R8, "li_rt_cmp_int");
    em_call_sym(em, "bsearch");
    em_test_rr(em, 1, RAX, RAX);
    int mm9 = new_label(em);
    em_jnz(em, mm9);
    em_mov_ri32(em, RAX, 112);
    em_jmp(em, fail);
    bind_label(em, mm9);
    em_mov_rm(em, 0, RCX, RAX, 0);
    em_cmp_ri(em, 0, RCX, 7);
    int mm9b = new_label(em);
    em_jz(em, mm9b);
    em_mov_ri32(em, RAX, 113);
    em_jmp(em, fail);
    bind_label(em, mm9b);
    em_mov_ri32(em, RAX, 4);
    em_mov_mr(em, 0, RBP, -56, RAX);
    em_lea(em, RDI, RBP, -56);
    em_lea(em, RSI, RBP, -48);
    em_mov_ri64(em, RDX, 5);
    em_mov_ri64(em, RCX, 4);
    em_lea_sym(em, R8, "li_rt_cmp_int");
    em_call_sym(em, "bsearch");
    em_test_rr(em, 1, RAX, RAX);
    int mm10 = new_label(em);
    em_jz(em, mm10);
    em_mov_ri32(em, RAX, 114);
    em_jmp(em, fail);
    bind_label(em, mm10);
    /* 7. POSIX：access/mkdir/rmdir/rename/fsync/ftruncate/getcwd */
    em_lea_sym(em, RDI, "_li_c_more_dir");
    em_mov_ri64(em, RSI, 0);
    em_call_sym(em, "access");
    em_test_rr(em, 0, RAX, RAX);
    int mm11 = new_label(em);
    em_jnz(em, mm11);
    em_mov_ri32(em, RAX, 115);
    em_jmp(em, fail);
    bind_label(em, mm11);
    em_lea_sym(em, RDI, "_li_c_more_dir");
    em_mov_ri64(em, RSI, 448); /* 0700 */
    em_call_sym(em, "mkdir");
    em_test_rr(em, 0, RAX, RAX);
    int mm12 = new_label(em);
    em_jz(em, mm12);
    em_mov_ri32(em, RAX, 116);
    em_jmp(em, fail);
    bind_label(em, mm12);
    em_lea_sym(em, RDI, "_li_c_more_dir");
    em_mov_ri64(em, RSI, 0);
    em_call_sym(em, "access");
    em_test_rr(em, 0, RAX, RAX);
    int mm13 = new_label(em);
    em_jz(em, mm13);
    em_mov_ri32(em, RAX, 117);
    em_jmp(em, fail);
    bind_label(em, mm13);
    em_lea_sym(em, RDI, "_li_c_more_dir");
    em_call_sym(em, "rmdir");
    em_test_rr(em, 0, RAX, RAX);
    int mm14 = new_label(em);
    em_jz(em, mm14);
    em_mov_ri32(em, RAX, 118);
    em_jmp(em, fail);
    bind_label(em, mm14);
    /* getcwd 返回非空且 errno 未置错 */
    em_lea(em, RDI, RBP, -144);
    em_mov_ri64(em, RSI, 64);
    em_call_sym(em, "getcwd");
    em_test_rr(em, 1, RAX, RAX);
    int mm15 = new_label(em);
    em_jnz(em, mm15);
    em_mov_ri32(em, RAX, 119);
    em_jmp(em, fail);
    bind_label(em, mm15);
    /* ftruncate/fsync/fstat via open+write */
    em_lea_sym(em, RDI, "_li_c_tmp2");
    em_mov_ri32(em, RSI, 0x241);
    em_mov_ri32(em, RDX, 420);
    em_call_sym(em, "open");
    em_cmp_ri(em, 0, RAX, 0);
    int mm16 = new_label(em);
    em_jge(em, mm16);
    em_mov_ri32(em, RAX, 120);
    em_jmp(em, fail);
    bind_label(em, mm16);
    em_mov_mr(em, 0, RBP, -64, RAX);
    em_mov_rr(em, 0, RDI, RAX);
    em_lea_sym(em, RSI, "_li_c_hello");
    em_mov_ri64(em, RDX, 5);
    em_call_sym(em, "write");
    em_mov_rm(em, 0, RDI, RBP, -64);
    em_mov_ri64(em, RSI, 0);
    em_call_sym(em, "ftruncate");
    em_test_rr(em, 0, RAX, RAX);
    int mm17 = new_label(em);
    em_jz(em, mm17);
    em_mov_ri32(em, RAX, 121);
    em_jmp(em, fail);
    bind_label(em, mm17);
    em_mov_rm(em, 0, RDI, RBP, -64);
    em_call_sym(em, "fsync");
    em_mov_rm(em, 0, RDI, RBP, -64);
    em_call_sym(em, "close");
    em_lea_sym(em, RDI, "_li_c_tmp2");
    em_call_sym(em, "unlink");
    em_mov_ri32(em, RAX, 0);
    em_jmp(em, ok_end);
    bind_label(em, fail);
    bind_label(em, ok_end);
    em_end(em);
}

bool li_x86_64_c_runtime_object(li_object *out)
{
    if (out == NULL) {
        return false;
    }
    li_object_init(out, LI_OBJ_ARCH_X86_64);
    em_t em;
    memset(&em, 0, sizeof(em));

    emit_globals(&em);
    emit_sysret(&em);
    emit_abs(&em, "abs", 32);
    emit_abs(&em, "labs", 64);
    emit_abs(&em, "llabs", 64);
    emit_rand(&em);
    emit_srand(&em);
    emit_errno_location(&em);
    emit_getpid_like(&em, "getpid", 39);
    emit_getpid_like(&em, "getppid", 110);
    emit_getpid_like(&em, "getuid", 102);
    emit_getpid_like(&em, "geteuid", 107);
    emit_getpid_like(&em, "getgid", 104);
    emit_getpid_like(&em, "getegid", 108);
    emit_write_read(&em, "write", 1);
    emit_write_read(&em, "read", 0);
    emit_syscall_wrapper(&em, "open", 2, true, 16);
    emit_close(&em);
    emit_syscall_wrapper(&em, "unlink", 87, true, 16);
    emit_syscall_wrapper(&em, "lseek", 8, false, 16);
    emit_syscall_wrapper(&em, "pipe", 22, true, 16);
    emit_syscall_wrapper(&em, "dup", 32, true, 16);
    emit_syscall_wrapper(&em, "fork", 57, true, 16);
    emit_getpagesize(&em);
    emit_putchar(&em);
    emit_puts(&em);
    emit_strlen(&em);
    emit_strcmp(&em);
    emit_strncmp(&em);
    emit_strcpy(&em);
    emit_strncpy(&em);
    emit_strcat(&em);
    emit_strncat(&em);
    emit_strchr(&em);
    emit_strrchr(&em);
    emit_strstr(&em);
    emit_memset(&em);
    emit_memcpy(&em);
    emit_memmove(&em);
    emit_memcmp(&em);
    emit_memchr(&em);
    emit_atoi(&em);
    emit_malloc_free(&em);
    emit_calloc_realloc(&em);
    emit_printf(&em);
    emit_snprintf(&em);
    emit_sprintf(&em);
    emit_format(&em);
    emit_syscall_generic(&em);
    emit_isatty(&em);
    emit_exit_like(&em, "exit");
    emit_exit_like(&em, "_exit");
    emit_qsort(&em);
    emit_strtox(&em, "strtol", true);
    emit_strtox(&em, "strtoll", true);
    emit_strtox(&em, "strtoul", false);
    emit_strtox(&em, "strtoull", false);
    emit_atol_like(&em, "atol");
    emit_atol_like(&em, "atoll");
    emit_bsearch(&em);
    emit_strnlen(&em);
    emit_abort(&em);
    emit_syscall_wrapper(&em, "access", 21, true, 0);
    emit_syscall_wrapper(&em, "dup2", 33, true, 0);
    emit_syscall_wrapper(&em, "fsync", 74, true, 0);
    emit_syscall_wrapper(&em, "ftruncate", 77, true, 0);
    emit_syscall_wrapper(&em, "getcwd", 79, false, 0);
    emit_syscall_wrapper(&em, "chdir", 80, true, 0);
    emit_syscall_wrapper(&em, "rename", 82, true, 0);
    emit_syscall_wrapper(&em, "mkdir", 83, true, 0);
    emit_syscall_wrapper(&em, "rmdir", 84, true, 0);
    emit_selftests(&em);

    /* 只读数据常量 */
    add_data(&em, "_li_c_hello", "hello", 5);
    add_data(&em, "_li_c_world", "world", 5);
    add_data(&em, "_li_c_helloworld", "helloworld", 10);
    add_data(&em, "_li_c_abc", "abc", 3);
    add_data(&em, "_li_c_abd", "abd", 3);
    add_data(&em, "_li_c_llo", "llo", 3);
    add_data(&em, "_li_c_num", "123", 3);
    add_data(&em, "_li_c_ok", "ok", 2);
    add_data(&em, "_li_c_fmt1", "%d %s %x %c", 11);
    add_data(&em, "_li_c_exp1", "-123 ok ff Z", 12);
    add_data(&em, "_li_c_fmt2", "%05d", 4);
    add_data(&em, "_li_c_exp2", "00042", 5);
    add_data(&em, "_li_c_tmpfile", "/tmp/li_c_selftest.tmp", 22);
    add_data(&em, "_li_c_missing", "/tmp/li_c_no_such_file", 22);
    add_data(&em, "_li_c_null", "(null)", 6);
    add_data(&em, "_li_c_neg", "  -123x", 7);
    add_data(&em, "_li_c_neg2", "-77", 3);
    add_data(&em, "_li_c_hex", "0xff", 4);
    add_data(&em, "_li_c_oct", "0755", 4);
    add_data(&em, "_li_c_b36", "zz", 2);
    add_data(&em, "_li_c_big", "99999999999999999999999", 23);
    add_data(&em, "_li_c_more_dir", "/tmp/li_c_more_dir", 17);
    add_data(&em, "_li_c_tmp2", "/tmp/li_c_selftest2.tmp", 23);
    {
        int idx = declare_sym(&em, "_li_c_qdata", true);
        em.syms[idx].offset = (uint32_t)em.len;
        static const uint32_t q[5] = {5, 1, 4, 2, 3};
        for (int k = 0; k < 5; k++) {
            e32(&em, q[k]);
        }
    }

    if (em.oom) {
        free(em.buf);
        li_object_free(out);
        return false;
    }
    if (!li_object_append_text(out, em.buf, em.len)) {
        free(em.buf);
        li_object_free(out);
        return false;
    }
    int *sym_idx = (int *)calloc(em.sym_count == 0 ? 1 : em.sym_count,
                                 sizeof(int));
    if (sym_idx == NULL) {
        free(em.buf);
        li_object_free(out);
        return false;
    }
    for (size_t i = 0; i < em.sym_count; i++) {
        sym_idx[i] = li_object_add_symbol(
            out, em.syms[i].name, strlen(em.syms[i].name),
            em.syms[i].local ? LI_OBJ_BIND_LOCAL : LI_OBJ_BIND_GLOBAL,
            LI_OBJ_SEC_TEXT, em.syms[i].offset);
        if (sym_idx[i] < 0) {
            free(sym_idx);
            free(em.buf);
            li_object_free(out);
            return false;
        }
    }
    for (size_t i = 0; i < em.rel_count; i++) {
        if (li_object_add_reloc(out, (uint32_t)em.rels[i].pos,
                                (uint32_t)sym_idx[em.rels[i].sym],
                                LI_RELOC_X86_64_PC32,
                                em.rels[i].addend) < 0) {
            free(sym_idx);
            free(em.buf);
            li_object_free(out);
            return false;
        }
    }
    free(sym_idx);
    free(em.buf);
    return true;
}
