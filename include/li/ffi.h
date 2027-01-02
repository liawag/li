/* 中文：FFI 边界校验、符号修饰与外部接口描述（LI-SPEC-LANG-080，M7）。 */
/* English: FFI boundary validation, symbol mangling, and external interface descriptions (LI-SPEC-LANG-080, M7). */
#ifndef LI_FFI_H
#define LI_FFI_H

#include "li/ast.h"
#include "li/base.h"
#include "li/parser.h"
#include "li/targets.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    li_diag *diags;
    size_t diag_count;
    size_t diag_cap;
    bool oom;
} li_ffi_result;

/* 中文：校验 FFI 声明/导出（ABI 可用性、FFI 类型安全、名字冲突、动态链接、展开边界）。 */
/* English: Validate FFI declarations/exports (ABI availability, FFI type safety, name conflicts, dynamic linking, unwind boundary). */
bool li_ffi_validate(const li_program *program, const li_target_desc *target,
                     li_ffi_result *out);

void li_ffi_result_free(li_ffi_result *result);

/* 中文：函数的调用约定是否为 C ABI（extern 或 @export）。 */
/* English: Whether the function uses the C ABI calling convention (extern or @export). */
bool li_ffi_fn_is_c_abi(const li_fn *fn);

/* 中文：返回函数在目标文件中的符号名（外部导入/导出用 C 名；内部项用 _LI1_<hash>_<name> 版本化修饰）。 */
/* English: Return the function's object symbol name (C name for imports/exports; versioned _LI1_<hash>_<name> mangling for internal items). */
void li_ffi_fn_symbol(const li_fn *fn, char *buf, size_t cap);

/* 中文：入口函数被启动代码引用的符号名（导出名优先，否则源名）。 */
/* English: Symbol name the startup code uses for the entry function (export name first, else source name). */
void li_ffi_entry_symbol(const li_fn *fn, char *buf, size_t cap);

/* 中文：生成确定性的外部接口描述文本与哈希（FNV-1a 64 十六进制）。 */
/* English: Emit deterministic external interface description text and hash (FNV-1a 64 hex). */
bool li_ffi_descriptor(const li_program *program, const li_target_desc *target,
                       li_buf *out, char hash_hex[17]);

/* 中文：校验期望的接口描述文件与当前程序一致；不一致返回 false 并给出 LI-FFI-0008 诊断。 */
/* English: Verify the expected interface description file matches the program; on mismatch return false with LI-FFI-0008 diagnostic. */
bool li_ffi_check_descriptor(const li_program *program,
                             const li_target_desc *target,
                             const char *expected_text,
                             li_ffi_result *out);

/* 中文：程序是否含任何 FFI 声明/导出（决定是否链接自研 C 兼容库对象）。 */
/* English: Whether the program contains any FFI declaration/export (decides linking the self-built C compatibility library object). */
bool li_ffi_program_has_ffi(const li_program *program);

#endif /* LI_FFI_H */
