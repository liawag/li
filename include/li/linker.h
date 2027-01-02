/* 中文：自研链接器接口：解析自研目标文件符号与重定位，直接生成静态 ELF64 可执行映像。 */
/* English: Self-built linker interface: resolve self-built object symbols and relocations, directly emit a static ELF64 executable image. */
#ifndef LI_LINKER_H
#define LI_LINKER_H

#include "li/codegen.h"
#include "li/object.h"

#include <stdbool.h>
#include <stddef.h>

/* 中文：链接多个目标对象；entry_symbol 必须是全局已定义符号（通常为启动对象中的 _start）。 */
/* English: Link multiple object files; entry_symbol must be a defined global symbol (normally _start in the startup object). */
bool li_link_objects(const li_object *const *objects, size_t count,
                     const char *entry_symbol, li_image *out);

#endif /* LI_LINKER_H */
