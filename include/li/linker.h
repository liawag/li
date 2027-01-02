/* 中文：自研链接器接口：解析自研目标文件符号与重定位，直接生成静态 ELF64 可执行映像。 */
/* English: Self-built linker interface: resolve self-built object symbols and relocations, directly emit a static ELF64 executable image. */
#ifndef LI_LINKER_H
#define LI_LINKER_H

#include "li/codegen.h"
#include "li/object.h"

#include <stdbool.h>
#include <stddef.h>

/* 中文：可执行输出格式（由冻结目标描述决定）。 */
/* English: Executable output format (selected by the frozen target description). */
typedef enum {
    LI_LINK_ELF64 = 0,    /* 中文：Linux/ELF64 静态可执行。 / English: static Linux ELF64. */
    LI_LINK_ELF32,        /* 中文：ARMv7/ELF32 静态可执行。 / English: static ARMv7 ELF32. */
    LI_LINK_PE32PLUS,     /* 中文：Windows PE32+ 可执行。 / English: Windows PE32+ executable. */
    LI_LINK_MACHO64       /* 中文：Darwin Mach-O 64 可执行。 / English: Darwin Mach-O 64 executable. */
} li_link_format;

/* 中文：链接多个目标对象；entry_symbol 必须是全局已定义符号（通常为启动对象中的 _start）。 */
/* English: Link multiple object files; entry_symbol must be a defined global symbol (normally _start in the startup object). */
bool li_link_objects(const li_object *const *objects, size_t count,
                     const char *entry_symbol, li_image *out);

/* 中文：按指定输出格式链接多个目标对象；重定位与符号解析共用，头文件按 format 写出。 */
/* English: Link multiple object files into the specified executable format; symbol/relocation resolution is shared, headers are emitted per format. */
bool li_link_objects_ex(const li_object *const *objects, size_t count,
                        const char *entry_symbol, li_link_format format,
                        li_image *out);

#endif /* LI_LINKER_H */
