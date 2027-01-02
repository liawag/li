/* 中文：M5 函数内联优化遍接口；在现有 li_ir_module/li_ir_function 上工作。 */
/* English: M5 function-inlining pass interface; operates on existing li_ir_module/li_ir_function. */
#ifndef LI_INLINE_H
#define LI_INLINE_H

#include "li/ast.h"
#include "li/base.h"
#include "li/ir.h"

#include <stdbool.h>
#include <stddef.h>

/* 中文：单次调用参数上限，与现有 IR 解释器及 x86_64 后端约束一致。 */
/* English: Per-call argument limit, matching existing IR interpreter and x86_64 backend constraints. */
#define LI_INLINE_MAX_CALL_ARGS 8u

/* 中文：默认启发式阈值：被调函数指令数不超过 32。 */
/* English: Default heuristic threshold: callee instruction count is at most 32. */
#define LI_INLINE_DEFAULT_MAX_CALLEE_INSNS 32u

/* 中文：默认启发式阈值：被调函数局部槽位数不超过 16。 */
/* English: Default heuristic threshold: callee local slot count is at most 16. */
#define LI_INLINE_DEFAULT_MAX_CALLEE_LOCALS 16u

/* 中文：默认模块级预算：最多内联 64 个调用点。 */
/* English: Default module-wide budget: at most 64 inlined call sites. */
#define LI_INLINE_DEFAULT_MAX_INLINED_CALL_SITES 64u

/* 中文：默认模块级预算：最多净增加 512 条 IR 指令。 */
/* English: Default module-wide budget: at most 512 net added IR instructions. */
#define LI_INLINE_DEFAULT_MAX_ADDED_INSNS 512u

/* 中文：默认模块级预算：最多增加 128 个局部槽位。 */
/* English: Default module-wide budget: at most 128 added local slots. */
#define LI_INLINE_DEFAULT_MAX_ADDED_LOCAL_SLOTS 128u

/* 中文：内联选项；所有字段都是精确阈值，零值表示禁止对应扩展。 */
/* English: Inlining options; every field is an exact threshold and zero forbids that expansion. */
typedef struct {
    size_t max_callee_insns;
    size_t max_callee_locals;
    size_t max_inlined_call_sites;
    size_t max_added_insns;
    size_t max_added_local_slots;
} li_inline_options;

/* 中文：一次内联遍的确定性统计。 */
/* English: Deterministic statistics for one inlining pass. */
typedef struct {
    size_t call_sites_seen;
    size_t call_sites_inlined;
    size_t call_sites_skipped_recursive;
    size_t call_sites_skipped_heuristic;
    size_t call_sites_skipped_budget;
    size_t insns_before;
    size_t insns_after;
    size_t local_slots_added;
    size_t functions_changed;
    bool budget_exhausted;
} li_inline_stats;

/* 中文：填入上述默认阈值；out 为 NULL 时不做任何事。 */
/* English: Fill in the defaults above; does nothing when out is NULL. */
void li_inline_options_default(li_inline_options *out);

/* 中文：
 * 对已降低的 IR 模块执行保守、非递归、单层函数内联。
 * 被调函数按名称解析；递归函数（直接或互递归）以及超过阈值的函数保留调用。
 * 每个调用点分配新的局部槽位、临时编号与标签编号；参数通过 STORE 绑定到新槽位；
 * 被调函数的所有 RETURN 通过结果临时与汇合标签统一返回调用点后继。
 * 成功时返回 true：*out 为新模块，发生内联的函数内存归 arena 所有，未改动的函数与输入模块共享指令数组（输入模块生命周期须覆盖输出）；*stats（若非 NULL）记录统计；
 * 对目标函数增加了局部槽位时，同步更新 program->fns[i].local_count 供现有解释器与后端使用。
 * 失败时返回 false：输入 module 与 program 保持不变；若 out 与 module 不同则清零 *out；
 * 若 out 与 module 相同则不改动 module。输出不执行 IO、读取环境、读取时钟或使用随机数。
 */
/* English:
 * Perform conservative, non-recursive, single-level function inlining on a lowered IR module.
 * Callees are resolved by name; recursive functions (direct or mutual) and functions over threshold
 * keep their calls. Each call site receives fresh local slots, temporary ids, and label ids;
 * arguments are bound to fresh slots via STORE; every RETURN in the callee returns through a result
 * temporary and join label to the instruction after the call site.
 * Returns true on success: *out is the new module; changed functions own arena memory while unchanged functions share the input module's instruction arrays (the input module must outlive the output); *stats (when non-NULL)
 * records stats; when target functions gain local slots, program->fns[i].local_count is updated for
 * the existing interpreter and backend. On failure returns false: input module and program are left
 * unchanged; *out is zeroed when out differs from module, and module is left untouched when out
 * aliases module. The output performs no IO, environment reads, clock reads, or randomness.
 */
bool li_inline_module(li_program *program, const li_ir_module *module,
                      li_arena *arena, const li_inline_options *options,
                      li_ir_module *out, li_inline_stats *stats);

#endif /* LI_INLINE_H */
