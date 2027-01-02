/* 中文：自研目标文件格式实现（内存对象、LIOBJ1 序列化与校验）。 */
/* English: Self-built object file format implementation (in-memory object, LIOBJ1 serialization, and validation). */
#include "li/object.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define LI_OBJ_HEADER_SIZE 32u
#define LI_OBJ_VERSION 1u

static const uint8_t obj_magic[8] = {'L', 'I', 'O', 'B', 'J', '1', 0, 0};

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static bool append_u32(li_buf *out, uint32_t v)
{
    uint8_t bytes[4];
    put_u32(bytes, v);
    return li_buf_append(out, bytes, sizeof(bytes));
}

void li_object_init(li_object *obj, li_obj_arch arch)
{
    if (obj == NULL) {
        return;
    }
    memset(obj, 0, sizeof(*obj));
    obj->arch = arch;
    li_buf_init(&obj->text);
}

void li_object_free(li_object *obj)
{
    if (obj == NULL) {
        return;
    }
    for (size_t i = 0; i < obj->symbol_count; i++) {
        free(obj->symbols[i].name);
    }
    free(obj->symbols);
    free(obj->relocs);
    li_buf_free(&obj->text);
    memset(obj, 0, sizeof(*obj));
}

bool li_object_append_text(li_object *obj, const uint8_t *bytes, size_t len)
{
    if (obj == NULL || (bytes == NULL && len != 0)) {
        return false;
    }
    if (len == 0) {
        return true;
    }
    return li_buf_append(&obj->text, bytes, len);
}

bool li_object_append_byte(li_object *obj, uint8_t byte)
{
    if (obj == NULL) {
        return false;
    }
    return li_buf_append_byte(&obj->text, byte);
}

int li_object_add_symbol(li_object *obj, const char *name, size_t len,
                         li_obj_binding binding, int section, uint32_t offset)
{
    if (obj == NULL || name == NULL || len == SIZE_MAX ||
        (binding != LI_OBJ_BIND_LOCAL && binding != LI_OBJ_BIND_GLOBAL) ||
        (section != LI_OBJ_SEC_UNDEFINED && section != LI_OBJ_SEC_TEXT) ||
        obj->symbol_count > (size_t)INT_MAX) {
        return -1;
    }
    if (obj->symbol_count == obj->symbol_cap) {
        size_t new_cap = obj->symbol_cap == 0 ? 8 : obj->symbol_cap * 2;
        if (new_cap < obj->symbol_cap ||
            new_cap > SIZE_MAX / sizeof(li_obj_symbol)) {
            return -1;
        }
        li_obj_symbol *grown = (li_obj_symbol *)realloc(
            obj->symbols, new_cap * sizeof(li_obj_symbol));
        if (grown == NULL) {
            return -1;
        }
        obj->symbols = grown;
        obj->symbol_cap = new_cap;
    }
    char *copy = (char *)malloc(len + 1);
    if (copy == NULL) {
        return -1;
    }
    if (len != 0) {
        memcpy(copy, name, len);
    }
    copy[len] = '\0';
    li_obj_symbol *sym = &obj->symbols[obj->symbol_count];
    sym->name = copy;
    sym->name_len = len;
    sym->binding = binding;
    sym->section = section;
    sym->offset = offset;
    return (int)obj->symbol_count++;
}

int li_object_find_symbol(const li_object *obj, const char *name, size_t len)
{
    if (obj == NULL || name == NULL) {
        return -1;
    }
    for (size_t i = 0; i < obj->symbol_count; i++) {
        const li_obj_symbol *sym = &obj->symbols[i];
        if (sym->name_len == len &&
            (len == 0 || memcmp(sym->name, name, len) == 0)) {
            return (int)i;
        }
    }
    return -1;
}

static bool obj_arch_valid(li_obj_arch arch)
{
    return arch == LI_OBJ_ARCH_X86_64 || arch == LI_OBJ_ARCH_AARCH64 ||
           arch == LI_OBJ_ARCH_RISCV64 || arch == LI_OBJ_ARCH_ARMV7 ||
           arch == LI_OBJ_ARCH_THUMBV7EM;
}

static bool obj_reloc_valid(li_obj_reloc_kind kind)
{
    return kind == LI_RELOC_X86_64_PC32 ||
           kind == LI_RELOC_AARCH64_CALL26 ||
           kind == LI_RELOC_RISCV64_JAL21 ||
           kind == LI_RELOC_ARMV7_CALL24 ||
           kind == LI_RELOC_THUMB_BL22;
}

int li_object_add_reloc(li_object *obj, uint32_t offset, uint32_t symbol,
                        li_obj_reloc_kind kind, int32_t addend)
{
    if (obj == NULL ||
        !obj_reloc_valid(kind) ||
        obj->reloc_count > (size_t)INT_MAX) {
        return -1;
    }
    if (obj->reloc_count == obj->reloc_cap) {
        size_t new_cap = obj->reloc_cap == 0 ? 8 : obj->reloc_cap * 2;
        if (new_cap < obj->reloc_cap ||
            new_cap > SIZE_MAX / sizeof(li_obj_reloc)) {
            return -1;
        }
        li_obj_reloc *grown = (li_obj_reloc *)realloc(
            obj->relocs, new_cap * sizeof(li_obj_reloc));
        if (grown == NULL) {
            return -1;
        }
        obj->relocs = grown;
        obj->reloc_cap = new_cap;
    }
    li_obj_reloc *rel = &obj->relocs[obj->reloc_count];
    rel->offset = offset;
    rel->symbol = symbol;
    rel->kind = kind;
    rel->addend = addend;
    return (int)obj->reloc_count++;
}

bool li_object_encode(const li_object *obj, li_buf *out)
{
    if (obj == NULL || out == NULL) {
        return false;
    }
    if (obj->text.len > UINT32_MAX || obj->symbol_count > UINT32_MAX ||
        obj->reloc_count > UINT32_MAX ||
        (obj->text.len != 0 && obj->text.data == NULL) ||
        (obj->symbol_count != 0 && obj->symbols == NULL) ||
        (obj->reloc_count != 0 && obj->relocs == NULL)) {
        return false;
    }
    for (size_t i = 0; i < obj->symbol_count; i++) {
        const li_obj_symbol *sym = &obj->symbols[i];
        if (sym->name == NULL || sym->name_len > UINT32_MAX ||
            (sym->binding != LI_OBJ_BIND_LOCAL &&
             sym->binding != LI_OBJ_BIND_GLOBAL)) {
            return false;
        }
        if (sym->section == LI_OBJ_SEC_TEXT) {
            if (obj->text.len == 0 ||
                (size_t)sym->offset >= obj->text.len) {
                return false;
            }
        } else if (sym->section != LI_OBJ_SEC_UNDEFINED) {
            return false;
        }
    }
    for (size_t i = 0; i < obj->reloc_count; i++) {
        const li_obj_reloc *rel = &obj->relocs[i];
        if (!obj_reloc_valid(rel->kind)) {
            return false;
        }
        if (rel->symbol >= obj->symbol_count ||
            rel->offset > obj->text.len ||
            obj->text.len - rel->offset < 4) {
            return false;
        }
    }
    li_buf_init(out);
    uint8_t hdr[LI_OBJ_HEADER_SIZE];
    memset(hdr, 0, sizeof(hdr));
    memcpy(hdr, obj_magic, sizeof(obj_magic));
    put_u32(hdr + 8, LI_OBJ_VERSION);
    put_u32(hdr + 12, (uint32_t)obj->arch);
    put_u32(hdr + 16, (uint32_t)obj->text.len);
    put_u32(hdr + 20, (uint32_t)obj->symbol_count);
    put_u32(hdr + 24, (uint32_t)obj->reloc_count);
    if (!li_buf_append(out, hdr, sizeof(hdr)) ||
        !li_buf_append(out, obj->text.data, obj->text.len)) {
        li_buf_free(out);
        return false;
    }
    for (size_t i = 0; i < obj->symbol_count; i++) {
        const li_obj_symbol *sym = &obj->symbols[i];
        if (sym->name_len > UINT32_MAX) {
            li_buf_free(out);
            return false;
        }
        if (!append_u32(out, (uint32_t)sym->name_len) ||
            !li_buf_append(out, sym->name, sym->name_len) ||
            !append_u32(out, (uint32_t)sym->binding) ||
            !append_u32(out, (uint32_t)(int32_t)sym->section) ||
            !append_u32(out, sym->offset)) {
            li_buf_free(out);
            return false;
        }
    }
    for (size_t i = 0; i < obj->reloc_count; i++) {
        const li_obj_reloc *rel = &obj->relocs[i];
        if (!append_u32(out, rel->offset) ||
            !append_u32(out, rel->symbol) ||
            !append_u32(out, (uint32_t)rel->kind) ||
            !append_u32(out, (uint32_t)rel->addend)) {
            li_buf_free(out);
            return false;
        }
    }
    return true;
}

bool li_object_decode(const uint8_t *data, size_t len, li_object *out)
{
    if (data == NULL || out == NULL || len < LI_OBJ_HEADER_SIZE ||
        memcmp(data, obj_magic, sizeof(obj_magic)) != 0) {
        return false;
    }
    uint32_t version = get_u32(data + 8);
    uint32_t arch = get_u32(data + 12);
    uint32_t text_size = get_u32(data + 16);
    uint32_t symbol_count = get_u32(data + 20);
    uint32_t reloc_count = get_u32(data + 24);
    uint32_t reserved = get_u32(data + 28);
    if (version != LI_OBJ_VERSION || reserved != 0 ||
        !obj_arch_valid(arch)) {
        return false;
    }
    size_t text_end = LI_OBJ_HEADER_SIZE + (size_t)text_size;
    if (text_end < LI_OBJ_HEADER_SIZE || text_end > len) {
        return false;
    }
    li_object_init(out, (li_obj_arch)arch);
    if (!li_object_append_text(out, data + LI_OBJ_HEADER_SIZE, text_size)) {
        li_object_free(out);
        return false;
    }
    size_t pos = text_end;
    for (uint32_t i = 0; i < symbol_count; i++) {
        if (len - pos < 4) {
            li_object_free(out);
            return false;
        }
        uint32_t name_len = get_u32(data + pos);
        pos += 4;
        if ((size_t)name_len > len - pos) {
            li_object_free(out);
            return false;
        }
        const char *name = (const char *)(data + pos);
        pos += name_len;
        if (len - pos < 12) {
            li_object_free(out);
            return false;
        }
        uint32_t binding = get_u32(data + pos);
        int32_t section = (int32_t)get_u32(data + pos + 4);
        uint32_t offset = get_u32(data + pos + 8);
        pos += 12;
        if (binding != LI_OBJ_BIND_LOCAL && binding != LI_OBJ_BIND_GLOBAL) {
            li_object_free(out);
            return false;
        }
        if (section != LI_OBJ_SEC_UNDEFINED && section != LI_OBJ_SEC_TEXT) {
            li_object_free(out);
            return false;
        }
        if (section == LI_OBJ_SEC_TEXT && offset >= text_size) {
            li_object_free(out);
            return false;
        }
        if (li_object_add_symbol(out, name, name_len,
                                 (li_obj_binding)binding, section, offset) < 0) {
            li_object_free(out);
            return false;
        }
    }
    for (uint32_t i = 0; i < reloc_count; i++) {
        if (len - pos < 16) {
            li_object_free(out);
            return false;
        }
        uint32_t offset = get_u32(data + pos);
        uint32_t symbol = get_u32(data + pos + 4);
        uint32_t kind = get_u32(data + pos + 8);
        int32_t addend = (int32_t)get_u32(data + pos + 12);
        pos += 16;
        if (symbol >= symbol_count ||
            (kind != LI_RELOC_X86_64_PC32 &&
             kind != LI_RELOC_AARCH64_CALL26)) {
            li_object_free(out);
            return false;
        }
        if (offset > text_size || text_size - offset < 4) {
            li_object_free(out);
            return false;
        }
        if (li_object_add_reloc(out, offset, symbol,
                                (li_obj_reloc_kind)kind, addend) < 0) {
            li_object_free(out);
            return false;
        }
    }
    if (pos != len) {
        li_object_free(out);
        return false;
    }
    return true;
}
