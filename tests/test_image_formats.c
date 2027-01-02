/* 中文：自研链接器多格式输出单元测试（ELF64 / PE32+ / Mach-O 64，M6）。 */
/* English: Unit tests for self-built linker multi-format output (ELF64 / PE32+ / Mach-O 64, M6). */
#include "li/linker.h"
#include "li/object.h"

#include <stdio.h>
#include <string.h>

static int tests_run = 0;
static int tests_failed = 0;

#define CHECK(cond)                                                           \
    do {                                                                      \
        tests_run++;                                                          \
        if (!(cond)) {                                                        \
            tests_failed++;                                                   \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);   \
        }                                                                     \
    } while (0)

static uint16_t get_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t get_u64(const uint8_t *p)
{
    return (uint64_t)get_u32(p) | ((uint64_t)get_u32(p + 4) << 32);
}

int main(void)
{
    /* 中文：x86_64 最小对象：mov eax,42; ret。 */
    /* English: minimal x86_64 object: mov eax,42; ret. */
    const uint8_t x64_code[] = { 0xB8, 42, 0, 0, 0, 0xC3 };
    li_object obj;
    li_object_init(&obj, LI_OBJ_ARCH_X86_64);
    CHECK(li_object_append_text(&obj, x64_code, sizeof(x64_code)));
    CHECK(li_object_add_symbol(&obj, "main", 4, LI_OBJ_BIND_GLOBAL,
                               LI_OBJ_SEC_TEXT, 0) >= 0);
    const li_object *objs[1] = { &obj };
    li_image img;

    /* 中文：ELF64 头、入口虚拟地址与代码字节。 */
    /* English: ELF64 header, entry vaddr, and code bytes. */
    CHECK(li_link_objects_ex(objs, 1, "main", LI_LINK_ELF64, &img));
    CHECK(img.size >= 0x1000u + sizeof(x64_code));
    CHECK(memcmp(img.data, "\x7f""ELF", 4) == 0);
    CHECK(get_u16(img.data + 18) == 62);
    CHECK(get_u64(img.data + 24) == 0x400000u + 0x1000u);
    CHECK(memcmp(img.data + 0x1000, x64_code, sizeof(x64_code)) == 0);
    li_image_free(&img);

    /* 中文：PE32+ 头、ImageBase、入口 RVA 与 .text 节。 */
    /* English: PE32+ header, ImageBase, entry RVA, and .text section. */
    CHECK(li_link_objects_ex(objs, 1, "main", LI_LINK_PE32PLUS, &img));
    CHECK(img.size >= 0x1000u + 0x200u);
    CHECK(img.data[0] == 'M' && img.data[1] == 'Z');
    uint32_t lfanew = get_u32(img.data + 0x3C);
    CHECK(lfanew == 0x80u);
    CHECK(memcmp(img.data + lfanew, "PE\0\0", 4) == 0);
    uint8_t *coff = img.data + lfanew + 4;
    CHECK(get_u16(coff + 0) == 0x8664u);
    CHECK(get_u16(coff + 2) == 1);
    uint8_t *opt = coff + 20;
    CHECK(get_u16(opt + 0) == 0x20Bu);
    CHECK(get_u32(opt + 16) == 0x1000u);
    CHECK(get_u64(opt + 24) == 0x140000000u);
    uint8_t *sec = opt + 0xF0;
    CHECK(memcmp(sec, ".text", 6) == 0);
    CHECK(get_u32(sec + 12) == 0x1000u);
    CHECK(get_u32(sec + 20) == 0x1000u);
    CHECK(memcmp(img.data + 0x1000, x64_code, sizeof(x64_code)) == 0);
    li_image_free(&img);

    li_object_free(&obj);

    /* 中文：AArch64 Mach-O 64 头与 "_main" 符号修饰规则。 */
    /* English: AArch64 Mach-O 64 header and "_main" symbol-decoration rule. */
    const uint8_t aa64_code[] = { 0x40, 0x0A, 0x80, 0x52, 0xC0, 0x03, 0x5F, 0xD6 }; /* mov w0,#42; ret */
    li_object_init(&obj, LI_OBJ_ARCH_AARCH64);
    CHECK(li_object_append_text(&obj, aa64_code, sizeof(aa64_code)));
    CHECK(li_object_add_symbol(&obj, "main", 4, LI_OBJ_BIND_GLOBAL,
                               LI_OBJ_SEC_TEXT, 0) >= 0);
    CHECK(li_link_objects_ex(objs, 1, "_main", LI_LINK_MACHO64, &img));
    CHECK(get_u32(img.data + 0) == 0xFEEDFACFu);
    CHECK(get_u32(img.data + 4) == 0x0100000Cu);
    CHECK(get_u32(img.data + 12) == 2u);
    CHECK(get_u32(img.data + 16) == 2u);
    uint8_t *seg = img.data + 32;
    CHECK(get_u32(seg + 0) == 0x19u);
    CHECK(get_u64(seg + 24) == 0x100000000u);
    uint8_t *sect = seg + 72;
    CHECK(memcmp(sect, "__text", 7) == 0);
    CHECK(memcmp(sect + 16, "__TEXT", 7) == 0);
    CHECK(get_u64(sect + 32) == 0x100000000u + 0x1000u);
    CHECK(get_u32(sect + 48) == 0x1000u);
    uint8_t *lc_main = seg + 152;
    CHECK(get_u32(lc_main + 0) == 0x80000028u);
    CHECK(get_u64(lc_main + 8) == 0x1000u);
    CHECK(memcmp(img.data + 0x1000, aa64_code, sizeof(aa64_code)) == 0);
    li_image_free(&img);
    li_object_free(&obj);

    printf("test_image_formats: %d tests, %d failed\n", tests_run,
           tests_failed);
    return tests_failed != 0;
}
