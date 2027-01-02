/* 中文：ARMv7E-M Thumb-2 自研后端公开接口（M6）：IR -> LIOBJ1 对象（LI_OBJ_ARCH_THUMBV7EM），
 *      调用重定位 LI_RELOC_THUMB_BL22；由自研链接器合并为静态 ARM ELF32（e_entry 置 Thumb 位）。
 * English: Public interface of the self-built ARMv7E-M Thumb-2 backend (M6): IR -> LIOBJ1
 *      objects (LI_OBJ_ARCH_THUMBV7EM) with LI_RELOC_THUMB_BL22 call
 *      relocations; merged into a static ARM ELF32 image (Thumb entry bit set). */
#ifndef LI_THUMBV7EM_H
#define LI_THUMBV7EM_H

#include "li/ast.h"
#include "li/base.h"
#include "li/ir.h"
#include "li/object.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* 中文：把整个模块生成到单个 LIOBJ1 对象；失败返回 false 且释放 out。
 * English: Emit the whole module into a single LIOBJ1 object; returns false on failure and frees out. */
bool li_thumbv7em_codegen_object(const li_program *program,
                               const li_ir_module *module, li_object *out);

/* 中文：按函数拆分生成目标对象数组（每个函数一个 LIOBJ1 对象，调用以被调名导入解析）；
 *      select 非空时仅生成选中函数，未选中的 out_objs[i] 保持调用方原状。
 *      所有权契约：所有被选中且已由本函数初始化的 out_objs[i] 都必须由调用方
 *      li_object_free；失败时同样如此（零初始化的条目释放安全）。
 * English: Emit an array of per-function objects (one LIOBJ1 object per function,
 *      calls resolved via callee-name imports); when select is non-NULL only
 *      selected functions are emitted and unselected out_objs[i] are left untouched.
 *      Ownership contract: every selected out_objs[i] initialized by this function
 *      must be freed by the caller via li_object_free, on success and failure
 *      alike (freeing zero-initialized entries is safe). */
bool li_thumbv7em_codegen_objects(const li_program *program,
                                const li_ir_module *module,
                                const uint8_t *select, li_object *out_objs);

/* 中文：生成 thumbv7em 启动对象（_start 调用入口函数后调用 li_rt_exit）与最小运行时
 *      对象（li_rt_exit：exit_group 系统调用封装）。
 * English: Emit the thumbv7em startup object (_start calls the entry function and
 *      then li_rt_exit) and the minimal runtime object (li_rt_exit: the exit_group
 *      syscall wrapper). */
bool li_thumbv7em_runtime_objects(const char *entry_name, size_t entry_len,
                                li_object *startup, li_object *runtime);

/* 中文：生成裸机启动对象（_start 调用入口后执行 BKPT #0 终止陷阱）与含
 *      li_rt_idiv/imod 的最小运行时对象（无退出系统调用）。
 * English: Emit the bare-metal startup object (_start calls the entry function
 *      then executes the BKPT #0 terminal trap) and the minimal runtime object
 *      with li_rt_idiv/imod (no exit syscall). */
bool li_thumbv7em_runtime_objects_bare(const char *entry_name,
                                       size_t entry_len, li_object *startup,
                                       li_object *runtime);

#endif /* LI_THUMBV7EM_H */
