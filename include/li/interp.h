/* 中文：开发期 IR 解释器接口（仅用于语义冒烟与测试，不是交付运行时）。 */
/* English: Development-time IR interpreter interface (semantic smoke tests and testing only; not a delivered runtime). */
#ifndef LI_INTERP_H
#define LI_INTERP_H

#include "li/ast.h"
#include "li/base.h"
#include "li/ir.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* 中文：解释执行结果状态；运行时陷阱带稳定错误码，不产生宿主崩溃。 */
/* English: Interpretation result status; runtime traps carry stable codes instead of crashing the host. */
typedef enum {
    LI_INTERP_OK = 0,
    LI_INTERP_TRAP,
    LI_INTERP_UNSUPPORTED,
    LI_INTERP_LIMIT,
    LI_INTERP_OOM
} li_interp_status;

typedef struct {
    li_interp_status status;
    int64_t value;         /* 中文：入口函数返回值（unit 为 0）。 / English: entry return value (0 for unit). */
    char trap_code[16];    /* 中文：陷阱稳定码（如 LI-PANIC-0001）。 / English: stable trap code (e.g. LI-PANIC-0001). */
    size_t steps;          /* 中文：已执行 IR 指令数。 / English: number of IR instructions executed. */
} li_interp_result;

/* 中文：解释执行已通过语义检查并降低的 M1 子集 IR；不是交付运行时，不执行 IO 或进程。 */
/* English: Interpret semantically checked and lowered M1-subset IR; not a delivered runtime and performs no IO or process spawning. */
bool li_ir_interp(const li_program *program, const li_ir_module *module,
                  li_interp_result *out);

#endif /* LI_INTERP_H */
