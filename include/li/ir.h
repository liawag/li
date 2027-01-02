/* 中文：统一 IR 定义与文本导出接口（M1 试点）。 */
/* English: Unified IR definitions and textual dump interface (M1 pilot). */
#ifndef LI_IR_H
#define LI_IR_H

#include "li/ast.h"
#include "li/base.h"

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    LI_IR_CONST = 0,
    LI_IR_LOAD,
    LI_IR_STORE,
    LI_IR_MOVE,
    LI_IR_UNARY,
    LI_IR_BINARY,
    LI_IR_CALL,
    LI_IR_LABEL,
    LI_IR_JUMP,
    LI_IR_JUMP_IF_FALSE,
    LI_IR_JUMP_IF_TRUE,
    LI_IR_RETURN,
    LI_IR_FCONST
} li_ir_op;

/* 中文：指令 flags（reserved 字段）位定义。 / English: instruction flags (reserved field) bit definitions. */
#define LI_IR_FLAG_FLOAT 1u
#define LI_IR_FLAG_F32 2u

typedef struct {
    /* 中文：紧凑 40 字节布局，按指针在前排布以消除填充。 */
    /* English: compact 40-byte layout, pointers first to eliminate padding. */
    const char *callee;     /* 中文：被调函数名（指向源代码文本）。 / English: callee name (points into source text). */
    int *args;              /* 中文：调用参数临时编号数组。 / English: array of argument temp ids. */
    int dst;                /* 中文：目标临时或标签编号；-1 表示无。 / English: destination temp or label id; -1 if none. */
    int src1;
    int src2;
    uint32_t imm;           /* 中文：常量值或二元/一元运算的操作码。 / English: constant value or unary/binary opcode. */
    uint64_t fimm;          /* 中文：f64 常量位模式。 / English: f64 constant bit pattern. */
    uint32_t callee_len;
    uint16_t arg_count;
    uint8_t op;             /* 中文：li_ir_op。 / English: li_ir_op. */
    uint8_t flags;          /* 中文：LI_IR_FLAG_* 标志。 / English: LI_IR_FLAG_* flags. */
} li_ir_insn;

typedef struct {
    const char *name;
    size_t name_len;
    const li_type *return_type;
    li_ir_insn *insns;
    size_t insn_count;
    int temp_count;
    int label_count;
    uint8_t *local_float;   /* 中文：每个局部槽位是否 f64（长度 local_count）。 / English: whether each local slot is f64 (length local_count). */
    uint8_t *temp_float;    /* 中文：每个临时量是否 f64（长度 temp_count）。 / English: whether each temp is f64 (length temp_count). */
} li_ir_function;

typedef struct {
    int entry_fn;
    li_ir_function *fns;
    size_t fn_count;
    bool oom;
    bool unsupported; /* 中文：程序含 M1 IR 无法降低的 M2 语法（浮点/字符/借用/解引用/元组/数组/下标/字段）。 / English: program contains M2 syntax the M1 IR cannot lower (float/char/borrow/deref/tuple/array/index/field). */
} li_ir_module;

/* 中文：把已通过语义检查的程序降低为 IR；arena 拥有 IR 内存。失败返回 false（OOM）。 */
/* English: Lower a semantically checked program to IR; the arena owns IR memory. Returns false on OOM. */
bool li_ir_lower(const li_program *program, int entry_fn, li_arena *arena,
                 li_ir_module *out);

/* 中文：导出确定性的文本 IR；同一程序的中英写法应产生逐字节相同输出。 */
/* English: Dump deterministic textual IR; Chinese and English spellings of one program should produce byte-identical output. */
bool li_ir_dump(const li_ir_module *module, li_buf *out);

/* 中文：模块是否包含浮点指令（用于跳过仅支持整数的优化/内联路径）。 / English: whether the module contains float instructions (used to skip integer-only optimization/inlining paths). */
bool li_ir_module_has_float(const li_ir_module *module);

#endif /* LI_IR_H */
