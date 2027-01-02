/* 中文：自研目标文件格式（内存对象与可序列化 LIOBJ1 字节流），不依赖系统汇编器/链接器格式。 */
/* English: Self-built object file format (in-memory objects and serializable LIOBJ1 byte stream), independent of system assembler/linker formats. */
#ifndef LI_OBJECT_H
#define LI_OBJECT_H

#include "li/base.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* 中文：目标架构编号；写入对象文件头并由链接器校验一致。 */
/* English: Target architecture ids; written to the object header and checked for consistency by the linker. */
typedef enum {
    LI_OBJ_ARCH_X86_64 = 1,
    LI_OBJ_ARCH_AARCH64 = 2,
    LI_OBJ_ARCH_RISCV64 = 3,
    LI_OBJ_ARCH_ARMV7 = 4,
    LI_OBJ_ARCH_THUMBV7EM = 5
} li_obj_arch;

/* 中文：符号绑定；局部符号只在定义它的对象内可见，全局符号参与跨对象解析。 */
/* English: Symbol binding; local symbols are visible only within their defining object, global symbols participate in cross-object resolution. */
typedef enum {
    LI_OBJ_BIND_LOCAL = 0,
    LI_OBJ_BIND_GLOBAL = 1
} li_obj_binding;

/* 中文：重定位类型；PC32 写入 32 位 PC 相对值（S + A - P），CALL26 写入 AArch64 BL 立即数。 */
/* English: Relocation kinds; PC32 writes a 32-bit PC-relative value (S + A - P), CALL26 writes the AArch64 BL immediate. */
typedef enum {
    LI_RELOC_X86_64_PC32 = 1,
    LI_RELOC_AARCH64_CALL26 = 2,
    LI_RELOC_RISCV64_JAL21 = 3, /* 中文：RISC-V JAL 21 位 PC 相对调用。 / English: RISC-V JAL 21-bit PC-relative call. */
    LI_RELOC_ARMV7_CALL24 = 4,  /* 中文：ARMv7 BL 24 位 PC 相对调用。 / English: ARMv7 BL 24-bit PC-relative call. */
    LI_RELOC_THUMB_BL22 = 5     /* 中文：Thumb-2 BL 22 位半字偏移调用（PC=指令地址+4）。 / English: Thumb-2 BL 22-bit halfword-offset call (PC = instruction + 4). */
} li_obj_reloc_kind;

#define LI_OBJ_SEC_TEXT 0
#define LI_OBJ_SEC_UNDEFINED (-1)

typedef struct {
    char *name;             /* 中文：NUL 结尾的符号名副本。 / English: NUL-terminated copy of the symbol name. */
    size_t name_len;
    li_obj_binding binding;
    int section;            /* 中文：节编号；-1 表示未定义导入。 / English: section id; -1 means undefined import. */
    uint32_t offset;        /* 中文：符号在节内偏移。 / English: offset of the symbol within its section. */
} li_obj_symbol;

typedef struct {
    uint32_t offset;        /* 中文：重定位字段在 .text 中的偏移。 / English: offset of the relocation field in .text. */
    uint32_t symbol;        /* 中文：符号表下标。 / English: symbol table index. */
    li_obj_reloc_kind kind;
    int32_t addend;
} li_obj_reloc;

typedef struct {
    li_obj_arch arch;
    li_buf text;            /* 中文：唯一的代码节 .text。 / English: the single code section .text. */
    li_obj_symbol *symbols;
    size_t symbol_count;
    size_t symbol_cap;
    li_obj_reloc *relocs;
    size_t reloc_count;
    size_t reloc_cap;
} li_object;

void li_object_init(li_object *obj, li_obj_arch arch);
void li_object_free(li_object *obj);

/* 中文：向 .text 追加机器码字节；失败返回 false。 */
/* English: Append machine-code bytes to .text; returns false on failure. */
bool li_object_append_text(li_object *obj, const uint8_t *bytes, size_t len);

/* 中文：向 .text 追加单个字节。 / English: Append one byte to .text. */
bool li_object_append_byte(li_object *obj, uint8_t byte);

/* 中文：添加符号，返回符号下标；失败返回 -1。 */
/* English: Add a symbol and return its index; returns -1 on failure. */
int li_object_add_symbol(li_object *obj, const char *name, size_t len,
                         li_obj_binding binding, int section, uint32_t offset);

/* 中文：按名称和长度查找符号，找不到返回 -1。 */
/* English: Find a symbol by name and length; returns -1 when absent. */
int li_object_find_symbol(const li_object *obj, const char *name, size_t len);

/* 中文：添加重定位项，返回重定位下标；失败返回 -1。 */
/* English: Add a relocation entry and return its index; returns -1 on failure. */
int li_object_add_reloc(li_object *obj, uint32_t offset, uint32_t symbol,
                        li_obj_reloc_kind kind, int32_t addend);

/* 中文：按 LIOBJ1 格式序列化对象并初始化 out；调用方需 li_buf_free(out)。 */
/* English: Serialize an object in LIOBJ1 format and initialize out; the caller must call li_buf_free(out). */
bool li_object_encode(const li_object *obj, li_buf *out);

/* 中文：解析并校验 LIOBJ1 字节流；成功时 out 已初始化，调用方需 li_object_free。 */
/* English: Parse and validate a LIOBJ1 byte stream; on success out is initialized and the caller must call li_object_free. */
bool li_object_decode(const uint8_t *data, size_t len, li_object *out);

#endif /* LI_OBJECT_H */
