/* 中文：自研链接器实现：合并 .text、解析全局/局部符号、应用 x86_64/AArch64 重定位并写出静态 ELF64。 */
/* English: Self-built linker implementation: merge .text, resolve global/local symbols, apply x86_64/AArch64 relocations, and write static ELF64. */
#include "li/linker.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define LINK_BASE 0x400000u
#define LINK_ELF_HDR_SIZE 64u
#define LINK_ELF_PHDR_SIZE 56u
#define LINK_CODE_OFFSET 0x1000u
#define LINK_SECTION_ALIGN 16u

typedef struct {
    size_t pos;             /* 中文：对象在合并代码区中的起始偏移。 / English: start offset of the object in the merged code area. */
} link_placement;

static void put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void put_u64(uint8_t *p, uint64_t v)
{
    put_u32(p, (uint32_t)(v & 0xFFFFFFFFu));
    put_u32(p + 4, (uint32_t)(v >> 32));
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* 中文：全局符号哈希表条目；used 标记槽位占用，name/len 指向对象内已有名字。 */
/* English: global-symbol hash table entry; used marks an occupied slot and name/len point into existing object storage. */
typedef struct {
    const char *name;
    size_t len;
    size_t obj;
    uint32_t sym;
    int used;
} link_global_sym;

/* 中文：FNV-1a 哈希，用于链接器全局符号表。 */
/* English: FNV-1a hash for the linker's global-symbol table. */
static uint32_t link_hash(const char *s, size_t len)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; i++) {
        h ^= (uint32_t)(unsigned char)s[i];
        h *= 16777619u;
    }
    return h;
}

/* 中文：在全局符号表中查找名字；未找到返回 NULL。 */
/* English: Look up a name in the global-symbol table; returns NULL when absent. */
static const link_global_sym *link_sym_find(const link_global_sym *tab,
                                            size_t cap, const char *name,
                                            size_t len)
{
    if (tab == NULL || cap == 0) {
        return NULL;
    }
    size_t mask = cap - 1;
    size_t i = (size_t)link_hash(name, len) & mask;
    for (;;) {
        const link_global_sym *e = &tab[i];
        if (!e->used) {
            return NULL;
        }
        if (e->len == len &&
            (len == 0 || memcmp(e->name, name, len) == 0)) {
            return e;
        }
        i = (i + 1) & mask;
    }
}

/* 中文：插入全局符号；同名符号已存在时返回 false（重复定义）。 */
/* English: Insert a global symbol; returns false when the name already exists (duplicate definition). */
static bool link_sym_insert(link_global_sym *tab, size_t cap,
                            const char *name, size_t len, size_t obj,
                            uint32_t sym)
{
    size_t mask = cap - 1;
    size_t i = (size_t)link_hash(name, len) & mask;
    for (;;) {
        link_global_sym *e = &tab[i];
        if (!e->used) {
            e->used = 1;
            e->name = name;
            e->len = len;
            e->obj = obj;
            e->sym = sym;
            return true;
        }
        if (e->len == len && (len == 0 || memcmp(e->name, name, len) == 0)) {
            return false;
        }
        i = (i + 1) & mask;
    }
}

static size_t align_up(size_t value, size_t align)
{
    size_t mask = align - 1u;
    if (value > SIZE_MAX - mask) {
        return SIZE_MAX;
    }
    return (value + mask) & ~mask;
}

bool li_link_objects(const li_object *const *objects, size_t count,
                     const char *entry_symbol, li_image *out)
{
    if (out == NULL) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    if (objects == NULL || count == 0 || entry_symbol == NULL) {
        return false;
    }
    for (size_t i = 0; i < count; i++) {
        const li_object *obj = objects[i];
        if (obj == NULL ||
            (obj->text.len != 0 && obj->text.data == NULL) ||
            (obj->symbol_count != 0 && obj->symbols == NULL) ||
            (obj->reloc_count != 0 && obj->relocs == NULL)) {
            return false;
        }
    }
    li_obj_arch arch = objects[0]->arch;
    if (arch != LI_OBJ_ARCH_X86_64 && arch != LI_OBJ_ARCH_AARCH64) {
        return false;
    }
    for (size_t i = 1; i < count; i++) {
        if (objects[i]->arch != arch) {
            return false;
        }
    }

    link_placement *places =
        (link_placement *)calloc(count, sizeof(link_placement));
    if (places == NULL) {
        out->oom = true;
        return false;
    }
    /* 中文：统计全局已定义符号并建立开放寻址哈希表，避免 O(S^2) 查重。 */
    /* English: Count defined global symbols and build an open-addressing hash table to avoid O(S^2) duplicate checks. */
    size_t global_total = 0;
    for (size_t i = 0; i < count; i++) {
        const li_object *obj = objects[i];
        for (size_t j = 0; j < obj->symbol_count; j++) {
            const li_obj_symbol *sym = &obj->symbols[j];
            if (sym->binding == LI_OBJ_BIND_GLOBAL &&
                sym->section == LI_OBJ_SEC_TEXT) {
                global_total++;
            }
        }
    }
    link_global_sym *sym_tab = NULL;
    size_t sym_tab_cap = 0;
    if (global_total != 0) {
        sym_tab_cap = 16;
        while (sym_tab_cap < global_total * 2) {
            if (sym_tab_cap > ((size_t)-1) / 2) {
                free(places);
                return false;
            }
            sym_tab_cap *= 2;
        }
        sym_tab = (link_global_sym *)calloc(sym_tab_cap, sizeof(*sym_tab));
        if (sym_tab == NULL) {
            out->oom = true;
            free(places);
            return false;
        }
    }
    size_t merged_size = 0;
    for (size_t i = 0; i < count; i++) {
        size_t pos = align_up(merged_size, LINK_SECTION_ALIGN);
        if (pos == SIZE_MAX || pos > UINT32_MAX ||
            objects[i]->text.len > UINT32_MAX ||
            objects[i]->text.len > SIZE_MAX - pos) {
            free(places);
            return false;
        }
        places[i].pos = pos;
        merged_size = pos + objects[i]->text.len;
    }
    if (merged_size > UINT32_MAX ||
        merged_size > SIZE_MAX - LINK_CODE_OFFSET) {
        free(places);
        return false;
    }
    /* 中文：直接把 ELF 镜像的代码区当作合并缓冲区，避免“linked + image”双份拷贝带来的峰值内存。 */
    /* English: Use the ELF image's code area directly as the merge buffer to avoid holding both "linked" and "image" copies at peak. */
    size_t total = LINK_CODE_OFFSET + merged_size;
    uint8_t *image = (uint8_t *)calloc(total == 0 ? 1 : total, 1);
    if (image == NULL) {
        out->oom = true;
        free(places);
        free(sym_tab);
        return false;
    }
    uint8_t *linked = image + LINK_CODE_OFFSET;
    for (size_t i = 0; i < count; i++) {
        if (objects[i]->text.len != 0) {
            memcpy(linked + places[i].pos, objects[i]->text.data,
                   objects[i]->text.len);
        }
    }

    /* 中文：校验全局符号唯一性，并检查符号偏移是否位于其 .text 内。 */
    /* English: Validate global symbol uniqueness and that defined symbol offsets lie within .text. */
    for (size_t i = 0; i < count; i++) {
        const li_object *obj = objects[i];
        for (size_t j = 0; j < obj->symbol_count; j++) {
            const li_obj_symbol *sym = &obj->symbols[j];
            if (sym->name_len != 0 && sym->name == NULL) {
                goto fail;
            }
            if (sym->binding != LI_OBJ_BIND_LOCAL &&
                sym->binding != LI_OBJ_BIND_GLOBAL) {
                goto fail;
            }
            if (sym->section == LI_OBJ_SEC_TEXT) {
                if (obj->text.len == 0 ||
                    (size_t)sym->offset >= obj->text.len) {
                    goto fail;
                }
            } else if (sym->section != LI_OBJ_SEC_UNDEFINED) {
                goto fail;
            }
            if (sym->binding != LI_OBJ_BIND_GLOBAL ||
                sym->section != LI_OBJ_SEC_TEXT) {
                continue;
            }
            if (!link_sym_insert(sym_tab, sym_tab_cap, sym->name,
                                 sym->name_len, i, (uint32_t)j)) {
                goto fail;
            }
        }
    }

    const link_global_sym *entry = link_sym_find(
        sym_tab, sym_tab_cap, entry_symbol, strlen(entry_symbol));
    if (entry == NULL) {
        goto fail;
    }
    uint64_t entry_vaddr =
        (uint64_t)LINK_BASE + LINK_CODE_OFFSET + places[entry->obj].pos +
        objects[entry->obj]->symbols[entry->sym].offset;

    /* 中文：解析每个对象的重定位；未定义符号必须解析到某个对象中的全局定义。 */
    /* English: Resolve each object's relocations; undefined symbols must resolve to a global definition in some object. */
    for (size_t i = 0; i < count; i++) {
        const li_object *obj = objects[i];
        for (size_t r = 0; r < obj->reloc_count; r++) {
            const li_obj_reloc *rel = &obj->relocs[r];
            if (rel->symbol >= obj->symbol_count ||
                rel->offset > obj->text.len ||
                obj->text.len - rel->offset < 4) {
                goto fail;
            }
            if ((arch == LI_OBJ_ARCH_X86_64 &&
                 rel->kind != LI_RELOC_X86_64_PC32) ||
                (arch == LI_OBJ_ARCH_AARCH64 &&
                 rel->kind != LI_RELOC_AARCH64_CALL26)) {
                goto fail;
            }
            const li_obj_symbol *sym = &obj->symbols[rel->symbol];
            uint32_t target_offset = 0;
            if (sym->section == LI_OBJ_SEC_TEXT) {
                target_offset = (uint32_t)places[i].pos + sym->offset;
            } else if (sym->binding == LI_OBJ_BIND_GLOBAL) {
                const link_global_sym *def = link_sym_find(
                    sym_tab, sym_tab_cap, sym->name, sym->name_len);
                if (def == NULL) {
                    goto fail;
                }
                target_offset = (uint32_t)places[def->obj].pos +
                                objects[def->obj]->symbols[def->sym].offset;
            } else {
                goto fail;
            }
            size_t field_off = places[i].pos + rel->offset;
            uint64_t p_vaddr = (uint64_t)LINK_BASE + LINK_CODE_OFFSET +
                               field_off;
            uint64_t s_vaddr = (uint64_t)LINK_BASE + LINK_CODE_OFFSET +
                               target_offset;
            if (rel->kind == LI_RELOC_X86_64_PC32) {
                int64_t value = (int64_t)s_vaddr + rel->addend -
                                (int64_t)p_vaddr;
                if (value < INT32_MIN || value > INT32_MAX) {
                    goto fail;
                }
                put_u32(linked + field_off, (uint32_t)(int32_t)value);
            } else {
                int64_t delta = (int64_t)s_vaddr + rel->addend -
                                (int64_t)p_vaddr;
                if ((delta & 3) != 0 ||
                    delta < -(1LL << 27) || delta > (1LL << 27) - 4) {
                    goto fail;
                }
                uint32_t insn = get_u32(linked + field_off);
                uint32_t imm26 = (uint32_t)((delta >> 2) & 0x03FFFFFF);
                insn = (insn & 0xFC000000u) | imm26;
                put_u32(linked + field_off, insn);
            }
        }
    }

    free(places);
    places = NULL;

    uint8_t *eh = image;
    eh[0] = 0x7Fu;
    eh[1] = 'E';
    eh[2] = 'L';
    eh[3] = 'F';
    eh[4] = 2; /* 中文：ELFCLASS64。 / English: ELFCLASS64. */
    eh[5] = 1; /* 中文：ELFDATA2LSB。 / English: ELFDATA2LSB. */
    eh[6] = 1; /* 中文：EV_CURRENT。 / English: EV_CURRENT. */
    put_u16(eh + 16, 2); /* 中文：ET_EXEC。 / English: ET_EXEC. */
    put_u16(eh + 18, arch == LI_OBJ_ARCH_X86_64 ? 62u : 183u);
    put_u32(eh + 20, 1);
    put_u64(eh + 24, entry_vaddr);
    put_u64(eh + 32, LINK_ELF_HDR_SIZE);
    put_u64(eh + 40, 0);
    put_u32(eh + 48, 0);
    put_u16(eh + 52, LINK_ELF_HDR_SIZE);
    put_u16(eh + 54, LINK_ELF_PHDR_SIZE);
    put_u16(eh + 56, 1);
    put_u16(eh + 58, 64);
    put_u16(eh + 60, 0);
    put_u16(eh + 62, 0);

    uint8_t *ph = image + LINK_ELF_HDR_SIZE;
    put_u32(ph + 0, 1); /* 中文：PT_LOAD。 / English: PT_LOAD. */
    put_u32(ph + 4, 5); /* 中文：PF_R | PF_X。 / English: PF_R | PF_X. */
    put_u64(ph + 8, 0);
    put_u64(ph + 16, LINK_BASE);
    put_u64(ph + 24, LINK_BASE);
    put_u64(ph + 32, total);
    put_u64(ph + 40, total);
    put_u64(ph + 48, 0x1000);
    out->data = image;
    out->size = total;
    free(sym_tab);
    return true;

fail:
    free(sym_tab);
    free(image);
    free(places);
    return false;
}

/* 中文：释放 li_link_objects 生成的镜像；对零初始化结构安全。
 * English: Free an image produced by li_link_objects; safe on zero-initialized structs. */
void li_image_free(li_image *image)
{
    if (image == NULL) {
        return;
    }
    free(image->data);
    image->data = NULL;
    image->size = 0;
    image->oom = false;
}
