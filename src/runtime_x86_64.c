/* 中文：x86_64 Linux 自研启动代码与最小运行时对象生成。 */
/* English: Self-built startup code and minimal runtime object emission for x86_64 Linux. */
#include "li/x86_64.h"

#include <string.h>

bool li_x86_64_runtime_objects(const char *entry_name, size_t entry_len,
                               li_object *startup, li_object *runtime)
{
    return li_x86_64_runtime_objects_ex(entry_name, entry_len, startup,
                                        runtime, 231u);
}

bool li_x86_64_runtime_objects_ex(const char *entry_name, size_t entry_len,
                                  li_object *startup, li_object *runtime,
                                  uint32_t exit_syscall)
{
    if (exit_syscall > 0xFFFFFFu) {
        return false;
    }
    if (entry_name == NULL || startup == NULL || runtime == NULL) {
        return false;
    }
    li_object_init(startup, LI_OBJ_ARCH_X86_64);
    li_object_init(runtime, LI_OBJ_ARCH_X86_64);

    /* 中文：_start：清空 ebp，调用入口函数，将返回值移入 edi，再调用最小运行时退出封装。 */
    /* English: _start: clear ebp, call the entry function, move its return value into edi, then call the minimal runtime exit wrapper. */
    static const uint8_t startup_code[] = {
        0x31, 0xED,             /* 中文：xor ebp, ebp。 / English: xor ebp, ebp. */
        0xE8, 0x00, 0x00, 0x00, 0x00, /* 中文：call rel32 入口函数（重定位位于偏移 3）。 / English: call rel32 entry (reloc at 3). */
        0x89, 0xC7,             /* 中文：mov edi, eax，入口返回值作为退出码。 / English: mov edi, eax, entry return value as exit code. */
        0xE8, 0x00, 0x00, 0x00, 0x00, /* 中文：call rel32 li_rt_exit（重定位位于偏移 10）。 / English: call rel32 li_rt_exit (reloc at 10). */
        0x0F, 0x0B              /* 中文：ud2，不可达陷阱。 / English: ud2, unreachable trap. */
    };
    /* 中文：li_rt_exit：Linux x86_64 exit_group（系统调用号 231）封装；syscall 不返回时落入 ud2。 */
    /* English: li_rt_exit: Linux x86_64 exit_group (syscall number 231) wrapper; falls into ud2 if syscall returns. */
    uint8_t runtime_code[] = {
        0xB8, (uint8_t)(exit_syscall & 0xFFu),
        (uint8_t)((exit_syscall >> 8) & 0xFFu),
        (uint8_t)((exit_syscall >> 16) & 0xFFu),
        (uint8_t)((exit_syscall >> 24) & 0xFFu), /* 中文：mov eax, exit_syscall。 */
        0x0F, 0x05,                   /* 中文：syscall。 / English: syscall. */
        0x0F, 0x0B                    /* 中文：ud2。 / English: ud2. */
    };

    if (!li_object_append_text(startup, startup_code,
                               sizeof(startup_code)) ||
        !li_object_append_text(runtime, runtime_code,
                               sizeof(runtime_code))) {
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
        li_object_add_reloc(startup, 3, (uint32_t)entry_sym,
                            LI_RELOC_X86_64_PC32, -4) < 0 ||
        li_object_add_reloc(startup, 10, (uint32_t)exit_sym,
                            LI_RELOC_X86_64_PC32, -4) < 0) {
        li_object_free(startup);
        li_object_free(runtime);
        return false;
    }
    return true;
}
