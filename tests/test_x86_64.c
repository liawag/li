/* 中文：M4 x86_64 后端、自研目标格式、启动/运行时对象与自研链接器单元测试。 */
/* English: Unit tests for the M4 x86_64 backend, self-built object format, startup/runtime objects, and self-built linker. */
#include "li/base.h"
#include "li/ffi.h"
#include "li/ir.h"
#include "li/lexer.h"
#include "li/linker.h"
#include "li/object.h"
#include "li/parser.h"
#include "li/sema.h"
#include "li/x86_64.h"

#include <stdio.h>
#include <string.h>

static int tests_run = 0;
static int tests_failed = 0;

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
            tests_failed++;                                                    \
        }                                                                      \
    } while (0)

typedef struct {
    const char *src;
    li_lex_result lex;
    li_arena arena;
    li_parse_result parse;
    li_sema_result sema;
    li_ir_module module;
    bool arena_ready;
    bool sema_ran;
    bool ir_ran;
    bool lower_ok;
} fixture;

static bool fixture_init(fixture *f, const char *src)
{
    memset(f, 0, sizeof(*f));
    f->src = src;
    if (!li_lex(src, strlen(src), &f->lex) || f->lex.diag_count != 0) {
        return false;
    }
    if (!li_arena_init(&f->arena, 4096)) {
        return false;
    }
    f->arena_ready = true;
    if (!li_parse(src, f->lex.tokens, f->lex.token_count, &f->arena,
                  &f->parse) ||
        f->parse.diag_count != 0) {
        return false;
    }
    if (!li_sema(&f->parse.program, &f->sema) || f->sema.diag_count != 0) {
        return false;
    }
    f->sema_ran = true;
    f->lower_ok = li_ir_lower(&f->parse.program, f->sema.entry_fn,
                              &f->arena, &f->module);
    f->ir_ran = true;
    return f->lower_ok && !f->module.oom;
}

static void fixture_free(fixture *f)
{
    if (f->sema_ran) {
        li_sema_result_free(&f->sema);
    }
    li_parse_result_free(&f->parse);
    if (f->arena_ready) {
        li_arena_destroy(&f->arena);
    }
    li_lex_result_free(&f->lex);
}

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t rd64(const uint8_t *p)
{
    return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32);
}

static void test_object_roundtrip(void)
{
    tests_run++;
    li_object obj;
    li_object_init(&obj, LI_OBJ_ARCH_X86_64);
    const uint8_t code[] = {0x31, 0xED, 0xE8, 0x00, 0x00, 0x00, 0x00};
    CHECK(li_object_append_text(&obj, code, sizeof(code)));
    CHECK(li_object_append_byte(&obj, 0x90));
    CHECK(obj.text.len == sizeof(code) + 1);
    int s0 = li_object_add_symbol(&obj, "_start", 6, LI_OBJ_BIND_GLOBAL,
                                  LI_OBJ_SEC_TEXT, 0);
    int s1 = li_object_add_symbol(&obj, "main", 4, LI_OBJ_BIND_GLOBAL,
                                  LI_OBJ_SEC_UNDEFINED, 0);
    int s2 = li_object_add_symbol(&obj, "local", 5, LI_OBJ_BIND_LOCAL,
                                  LI_OBJ_SEC_TEXT, 4);
    CHECK(s0 == 0 && s1 == 1 && s2 == 2);
    CHECK(li_object_find_symbol(&obj, "_start", 6) == 0);
    CHECK(li_object_find_symbol(&obj, "main", 4) == 1);
    CHECK(li_object_find_symbol(&obj, "missing", 7) == -1);
    CHECK(li_object_add_reloc(&obj, 3, 1, LI_RELOC_X86_64_PC32, -4) == 0);

    li_buf encoded;
    li_buf_init(&encoded);
    CHECK(li_object_encode(&obj, &encoded));
    CHECK(encoded.len > 32);
    static const uint8_t magic[8] = {'L', 'I', 'O', 'B', 'J', '1', 0, 0};
    CHECK(encoded.len >= 8 && memcmp(encoded.data, magic, 8) == 0);
    CHECK(rd32(encoded.data + 8) == 1);
    CHECK(rd32(encoded.data + 12) == (uint32_t)LI_OBJ_ARCH_X86_64);
    CHECK(rd32(encoded.data + 16) == obj.text.len);
    CHECK(rd32(encoded.data + 20) == 3);
    CHECK(rd32(encoded.data + 24) == 1);

    li_object decoded;
    CHECK(li_object_decode(encoded.data, encoded.len, &decoded));
    CHECK(decoded.arch == LI_OBJ_ARCH_X86_64);
    CHECK(decoded.text.len == obj.text.len);
    CHECK(decoded.text.len == 0 ||
          memcmp(decoded.text.data, obj.text.data, decoded.text.len) == 0);
    CHECK(decoded.symbol_count == 3);
    CHECK(decoded.reloc_count == 1);
    if (decoded.symbol_count == 3 && decoded.reloc_count == 1) {
        CHECK(decoded.symbols[0].binding == LI_OBJ_BIND_GLOBAL);
        CHECK(decoded.symbols[0].section == LI_OBJ_SEC_TEXT);
        CHECK(decoded.symbols[0].name_len == 6);
        CHECK(memcmp(decoded.symbols[0].name, "_start", 6) == 0);
        CHECK(decoded.symbols[1].section == LI_OBJ_SEC_UNDEFINED);
        CHECK(decoded.symbols[2].binding == LI_OBJ_BIND_LOCAL);
        CHECK(decoded.symbols[2].offset == 4);
        CHECK(decoded.relocs[0].offset == 3);
        CHECK(decoded.relocs[0].symbol == 1);
        CHECK(decoded.relocs[0].kind == LI_RELOC_X86_64_PC32);
        CHECK(decoded.relocs[0].addend == -4);
    }
    li_object_free(&decoded);
    li_buf_free(&encoded);
    li_object_free(&obj);
}

static void test_object_validation(void)
{
    tests_run++;
    li_object obj;
    li_object_init(&obj, LI_OBJ_ARCH_X86_64);
    const uint8_t code[] = {0xE8, 0x00, 0x00, 0x00};
    CHECK(li_object_append_text(&obj, code, sizeof(code)));
    CHECK(li_object_add_symbol(&obj, "main", 4, LI_OBJ_BIND_GLOBAL,
                               LI_OBJ_SEC_TEXT, 0) == 0);
    CHECK(li_object_add_reloc(&obj, 0, 0, LI_RELOC_X86_64_PC32, -4) == 0);
    li_buf encoded;
    li_buf_init(&encoded);
    CHECK(li_object_encode(&obj, &encoded));
    CHECK(encoded.len == 72);

    uint8_t bad[80];
    li_object decoded;
    memset(bad, 0, sizeof(bad));
    memcpy(bad, encoded.data, encoded.len);
    CHECK(!li_object_decode(NULL, encoded.len, &decoded));
    CHECK(!li_object_decode(encoded.data, 31, &decoded));

    bad[0] ^= 1u;
    CHECK(!li_object_decode(bad, encoded.len, &decoded));
    memcpy(bad, encoded.data, encoded.len);
    bad[8] = 2;
    CHECK(!li_object_decode(bad, encoded.len, &decoded));
    memcpy(bad, encoded.data, encoded.len);
    bad[12] = 99; /* 中文：未知架构；1..4 依次为 x86_64/aarch64/riscv64/armv7。 / English: unknown arch; 1..4 are x86_64/aarch64/riscv64/armv7. */
    CHECK(!li_object_decode(bad, encoded.len, &decoded));
    memcpy(bad, encoded.data, encoded.len);
    bad[28] = 1;
    CHECK(!li_object_decode(bad, encoded.len, &decoded));

    /* 中文：符号名长度越界、绑定/节非法。 / English: symbol name length out of bounds and invalid binding/section. */
    memcpy(bad, encoded.data, encoded.len);
    bad[36] = 0xFF;
    bad[37] = 0x0F;
    CHECK(!li_object_decode(bad, encoded.len, &decoded));
    memcpy(bad, encoded.data, encoded.len);
    bad[44] = 7;
    CHECK(!li_object_decode(bad, encoded.len, &decoded));
    memcpy(bad, encoded.data, encoded.len);
    bad[48] = 9;
    CHECK(!li_object_decode(bad, encoded.len, &decoded));

    /* 中文：符号下标越界、重定位种类非法、重定位偏移越界、尾部多余字节。 */
    /* English: out-of-range symbol index, invalid relocation kind, relocation offset out of bounds, and trailing bytes. */
    memcpy(bad, encoded.data, encoded.len);
    bad[60] = 1;
    CHECK(!li_object_decode(bad, encoded.len, &decoded));
    memcpy(bad, encoded.data, encoded.len);
    bad[64] = 99;
    CHECK(!li_object_decode(bad, encoded.len, &decoded));
    memcpy(bad, encoded.data, encoded.len);
    bad[56] = 4;
    CHECK(!li_object_decode(bad, encoded.len, &decoded));
    memcpy(bad, encoded.data, encoded.len);
    bad[encoded.len] = 0;
    CHECK(!li_object_decode(bad, encoded.len + 1, &decoded));

    li_buf_free(&encoded);
    li_object_free(&obj);

    /* 中文：非法绑定/节/重定位类型在构造阶段即被拒绝；非法对象无法序列化。 */
    /* English: Invalid bindings/sections/relocation kinds are rejected at construction; invalid objects cannot be serialized. */
    li_object bad_obj;
    li_object_init(&bad_obj, LI_OBJ_ARCH_X86_64);
    CHECK(li_object_append_byte(&bad_obj, 0x90));
    CHECK(li_object_add_symbol(&bad_obj, "x", 1, (li_obj_binding)9,
                               LI_OBJ_SEC_TEXT, 0) == -1);
    CHECK(li_object_add_symbol(&bad_obj, "x", 1, LI_OBJ_BIND_GLOBAL,
                               9, 0) == -1);
    CHECK(li_object_add_symbol(&bad_obj, "x", 1, LI_OBJ_BIND_GLOBAL,
                               LI_OBJ_SEC_TEXT, 1) == 0);
    CHECK(li_object_add_reloc(&bad_obj, 0, 99, LI_RELOC_X86_64_PC32,
                              -4) == 0);
    li_buf bad_out;
    li_buf_init(&bad_out);
    CHECK(!li_object_encode(&bad_obj, &bad_out));
    li_buf_free(&bad_out);
    li_object_free(&bad_obj);

    li_object bad_kind;
    li_object_init(&bad_kind, LI_OBJ_ARCH_X86_64);
    CHECK(li_object_append_byte(&bad_kind, 0x90));
    CHECK(li_object_add_reloc(&bad_kind, 0, 0, (li_obj_reloc_kind)7, 0) == -1);
    li_object_free(&bad_kind);
}

static void test_codegen_object(void)
{
    tests_run++;
    fixture f;
    CHECK(fixture_init(&f,
                       "@entry(main)\n"
                       "pub fn main() -> i32 { return add(20, 22); }\n"
                       "priv fn add(a: i32, b: i32) -> i32 { return a + b; }\n"));
    if (f.lower_ok) {
        CHECK(!f.module.unsupported);
        li_object obj;
        CHECK(li_x86_64_codegen_object(&f.parse.program, &f.module, &obj));
        CHECK(obj.arch == LI_OBJ_ARCH_X86_64);
        CHECK(obj.text.len != 0);
        /* 中文：内部项符号按 M7 版本化修饰（入口保留源名）；通过 FFI 符号规则解析对象表。 */
        /* English: Internal item symbols use M7 versioned mangling (entry keeps its source name); resolve the object table via the FFI symbol rules. */
        char main_name[128];
        char add_name[128];
        main_name[0] = '\0';
        add_name[0] = '\0';
        for (size_t i = 0; i < f.parse.program.fn_count; i++) {
            const li_fn *fn = &f.parse.program.fns[i];
            if (fn->len == 4 && memcmp(fn->name, "main", 4) == 0) {
                li_ffi_fn_symbol(fn, main_name, sizeof(main_name));
            } else if (fn->len == 3 && memcmp(fn->name, "add", 3) == 0) {
                li_ffi_fn_symbol(fn, add_name, sizeof(add_name));
            }
        }
        int main_sym = li_object_find_symbol(&obj, main_name,
                                             strlen(main_name));
        int add_sym = li_object_find_symbol(&obj, add_name,
                                            strlen(add_name));
        CHECK(strcmp(main_name, "main") == 0);
        CHECK(strncmp(add_name, "_LI1_", 5) == 0);
        CHECK(main_sym >= 0 && add_sym >= 0);
        if (main_sym >= 0 && add_sym >= 0) {
            CHECK(obj.symbols[main_sym].binding == LI_OBJ_BIND_GLOBAL);
            CHECK(obj.symbols[main_sym].section == LI_OBJ_SEC_TEXT);
            CHECK(obj.symbols[add_sym].section == LI_OBJ_SEC_TEXT);
            CHECK((obj.symbols[main_sym].offset % 16u) == 0);
            CHECK((obj.symbols[add_sym].offset % 16u) == 0);
            CHECK(obj.symbols[main_sym].offset < obj.text.len);
            CHECK(obj.symbols[add_sym].offset < obj.text.len);
        }
        CHECK(obj.reloc_count >= 1);
        for (size_t i = 0; i < obj.reloc_count; i++) {
            CHECK(obj.relocs[i].kind == LI_RELOC_X86_64_PC32);
            CHECK(obj.relocs[i].addend == -4);
            CHECK(obj.relocs[i].symbol < obj.symbol_count);
            CHECK(obj.relocs[i].offset + 4 <= obj.text.len);
        }
        li_buf encoded;
        li_buf_init(&encoded);
        CHECK(li_object_encode(&obj, &encoded));
        li_object decoded;
        CHECK(li_object_decode(encoded.data, encoded.len, &decoded));
        CHECK(decoded.arch == obj.arch);
        CHECK(decoded.text.len == obj.text.len);
        CHECK(decoded.text.len == 0 ||
              memcmp(decoded.text.data, obj.text.data, decoded.text.len) == 0);
        CHECK(decoded.reloc_count == obj.reloc_count);
        li_object_free(&decoded);
        li_buf_free(&encoded);
        li_object_free(&obj);
    }
    fixture_free(&f);

    tests_run++;
    fixture uf;
    CHECK(fixture_init(&uf,
                       "@entry(main)\n"
                       "pub fn main() -> i32 {\n"
                       "    let x: f64 = 1.5;\n"
                       "    return 0;\n"
                       "}\n"));
    if (uf.lower_ok) {
        CHECK(!uf.module.unsupported);
        li_object obj;
        CHECK(li_x86_64_codegen_object(&uf.parse.program, &uf.module, &obj));
        li_object_free(&obj);
    }
    fixture_free(&uf);
}

static void test_runtime_objects(void)
{
    tests_run++;
    li_object startup;
    li_object runtime;
    CHECK(li_x86_64_runtime_objects("main", 4, &startup, &runtime));
    const uint8_t expected_startup[] = {
        0x31, 0xED,
        0xE8, 0x00, 0x00, 0x00, 0x00,
        0x89, 0xC7,
        0xE8, 0x00, 0x00, 0x00, 0x00,
        0x0F, 0x0B
    };
    const uint8_t expected_runtime[] = {
        0xB8, 0xE7, 0x00, 0x00, 0x00,
        0x0F, 0x05,
        0x0F, 0x0B
    };
    CHECK(startup.arch == LI_OBJ_ARCH_X86_64);
    CHECK(runtime.arch == LI_OBJ_ARCH_X86_64);
    CHECK(startup.text.len == sizeof(expected_startup));
    CHECK(runtime.text.len == sizeof(expected_runtime));
    if (startup.text.len == sizeof(expected_startup)) {
        CHECK(memcmp(startup.text.data, expected_startup,
                     sizeof(expected_startup)) == 0);
    }
    if (runtime.text.len == sizeof(expected_runtime)) {
        CHECK(memcmp(runtime.text.data, expected_runtime,
                     sizeof(expected_runtime)) == 0);
    }
    int start_sym = li_object_find_symbol(&startup, "_start", 6);
    int entry_sym = li_object_find_symbol(&startup, "main", 4);
    int exit_sym = li_object_find_symbol(&startup, "li_rt_exit", 10);
    int rt_exit = li_object_find_symbol(&runtime, "li_rt_exit", 10);
    CHECK(start_sym >= 0 && entry_sym >= 0 && exit_sym >= 0 && rt_exit >= 0);
    if (start_sym >= 0 && entry_sym >= 0 && exit_sym >= 0) {
        CHECK(startup.symbols[start_sym].binding == LI_OBJ_BIND_GLOBAL);
        CHECK(startup.symbols[start_sym].section == LI_OBJ_SEC_TEXT);
        CHECK(startup.symbols[entry_sym].section == LI_OBJ_SEC_UNDEFINED);
        CHECK(startup.symbols[exit_sym].section == LI_OBJ_SEC_UNDEFINED);
    }
    if (rt_exit >= 0) {
        CHECK(runtime.symbols[rt_exit].binding == LI_OBJ_BIND_GLOBAL);
        CHECK(runtime.symbols[rt_exit].section == LI_OBJ_SEC_TEXT);
        CHECK(runtime.symbols[rt_exit].offset == 0);
    }
    CHECK(startup.reloc_count == 2);
    if (startup.reloc_count == 2 && entry_sym >= 0 && exit_sym >= 0) {
        CHECK(startup.relocs[0].offset == 3);
        CHECK(startup.relocs[0].symbol == (uint32_t)entry_sym);
        CHECK(startup.relocs[0].kind == LI_RELOC_X86_64_PC32);
        CHECK(startup.relocs[0].addend == -4);
        CHECK(startup.relocs[1].offset == 10);
        CHECK(startup.relocs[1].symbol == (uint32_t)exit_sym);
        CHECK(startup.relocs[1].kind == LI_RELOC_X86_64_PC32);
        CHECK(startup.relocs[1].addend == -4);
    }
    li_object_free(&startup);
    li_object_free(&runtime);
}

static void test_linker_image(void)
{
    tests_run++;
    fixture f;
    CHECK(fixture_init(&f,
                       "@entry(main)\n"
                       "pub fn main() -> i32 { return 42; }\n"));
    if (!f.lower_ok) {
        fixture_free(&f);
        return;
    }
    li_object program_obj;
    li_object startup;
    li_object runtime;
    li_object_init(&program_obj, LI_OBJ_ARCH_X86_64);
    CHECK(li_x86_64_codegen_object(&f.parse.program, &f.module, &program_obj));
    CHECK(li_x86_64_runtime_objects("main", 4, &startup, &runtime));

    const li_object *objects[3] = {&startup, &program_obj, &runtime};
    li_image image;
    CHECK(li_link_objects(objects, 3, "_start", &image));
    CHECK(image.size > 0x1000u);
    if (image.size > 0x1000u) {
        const uint8_t *bytes = image.data;
        CHECK(bytes[0] == 0x7F && bytes[1] == 'E' && bytes[2] == 'L' &&
              bytes[3] == 'F');
        CHECK(bytes[4] == 2 && bytes[5] == 1 && bytes[6] == 1);
        CHECK(rd16(bytes + 16) == 2);  /* 中文：ET_EXEC。 / English: ET_EXEC. */
        CHECK(rd16(bytes + 18) == 62); /* 中文：EM_X86_64。 / English: EM_X86_64. */
        CHECK(rd64(bytes + 24) == 0x401000u);
        CHECK(rd64(bytes + 32) == 64u);
        CHECK(rd64(bytes + 40) == 0);
        CHECK(rd16(bytes + 52) == 64);
        CHECK(rd16(bytes + 54) == 56);
        CHECK(rd16(bytes + 56) == 1);

        const uint8_t *ph = bytes + 64;
        CHECK(rd32(ph + 0) == 1); /* 中文：PT_LOAD。 / English: PT_LOAD. */
        CHECK(rd32(ph + 4) == 5); /* 中文：PF_R | PF_X。 / English: PF_R | PF_X. */
        CHECK(rd64(ph + 8) == 0);
        CHECK(rd64(ph + 16) == 0x400000u);
        CHECK(rd64(ph + 24) == 0x400000u);
        CHECK(rd64(ph + 32) == (uint64_t)image.size);
        CHECK(rd64(ph + 40) == (uint64_t)image.size);
        CHECK(rd64(ph + 48) == 0x1000u);

        const uint8_t *code = bytes + 0x1000;
        CHECK(code[0] == 0x31 && code[1] == 0xED);
        CHECK(code[2] == 0xE8);
        int32_t entry_disp = (int32_t)rd32(code + 3);
        /* 中文：入口对象位于启动对象之后的偏移 16。 / English: the entry object is placed at offset 16 after the startup object. */
        CHECK(entry_disp == 9);
        CHECK(code[7] == 0x89 && code[8] == 0xC7);
        CHECK(code[9] == 0xE8);
        int32_t exit_disp = (int32_t)rd32(code + 10);
        uint32_t runtime_offset =
            (uint32_t)((startup.text.len + program_obj.text.len + 15u) &
                       ~(size_t)15u);
        CHECK(exit_disp == (int32_t)runtime_offset - 14);
        CHECK(code[14] == 0x0F && code[15] == 0x0B);
        /* 中文：程序入口函数序言 push rbp。 / English: program entry function prologue push rbp. */
        CHECK(code[16] == 0x55);
        CHECK(code[runtime_offset + 0] == 0xB8);
        CHECK(code[runtime_offset + 1] == 0xE7);
        CHECK(code[runtime_offset + 5] == 0x0F);
        CHECK(code[runtime_offset + 6] == 0x05);
    }
    li_image_free(&image);

    /* 中文：链接器拒绝空对象、架构不一致、缺少入口与未定义符号。 */
    /* English: Linker rejects null objects, architecture mismatch, missing entry, and undefined symbols. */
    li_object aarch64_obj;
    li_object_init(&aarch64_obj, LI_OBJ_ARCH_AARCH64);
    CHECK(li_object_append_byte(&aarch64_obj, 0x00));
    const li_object *mixed[2] = {&startup, &aarch64_obj};
    CHECK(!li_link_objects(mixed, 2, "_start", &image));
    const li_object *nulls[2] = {NULL, &startup};
    CHECK(!li_link_objects(nulls, 2, "_start", &image));
    const li_object *no_entry[1] = {&program_obj};
    CHECK(!li_link_objects(no_entry, 1, "_start", &image));
    const li_object *no_runtime[2] = {&startup, &program_obj};
    CHECK(!li_link_objects(no_runtime, 2, "_start", &image));
    const li_object *dup_start[2] = {&startup, &startup};
    CHECK(!li_link_objects(dup_start, 2, "_start", &image));

    /* 中文：链接器拒绝定义在 .text 末尾之外的符号及与架构不符的重定位。 */
    /* English: The linker rejects a defined symbol at/outside the end of .text and a mismatched relocation kind. */
    li_object bad_sym;
    li_object_init(&bad_sym, LI_OBJ_ARCH_X86_64);
    CHECK(li_object_append_byte(&bad_sym, 0x90));
    CHECK(li_object_add_symbol(&bad_sym, "_start", 6, LI_OBJ_BIND_GLOBAL,
                               LI_OBJ_SEC_TEXT, 1) == 0);
    const li_object *bad_sym_objs[1] = {&bad_sym};
    CHECK(!li_link_objects(bad_sym_objs, 1, "_start", &image));
    li_object_free(&bad_sym);

    li_object bad_reloc;
    li_object_init(&bad_reloc, LI_OBJ_ARCH_X86_64);
    CHECK(li_object_append_text(&bad_reloc, (const uint8_t *)"\0\0\0\0",
                                4));
    CHECK(li_object_add_symbol(&bad_reloc, "_start", 6, LI_OBJ_BIND_GLOBAL,
                               LI_OBJ_SEC_TEXT, 0) == 0);
    CHECK(li_object_add_reloc(&bad_reloc, 0, 0,
                              LI_RELOC_AARCH64_CALL26, 0) == 0);
    const li_object *bad_reloc_objs[1] = {&bad_reloc};
    CHECK(!li_link_objects(bad_reloc_objs, 1, "_start", &image));
    li_object_free(&bad_reloc);

    li_object_free(&aarch64_obj);
    li_object_free(&startup);
    li_object_free(&program_obj);
    li_object_free(&runtime);
    fixture_free(&f);
}

int main(void)
{
    test_object_roundtrip();
    test_object_validation();
    test_codegen_object();
    test_runtime_objects();
    test_linker_image();
    printf("%d tests, %d failed\n", tests_run, tests_failed);
    return tests_failed == 0 ? 0 : 1;
}
