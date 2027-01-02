/* 中文：AArch64 Linux 自研启动代码与最小运行时对象生成（M6）。
 * English: Self-built startup code and minimal runtime object emission for AArch64 Linux (M6). */
#include "li/aarch64.h"

#include <string.h>

bool li_aarch64_runtime_objects(const char *entry_name, size_t entry_len,
                                li_object *startup, li_object *runtime)
{
    if (entry_name == NULL || startup == NULL || runtime == NULL) {
        return false;
    }
    li_object_init(startup, LI_OBJ_ARCH_AARCH64);
    li_object_init(runtime, LI_OBJ_ARCH_AARCH64);

    /* 中文：_start：BL 入口函数（返回值已在 w0），BL li_rt_exit，再落入 BRK 陷阱。 */
    /* English: _start: BL the entry function (return value already in w0), BL li_rt_exit, then fall into a BRK trap. */
    static const uint32_t startup_code[] = {
        0x94000000u, /* 中文：bl 入口函数（重定位位于偏移 0，imm26 字段）。 / English: bl entry (reloc at offset 0, imm26 field). */
        0x94000000u, /* 中文：bl li_rt_exit（重定位位于偏移 4）。 / English: bl li_rt_exit (reloc at offset 4). */
        0xD4200000u  /* 中文：brk #0，不可达陷阱。 / English: brk #0, unreachable trap. */
    };
    /* 中文：li_rt_exit：Linux aarch64 exit_group（系统调用号 94，x8 传号，svc #0）；不返回时落入 BRK。 */
    /* English: li_rt_exit: Linux aarch64 exit_group (syscall number 94 in x8, svc #0); falls into BRK if it returns. */
    static const uint32_t runtime_code[] = {
        0xD2800BC8u, /* 中文：mov x8, #94（exit_group）。 / English: mov x8, #94 (exit_group). */
        0xD4000001u, /* 中文：svc #0。 / English: svc #0. */
        0xD4200000u  /* 中文：brk #0。 / English: brk #0. */
    };

    for (size_t i = 0; i < sizeof(startup_code) / 4u; i++) {
        uint8_t raw[4] = {
            (uint8_t)(startup_code[i] & 0xFFu),
            (uint8_t)((startup_code[i] >> 8) & 0xFFu),
            (uint8_t)((startup_code[i] >> 16) & 0xFFu),
            (uint8_t)((startup_code[i] >> 24) & 0xFFu)
        };
        if (!li_object_append_text(startup, raw, 4)) {
            li_object_free(startup);
            li_object_free(runtime);
            return false;
        }
    }
    for (size_t i = 0; i < sizeof(runtime_code) / 4u; i++) {
        uint8_t raw[4] = {
            (uint8_t)(runtime_code[i] & 0xFFu),
            (uint8_t)((runtime_code[i] >> 8) & 0xFFu),
            (uint8_t)((runtime_code[i] >> 16) & 0xFFu),
            (uint8_t)((runtime_code[i] >> 24) & 0xFFu)
        };
        if (!li_object_append_text(runtime, raw, 4)) {
            li_object_free(startup);
            li_object_free(runtime);
            return false;
        }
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
                            LI_RELOC_AARCH64_CALL26, 0) < 0 ||
        li_object_add_reloc(startup, 4, (uint32_t)exit_sym,
                            LI_RELOC_AARCH64_CALL26, 0) < 0) {
        li_object_free(startup);
        li_object_free(runtime);
        return false;
    }
    return true;
}
