/* 中文：自研链接器实现：合并 .text、解析全局/局部符号、应用 x86_64/AArch64 重定位并写出静态 ELF64。 */
/* English: Self-built linker implementation: merge .text, resolve global/local symbols, apply x86_64/AArch64 relocations, and write static ELF64. */
#include "li/linker.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define LINK_BASE_ELF64 0x400000u
#define LINK_BASE_PE32PLUS 0x140000000u
#define LINK_BASE_MACHO64 0x100000000u
#define LINK_BASE_ELF32 0x10000u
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
/* 中文：Mach-O 符号修饰规则——外部入口 "_main" 对应对象内未修饰名 "main"。 */
/* English: Mach-O symbol decoration — external entry "_main" maps to undecorated object name "main". */
static void link_query_name(const char **name, size_t *len,
                            li_link_format format)
{
    if (format == LI_LINK_MACHO64 && *len > 0 && (*name)[0] == '_') {
        *name += 1;
        *len -= 1;
    }
}

static const link_global_sym *link_sym_find(const link_global_sym *tab,
                                            size_t cap, const char *name,
                                            size_t len, li_link_format format)
{
    if (tab == NULL || cap == 0) {
        return NULL;
    }
    link_query_name(&name, &len, format);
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

/* 中文：写出静态 ELF64 头与单个 PT_LOAD 段。 */
/* English: Emit the static ELF64 header and a single PT_LOAD segment. */
static void write_elf64(uint8_t *image, size_t total, uint64_t entry_vaddr,
                        li_obj_arch arch)
{
    uint8_t *eh = image;
    eh[0] = 0x7Fu;
    eh[1] = 'E';
    eh[2] = 'L';
    eh[3] = 'F';
    eh[4] = 2; /* 中文：ELFCLASS64。 / English: ELFCLASS64. */
    eh[5] = 1; /* 中文：ELFDATA2LSB。 / English: ELFDATA2LSB. */
    eh[6] = 1; /* 中文：EV_CURRENT。 / English: EV_CURRENT. */
    put_u16(eh + 16, 2); /* 中文：ET_EXEC。 / English: ET_EXEC. */
    put_u16(eh + 18, arch == LI_OBJ_ARCH_X86_64 ? 62u
                     : arch == LI_OBJ_ARCH_AARCH64 ? 183u
                     : arch == LI_OBJ_ARCH_RISCV64 ? 243u : 40u);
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
    put_u64(ph + 16, LINK_BASE_ELF64);
    put_u64(ph + 24, LINK_BASE_ELF64);
    put_u64(ph + 32, total);
    put_u64(ph + 40, total);
    put_u64(ph + 48, 0x1000);
}

/* 中文：写出 ARMv7 静态 ELF32 头与单个 PT_LOAD 段。 */
/* English: Emit the ARMv7 static ELF32 header and a single PT_LOAD segment. */
static void write_elf32(uint8_t *image, size_t total, uint64_t entry_vaddr,
                        li_obj_arch arch)
{
    uint8_t *eh = image;
    eh[0] = 0x7Fu;
    eh[1] = 'E';
    eh[2] = 'L';
    eh[3] = 'F';
    eh[4] = 1; /* 中文：ELFCLASS32。 / English: ELFCLASS32. */
    eh[5] = 1; /* 中文：ELFDATA2LSB。 / English: ELFDATA2LSB. */
    eh[6] = 1;
    put_u16(eh + 16, 2);   /* 中文：ET_EXEC。 */
    put_u16(eh + 18, 40);  /* 中文：EM_ARM。 */
    put_u32(eh + 20, 1);
    put_u32(eh + 24, (uint32_t)entry_vaddr |
                      (arch == LI_OBJ_ARCH_THUMBV7EM ? 1u : 0u));
    put_u32(eh + 28, 52);  /* 中文：e_phoff。 */
    put_u32(eh + 36, 0x05000000u); /* 中文：EF_ARM_EABI_VER5。 */
    put_u16(eh + 40, 52);  /* 中文：e_ehsize。 */
    put_u16(eh + 42, 32);  /* 中文：e_phentsize。 */
    put_u16(eh + 44, 1);   /* 中文：e_phnum。 */
    uint8_t *ph = image + 52;
    put_u32(ph + 0, 1);    /* 中文：PT_LOAD。 */
    put_u32(ph + 4, 0);    /* 中文：p_offset。 */
    put_u32(ph + 8, LINK_BASE_ELF32);
    put_u32(ph + 12, LINK_BASE_ELF32);
    put_u32(ph + 16, (uint32_t)total);
    put_u32(ph + 20, (uint32_t)total);
    put_u32(ph + 24, 5);   /* 中文：PF_R | PF_X。 */
    put_u32(ph + 28, 0x1000);
}

/* 中文：写出 Windows PE32+ 头（DOS stub + PE/COFF + Optional Header + .text 节）。
 *      入口 RVA 指向自研 main，返回 eax 由 Windows 启动 thunk 转为进程退出码。 */
/* English: Emit a Windows PE32+ header (DOS stub + PE/COFF + Optional Header + .text section).
 *      The entry RVA points at the self-built main; returning eax becomes the process exit code. */
static void write_pe32plus(uint8_t *image, size_t total, uint64_t entry_rva,
                           size_t merged_size, size_t code_area)
{
    uint8_t *dos = image;
    dos[0] = 'M';
    dos[1] = 'Z';
    put_u32(dos + 0x3C, 0x80u); /* 中文：e_lfanew。 / English: e_lfanew. */
    uint8_t *pe = image + 0x80;
    pe[0] = 'P';
    pe[1] = 'E';
    pe[2] = 0;
    pe[3] = 0;
    uint8_t *coff = pe + 4;
    put_u16(coff + 0, 0x8664u); /* 中文：IMAGE_FILE_MACHINE_AMD64。 / English: AMD64. */
    put_u16(coff + 2, 1);       /* 中文：节数。 / English: section count. */
    put_u32(coff + 4, 0);       /* 中文：TimeDateStamp=0 保证可复现。 / English: reproducible timestamp. */
    put_u32(coff + 8, 0);
    put_u32(coff + 12, 0);
    put_u16(coff + 16, 0xF0u);  /* 中文：PE32+ Optional Header 大小。 / English: PE32+ optional header size. */
    put_u16(coff + 18, 0x0022u); /* 中文：EXECUTABLE_IMAGE | LARGE_ADDRESS_AWARE。 */
    uint8_t *opt = coff + 20;
    put_u16(opt + 0, 0x20Bu);   /* 中文：PE32+ 魔数。 / English: PE32+ magic. */
    put_u32(opt + 4, (uint32_t)code_area); /* 中文：SizeOfCode。 / English: SizeOfCode. */
    put_u32(opt + 16, (uint32_t)entry_rva);
    put_u32(opt + 20, LINK_CODE_OFFSET); /* 中文：BaseOfCode。 / English: BaseOfCode. */
    put_u64(opt + 24, LINK_BASE_PE32PLUS); /* 中文：ImageBase。 / English: ImageBase. */
    put_u32(opt + 32, 0x1000); /* 中文：SectionAlignment。 / English: SectionAlignment. */
    put_u32(opt + 36, 0x200);  /* 中文：FileAlignment。 / English: FileAlignment. */
    put_u16(opt + 40, 6);      /* 中文：MajorOperatingSystemVersion。 */
    put_u16(opt + 48, 6);      /* 中文：MajorSubsystemVersion。 */
    put_u32(opt + 56, (uint32_t)((total + 0xFFFu) & ~(size_t)0xFFFu));
    put_u32(opt + 60, LINK_CODE_OFFSET); /* 中文：SizeOfHeaders。 / English: SizeOfHeaders. */
    put_u16(opt + 68, 3);      /* 中文：IMAGE_SUBSYSTEM_WINDOWS_CUI。 */
    put_u64(opt + 72, 0x100000u);  /* 中文：SizeOfStackReserve。 */
    put_u64(opt + 80, 0x1000u);    /* 中文：SizeOfStackCommit。 */
    put_u64(opt + 88, 0x100000u);  /* 中文：SizeOfHeapReserve。 */
    put_u64(opt + 96, 0x1000u);    /* 中文：SizeOfHeapCommit。 */
    put_u32(opt + 108, 16);    /* 中文：NumberOfRvaAndSizes。 */
    uint8_t *sec = opt + 0xF0;
    memcpy(sec, ".text", 6);
    put_u32(sec + 8, (uint32_t)merged_size);  /* 中文：VirtualSize。 */
    put_u32(sec + 12, LINK_CODE_OFFSET);      /* 中文：VirtualAddress。 */
    put_u32(sec + 16, (uint32_t)code_area);   /* 中文：SizeOfRawData。 */
    put_u32(sec + 20, LINK_CODE_OFFSET);      /* 中文：PointerToRawData。 */
    put_u32(sec + 36, 0x60000020u); /* 中文：CODE | EXECUTE | READ。 */
}

/* 中文：写出 Darwin Mach-O 64 头（__TEXT/__text 段 + LC_MAIN 入口）。 */
/* English: Emit a Darwin Mach-O 64 header (__TEXT/__text segment + LC_MAIN entry). */
static void write_macho64(uint8_t *image, size_t total, uint64_t entry_rva,
                          size_t merged_size, li_obj_arch arch)
{
    uint8_t *mh = image;
    put_u32(mh + 0, 0xFEEDFACFu); /* 中文：MH_MAGIC_64。 / English: MH_MAGIC_64. */
    put_u32(mh + 4, arch == LI_OBJ_ARCH_AARCH64 ? 0x0100000Cu : 0x01000007u);
    put_u32(mh + 8, arch == LI_OBJ_ARCH_AARCH64 ? 0u : 3u);
    put_u32(mh + 12, 2);          /* 中文：MH_EXECUTE。 / English: MH_EXECUTE. */
    put_u32(mh + 16, 2);          /* 中文：ncmds。 / English: ncmds. */
    put_u32(mh + 20, 152u + 24u); /* 中文：sizeofcmds。 / English: sizeofcmds. */
    put_u32(mh + 24, 0);
    put_u32(mh + 28, 0);
    uint8_t *seg = mh + 32;
    put_u32(seg + 0, 0x19u);      /* 中文：LC_SEGMENT_64。 / English: LC_SEGMENT_64. */
    put_u32(seg + 4, 152u);
    memcpy(seg + 8, "__TEXT", 7);
    put_u64(seg + 24, LINK_BASE_MACHO64); /* 中文：vmaddr。 / English: vmaddr. */
    put_u64(seg + 32, (uint64_t)((total + 0xFFFu) & ~(size_t)0xFFFu));
    put_u64(seg + 40, 0);         /* 中文：fileoff。 / English: fileoff. */
    put_u64(seg + 48, total);     /* 中文：filesize。 / English: filesize. */
    put_u32(seg + 56, 5);         /* 中文：maxprot = VM_PROT_READ|EXECUTE。 */
    put_u32(seg + 60, 5);         /* 中文：initprot。 */
    put_u32(seg + 64, 1);         /* 中文：nsects。 / English: nsects. */
    uint8_t *sect = seg + 72;
    memcpy(sect + 0, "__text", 7);
    memcpy(sect + 16, "__TEXT", 7);
    put_u64(sect + 32, LINK_BASE_MACHO64 + LINK_CODE_OFFSET);
    put_u64(sect + 40, merged_size);
    put_u32(sect + 48, LINK_CODE_OFFSET); /* 中文：offset。 / English: offset. */
    put_u32(sect + 52, 4);        /* 中文：align = 16。 / English: align = 16. */
    put_u32(sect + 64, 0x80000400u); /* 中文：PURE_INSTRUCTIONS|SOME_INSTRUCTIONS。 */
    uint8_t *main = seg + 152;
    put_u32(main + 0, 0x80000028u); /* 中文：LC_MAIN。 / English: LC_MAIN. */
    put_u32(main + 4, 24u);
    put_u64(main + 8, entry_rva); /* 中文：entryoff。 / English: entryoff. */
    put_u64(main + 16, 0);
}

bool li_link_objects(const li_object *const *objects, size_t count,
                     const char *entry_symbol, li_image *out)
{
    return li_link_objects_ex(objects, count, entry_symbol, LI_LINK_ELF64, out);
}

bool li_link_objects_ex(const li_object *const *objects, size_t count,
                        const char *entry_symbol, li_link_format format,
                        li_image *out)
{
    if (out == NULL) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    if (format != LI_LINK_ELF64 && format != LI_LINK_ELF32 &&
        format != LI_LINK_PE32PLUS && format != LI_LINK_MACHO64) {
        return false;
    }
    uint64_t base = format == LI_LINK_PE32PLUS ? LINK_BASE_PE32PLUS
                    : format == LI_LINK_MACHO64 ? LINK_BASE_MACHO64
                    : format == LI_LINK_ELF32 ? LINK_BASE_ELF32
                                              : LINK_BASE_ELF64;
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
    if (arch != LI_OBJ_ARCH_X86_64 && arch != LI_OBJ_ARCH_AARCH64 &&
        arch != LI_OBJ_ARCH_RISCV64 && arch != LI_OBJ_ARCH_ARMV7 &&
        arch != LI_OBJ_ARCH_THUMBV7EM) {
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
    size_t code_area = format == LI_LINK_PE32PLUS
                           ? align_up(merged_size, 0x200u)
                           : merged_size;
    if (code_area == SIZE_MAX || code_area > UINT32_MAX ||
        LINK_CODE_OFFSET > SIZE_MAX - code_area) {
        free(places);
        free(sym_tab);
        return false;
    }
    size_t total = LINK_CODE_OFFSET + code_area;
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
        sym_tab, sym_tab_cap, entry_symbol, strlen(entry_symbol), format);
    if (entry == NULL) {
        goto fail;
    }
    uint64_t entry_vaddr =
        base + LINK_CODE_OFFSET + places[entry->obj].pos +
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
            li_obj_reloc_kind expected =
                arch == LI_OBJ_ARCH_X86_64 ? LI_RELOC_X86_64_PC32
                : arch == LI_OBJ_ARCH_AARCH64 ? LI_RELOC_AARCH64_CALL26
                : arch == LI_OBJ_ARCH_RISCV64 ? LI_RELOC_RISCV64_JAL21
                : arch == LI_OBJ_ARCH_THUMBV7EM ? LI_RELOC_THUMB_BL22
                                              : LI_RELOC_ARMV7_CALL24;
            if (rel->kind != expected) {
                goto fail;
            }
            const li_obj_symbol *sym = &obj->symbols[rel->symbol];
            uint32_t target_offset = 0;
            if (sym->section == LI_OBJ_SEC_TEXT) {
                target_offset = (uint32_t)places[i].pos + sym->offset;
            } else if (sym->binding == LI_OBJ_BIND_GLOBAL) {
                const link_global_sym *def = link_sym_find(
                    sym_tab, sym_tab_cap, sym->name, sym->name_len, format);
                if (def == NULL) {
                    goto fail;
                }
                target_offset = (uint32_t)places[def->obj].pos +
                                objects[def->obj]->symbols[def->sym].offset;
            } else {
                goto fail;
            }
            size_t field_off = places[i].pos + rel->offset;
            uint64_t p_vaddr = base + LINK_CODE_OFFSET +
                               field_off;
            uint64_t s_vaddr = base + LINK_CODE_OFFSET +
                               target_offset;
            if (rel->kind == LI_RELOC_X86_64_PC32) {
                int64_t value = (int64_t)s_vaddr + rel->addend -
                                (int64_t)p_vaddr;
                if (value < INT32_MIN || value > INT32_MAX) {
                    goto fail;
                }
                put_u32(linked + field_off, (uint32_t)(int32_t)value);
            } else if (rel->kind == LI_RELOC_AARCH64_CALL26) {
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
            } else if (rel->kind == LI_RELOC_RISCV64_JAL21) {
                int64_t delta = (int64_t)s_vaddr + rel->addend -
                                (int64_t)p_vaddr;
                if ((delta & 3) != 0 ||
                    delta < -(1LL << 20) || delta > (1LL << 20) - 4) {
                    goto fail;
                }
                uint32_t imm = (uint32_t)delta;
                uint32_t encoded = ((imm >> 20) & 1u) << 31 |
                                   ((imm >> 1) & 0x3FFu) << 21 |
                                   ((imm >> 11) & 1u) << 20 |
                                   ((imm >> 12) & 0xFFu) << 12;
                uint32_t insn = get_u32(linked + field_off);
                insn = (insn & 0x00000FFFu) | encoded;
                put_u32(linked + field_off, insn);
            } else if (rel->kind == LI_RELOC_ARMV7_CALL24) {
                int64_t delta = (int64_t)s_vaddr + rel->addend -
                                (int64_t)p_vaddr;
                if ((delta & 3) != 0 ||
                    delta < -(1LL << 25) || delta > (1LL << 25) - 4) {
                    goto fail;
                }
                uint32_t insn = get_u32(linked + field_off);
                uint32_t imm24 = (uint32_t)((delta >> 2) & 0x00FFFFFFu);
                insn = (insn & 0xFF000000u) | imm24;
                put_u32(linked + field_off, insn);
            } else { /* LI_RELOC_THUMB_BL22: Thumb-2 BL, PC = P + 4 */
                int64_t delta = (int64_t)s_vaddr + rel->addend -
                                ((int64_t)p_vaddr + 4);
                if ((delta & 1) != 0 ||
                    delta < -(1LL << 24) || delta > (1LL << 24) - 2) {
                    goto fail;
                }
                uint32_t sbit = (uint32_t)((uint64_t)delta >> 24) & 1u;
                uint32_t i1 = (uint32_t)((uint64_t)delta >> 23) & 1u;
                uint32_t i2 = (uint32_t)((uint64_t)delta >> 22) & 1u;
                uint32_t j1 = (i1 ^ 1u) ^ sbit;
                uint32_t j2 = (i2 ^ 1u) ^ sbit;
                uint32_t imm10 = ((uint32_t)delta >> 12) & 0x3FFu;
                uint32_t imm11 = ((uint32_t)delta >> 1) & 0x7FFu;
                uint32_t hw1 = 0xF000u | (sbit << 10) | imm10;
                uint32_t hw2 = 0xD000u | (j1 << 13) | (j2 << 11) | imm11;
                put_u16(linked + field_off, (uint16_t)hw1);
                put_u16(linked + field_off + 2, (uint16_t)hw2);
            }
        }
    }

    free(places);
    places = NULL;

    uint64_t entry_rva = entry_vaddr - base;
    if (format == LI_LINK_ELF64) {
        write_elf64(image, total, entry_vaddr, arch);
    } else if (format == LI_LINK_ELF32) {
        write_elf32(image, total, entry_vaddr, arch);
    } else if (format == LI_LINK_PE32PLUS) {
        write_pe32plus(image, total, entry_rva, merged_size, code_area);
    } else {
        write_macho64(image, total, entry_rva, merged_size, arch);
    }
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
