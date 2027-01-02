/* 中文：M5 初始优化器接口：常量折叠/传播、分支化简、不可达块与安全死代码消除。 */
/* English: Initial M5 optimizer interface: constant folding/propagation, branch simplification, unreachable-block and safe dead-code elimination. */
#ifndef LI_OPT_H
#define LI_OPT_H

#include "li/base.h"
#include "li/ir.h"

#include <stdbool.h>
#include <stddef.h>

/* 中文：优化统计；仅在优化成功时写入调用方结构。 */
/* English: Optimization statistics; written to the caller's structure only on success. */
typedef struct {
    size_t insns_before;           /* 中文：输入指令总数。 / English: total input instruction count. */
    size_t insns_after;            /* 中文：输出指令总数。 / English: total output instruction count. */
    size_t folded;                 /* 中文：折叠为常量的运算指令数。 / English: operation instructions folded into constants. */
    size_t propagated;             /* 中文：常量/复制传播改写数。 / English: constant/copy propagation rewrites. */
    size_t branches_simplified;    /* 中文：按已知条件化简的分支数。 / English: branches simplified using known conditions. */
    size_t dead_removed;           /* 中文：删除的安全死指令数。 / English: safe dead instructions removed. */
    size_t unreachable_removed;    /* 中文：删除的不可达指令数。 / English: unreachable instructions removed. */
    size_t labels_removed;         /* 中文：删除的未引用标签指令数。 / English: unreferenced label instructions removed. */
} li_opt_stats;

/* 中文：优化一个 IR 模块并写入新模块；输入保持不变，输出内存归 arena 所有。
 * 前置条件：input、out、arena 非空；arena 已初始化；input 满足 IR 结构不变量
 * （无 oom/unsupported，入口有效，类型为 i32/bool/()，临时编号/标签编号/槽位合法，
 * 标签唯一定义且所有跳转目标已定义，调用被调函数存在于模块中）。
 * 成功返回 true 并一次性写入 out 与 stats；输入非法或分配失败返回 false，
 * out 与 stats 保持调用前内容不变。本函数不执行 IO、不读取环境/时钟、不使用随机数。 */
/* English: Optimize an IR module into a new module; the input is unchanged and output memory is owned by the arena.
 * Preconditions: input, out, and arena are non-null; arena is initialized; input satisfies IR structural invariants
 * (no oom/unsupported, valid entry, i32/bool/() types, valid temp/label/slot ids, uniquely defined labels with all
 * jump targets defined, and every callee exists in the module).
 * Returns true on success and commits out and stats atomically; returns false on invalid input or allocation failure,
 * leaving out and stats unchanged. Performs no IO, reads no environment or clock, and uses no randomness. */
bool li_opt_module(const li_ir_module *input, li_ir_module *out, li_arena *arena,
                   li_opt_stats *stats);

/* 中文：原地优化模块；先构造优化副本，成功后才替换 *module，失败时 *module 不变。
 * 前置条件与失败语义同 li_opt_module；optimized 节点内存来自 arena，原节点仍留在 arena 中。 */
/* English: Optimize a module in place; builds an optimized copy first and replaces *module only on success, leaving
 * *module unchanged on failure. Preconditions and failure semantics match li_opt_module; optimized nodes are allocated
 * in arena while the original nodes remain in the arena. */
bool li_opt_module_inplace(li_ir_module *module, li_arena *arena,
                           li_opt_stats *stats);

#endif /* LI_OPT_H */
