/* 中文：RISC-V Linux 自研启动代码与最小运行时对象生成（M6）。
 * English: Self-built startup code and minimal runtime object emission for RISC-V Linux (M6). */
#include "li/riscv64.h"

#include <string.h>

static bool emit_words(li_object *obj, const uint32_t *words, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        uint8_t raw[4] = {
            (uint8_t)(words[i] & 0xFFu),
            (uint8_t)((words[i] >> 8) & 0xFFu),
            (uint8_t)((words[i] >> 16) & 0xFFu),
            (uint8_t)((words[i] >> 24) & 0xFFu)
        };
        if (!li_object_append_text(obj, raw, 4)) {
            return false;
        }
    }
    return true;
}

bool li_riscv64_runtime_objects(const char *entry_name, size_t entry_len,
                                li_object *startup, li_object *runtime)
{
    if (entry_name == NULL || startup == NULL || runtime == NULL) {
        return false;
    }
    li_object_init(startup, LI_OBJ_ARCH_RISCV64);
    li_object_init(runtime, LI_OBJ_ARCH_RISCV64);

    /* 中文：_start：JAL ra,入口（a0 保留返回值）；JAL ra,li_rt_exit；EBREAK 陷阱。 */
    /* English: _start: JAL ra,entry (a0 holds the return value); JAL ra,li_rt_exit; EBREAK trap. */
    static const uint32_t startup_code[] = {
        0x000000EFu, /* JAL ra, 0（重定位偏移 0，J-type imm21） */
        0x000000EFu, /* JAL ra, 0（重定位偏移 4） */
        0x00100073u  /* EBREAK */
    };
    /* 中文：li_rt_exit：Linux riscv64 exit_group（号 94，a7 传号，ECALL）。 */
    /* English: li_rt_exit: Linux riscv64 exit_group (number 94 in a7, ECALL). */
    static const uint32_t runtime_code[] = {
        0x05E00893u, /* ADDI a7, x0, 94 */
        0x00000073u, /* ECALL */
        0x00100073u  /* EBREAK */
    };
    if (!emit_words(startup, startup_code,
                    sizeof(startup_code) / sizeof(startup_code[0])) ||
        !emit_words(runtime, runtime_code,
                    sizeof(runtime_code) / sizeof(runtime_code[0]))) {
        li_object_free(startup);
        li_object_free(runtime);
        return false;
    }
    int start_sym = li_object_add_symbol(startup, "_start", 6,
                                         LI_OBJ_BIND_GLOBAL,
                                         LI_OBJ_SEC_TEXT, 0);
    int entry_sym = li_object_add_symbol(startup, entry_name, entry_len,
                                         LI_OBJ_BIND_GLOBAL,
                                         LI_OBJ_SEC_UNDEFINED, 0);
    int exit_sym = li_object_add_symbol(startup, "li_rt_exit", 10,
                                        LI_OBJ_BIND_GLOBAL,
                                        LI_OBJ_SEC_UNDEFINED, 0);
    int runtime_exit_sym = li_object_add_symbol(runtime, "li_rt_exit", 10,
                                                LI_OBJ_BIND_GLOBAL,
                                                LI_OBJ_SEC_TEXT, 0);
    if (start_sym < 0 || entry_sym < 0 || exit_sym < 0 ||
        runtime_exit_sym < 0 ||
        li_object_add_reloc(startup, 0, (uint32_t)entry_sym,
                            LI_RELOC_RISCV64_JAL21, 0) < 0 ||
        li_object_add_reloc(startup, 4, (uint32_t)exit_sym,
                            LI_RELOC_RISCV64_JAL21, 0) < 0) {
        li_object_free(startup);
        li_object_free(runtime);
        return false;
    }
    return true;
}

bool li_riscv64_runtime_objects_bare(const char *entry_name, size_t entry_len,
                                     li_object *startup, li_object *runtime)
{
    if (entry_name == NULL || startup == NULL || runtime == NULL) {
        return false;
    }
    li_object_init(startup, LI_OBJ_ARCH_RISCV64);
    li_object_init(runtime, LI_OBJ_ARCH_RISCV64);
    static const uint32_t startup_code[] = {
        0x000000EFu, /* JAL ra, 入口（重定位偏移 0） */
        0x00100073u  /* EBREAK（panic=abort 陷阱，LI-TARGET-0003） */
    };
    if (!emit_words(startup, startup_code,
                    sizeof(startup_code) / sizeof(startup_code[0]))) {
        li_object_free(startup);
        li_object_free(runtime);
        return false;
    }
    int start_sym = li_object_add_symbol(startup, "_start", 6,
                                         LI_OBJ_BIND_GLOBAL,
                                         LI_OBJ_SEC_TEXT, 0);
    int entry_sym = li_object_add_symbol(startup, entry_name, entry_len,
                                         LI_OBJ_BIND_GLOBAL,
                                         LI_OBJ_SEC_UNDEFINED, 0);
    if (start_sym < 0 || entry_sym < 0 ||
        li_object_add_reloc(startup, 0, (uint32_t)entry_sym,
                            LI_RELOC_RISCV64_JAL21, 0) < 0) {
        li_object_free(startup);
        li_object_free(runtime);
        return false;
    }
    return true;
}
