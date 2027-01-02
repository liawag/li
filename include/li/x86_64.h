/* 中文：x86_64 Linux 原生后端接口：IR -> 自研目标对象，以及自研启动代码/最小运行时对象。 */
/* English: x86_64 Linux native backend interface: IR -> self-built object, plus self-built startup code/minimal runtime objects. */
#ifndef LI_X86_64_H
#define LI_X86_64_H

#include "li/ast.h"
#include "li/ir.h"
#include "li/object.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* 中文：把 M1 子集 IR 生成 x86_64 目标对象（含函数符号与调用重定位）。 */
/* English: Emit an x86_64 object from M1-subset IR (with function symbols and call relocations). */
bool li_x86_64_codegen_object(const li_program *program,
                              const li_ir_module *module, li_object *out);

/* 中文：按函数拆分生成目标对象数组（每个函数一个 LIOBJ1 对象，调用以被调名导入解析）；
 *      select 非空时仅生成选中函数，未选中的 out_objs[i] 保持调用方原状。
 * English: Emit an array of per-function objects (one LIOBJ1 object per function,
 *      calls resolved via callee-name imports); when select is non-NULL only selected
 *      functions are emitted and unselected out_objs[i] are left untouched. */
bool li_x86_64_codegen_objects(const li_program *program,
                               const li_ir_module *module,
                               const uint8_t *select, li_object *out_objs);
/* 中文：所有权契约：所有被选中（select[i] 非零或 select 为 NULL）且已由本函数初始化的
 *      out_objs[i] 都必须由调用方 li_object_free；失败时同样如此（零初始化的条目释放安全）。
 * English: ownership contract: every selected out_objs[i] initialized by this function
 *      must be freed by the caller via li_object_free, on success and failure alike
 *      (freeing zero-initialized entries is safe). */

/* 中文：生成启动对象（_start 调用入口函数与运行时退出）与最小运行时对象（封装 exit_group 系统调用）。 */
/* English: Emit the startup object (_start calls the entry function and runtime exit) and minimal runtime object (wraps exit_group syscall). */
bool li_x86_64_runtime_objects(const char *entry_name, size_t entry_len,
                               li_object *startup, li_object *runtime);

/* 中文：按目标 OS 的退出系统调用号生成启动与运行时对象（Linux exit_group=231，FreeBSD exit=1）。 */
/* English: Emit startup/runtime objects with the target OS exit syscall number (Linux exit_group=231, FreeBSD exit=1). */
bool li_x86_64_runtime_objects_ex(const char *entry_name, size_t entry_len,
                                  li_object *startup, li_object *runtime,
                                  uint32_t exit_syscall);

/* 中文：生成自研 C 标准库/POSIX 兼容运行时对象（x86_64 Linux SysV，全机器码生成，不依赖系统 C 工具链）。 */
/* English: Emit the self-built C standard library/POSIX compatibility runtime object (x86_64 Linux SysV, fully generated machine code, no system C toolchain). */
bool li_x86_64_c_runtime_object(li_object *out);

#endif /* LI_X86_64_H */
