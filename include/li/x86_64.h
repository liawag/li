/* 中文：x86_64 Linux 原生后端接口：IR -> 自研目标对象，以及自研启动代码/最小运行时对象。 */
/* English: x86_64 Linux native backend interface: IR -> self-built object, plus self-built startup code/minimal runtime objects. */
#ifndef LI_X86_64_H
#define LI_X86_64_H

#include "li/ast.h"
#include "li/ir.h"
#include "li/object.h"

#include <stdbool.h>
#include <stddef.h>

/* 中文：把 M1 子集 IR 生成 x86_64 目标对象（含函数符号与调用重定位）。 */
/* English: Emit an x86_64 object from M1-subset IR (with function symbols and call relocations). */
bool li_x86_64_codegen_object(const li_program *program,
                              const li_ir_module *module, li_object *out);

/* 中文：生成启动对象（_start 调用入口函数与运行时退出）与最小运行时对象（封装 exit_group 系统调用）。 */
/* English: Emit the startup object (_start calls the entry function and runtime exit) and minimal runtime object (wraps exit_group syscall). */
bool li_x86_64_runtime_objects(const char *entry_name, size_t entry_len,
                               li_object *startup, li_object *runtime);

#endif /* LI_X86_64_H */
