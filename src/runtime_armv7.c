/* 中文：ARMv7 Linux 自研启动代码与最小运行时对象生成（M6）。
 *      含纯寄存器恢复除法 li_rt_idiv / li_rt_imod，不依赖系统 libgcc/libc。
 * English: Self-built startup code and minimal runtime object emission for ARMv7 Linux (M6).
 *      Includes register-only restoring division li_rt_idiv / li_rt_imod, with no
 *      libgcc/libc dependency. */
#include "li/armv7.h"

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

/* 中文：发射 32 位有符号除法/取模（逐位恢复除法，仅用 r0-r3/r12，不破坏被调用者保存寄存器）。
 *      参数 a 在 [sp,#8]、b 在 [sp,#16]，结果 r0。除数为 0 时 BKPT 陷阱（LI-PANIC-0002）。
 *      算法：把被除数左移进 64 位（r2:r0）高半部逐位试减，32 轮后 r0=商、r2=余；
 *      符号位记录在 r3（bit0=a 符号，bit1=b 符号），最终按 C 截断语义修正。
 * English: Emit 32-bit signed div/mod (bitwise restoring division using only r0-r3/r12,
 *      preserving callee-saved registers). a at [sp,#8], b at [sp,#16], result in r0.
 *      Divide-by-zero traps via BKPT (LI-PANIC-0002). Algorithm: shift the dividend into
 *      the 64-bit pair (r2:r0) and trial-subtract for 32 rounds; afterwards r0=quotient,
 *      r2=remainder; sign bits in r3 (bit0=sign(a), bit1=sign(b)), corrected per C
 *      truncation semantics. */
static bool emit_divmod(li_object *obj, const char *name, bool want_rem)
{
    uint32_t sym_offset = (uint32_t)obj->text.len;
    /* 中文：条件码常量 / English: condition codes */
    const uint32_t c_lt = 11u, c_hs = 2u, c_ne = 1u;
    uint32_t code[64];
    size_t n = 0;
    code[n++] = 0xE59D0008u; /* ldr r0, [sp,#8]   a */
    code[n++] = 0xE59D1010u; /* ldr r1, [sp,#16]  b */
    code[n++] = 0xE3A02000u; /* mov r2, #0        high/remainder */
    code[n++] = 0xE3A03000u; /* mov r3, #0        sign bits */
    code[n++] = 0xE3A0C020u; /* mov r12, #32      counter */
    code[n++] = 0xE3510000u; /* cmp r1, #0 */
    code[n++] = (c_ne << 28) | 0x0A000000u; /* bne +0 (skip bkpt) */
    code[n++] = 0xE1200070u; /* bkpt #0 (divide by zero) */
    code[n++] = 0xE3500000u; /* cmp r0, #0 */
    code[n++] = (c_lt << 28) | 0x02600000u; /* rsblt r0, r0, #0 */
    code[n++] = (c_lt << 28) | 0x03833001u; /* orrlt r3, r3, #1 */
    code[n++] = 0xE3510000u; /* cmp r1, #0 */
    code[n++] = (c_lt << 28) | 0x02611000u; /* rsblt r1, r1, #0 */
    code[n++] = (c_lt << 28) | 0x03833002u; /* orrlt r3, r3, #2 */
    /* loop: */
    size_t loop = n;
    code[n++] = 0xE1B00080u; /* movs r0, r0, lsl #1   C = old bit31 */
    code[n++] = 0xE0A22002u; /* adc r2, r2, r2        r2 = r2*2 + C */
    code[n++] = 0xE1520001u; /* cmp r2, r1 */
    code[n++] = (c_hs << 28) | 0x00422001u; /* subhs r2, r2, r1 */
    code[n++] = (c_hs << 28) | 0x03800001u; /* orrhs r0, r0, #1 */
    code[n++] = 0xE25CC001u; /* subs r12, r12, #1 */
    {
        int32_t off = (int32_t)loop - (int32_t)n - 2; /* ARM B: pc = 当前指令 + 8 */
        code[n++] = ((c_ne << 28) | 0x0A000000u) | ((uint32_t)off & 0x00FFFFFFu);
    }
    if (want_rem) {
        code[n++] = 0xE3130001u; /* tst r3, #1 (sign of a) */
        code[n++] = 0x12622000u; /* rsbne r2, r2, #0 */
        code[n++] = 0xE1A00002u; /* mov r0, r2 */
    } else {
        code[n++] = 0xE02310A3u; /* eor r1, r3, r3, lsr #1 (bit0 = sign(a)^sign(b)) */
        code[n++] = 0xE3110001u; /* tst r1, #1 */
        code[n++] = 0x12600000u; /* rsbne r0, r0, #0 */
    }
    code[n++] = 0xE12FFF1Eu; /* bx lr */
    if (!emit_words(obj, code, n)) {
        return false;
    }
    return li_object_add_symbol(obj, name, strlen(name), LI_OBJ_BIND_GLOBAL,
                                LI_OBJ_SEC_TEXT, sym_offset) >= 0;
}

bool li_armv7_runtime_objects(const char *entry_name, size_t entry_len,
                              li_object *startup, li_object *runtime)
{
    if (entry_name == NULL || startup == NULL || runtime == NULL) {
        return false;
    }
    li_object_init(startup, LI_OBJ_ARCH_ARMV7);
    li_object_init(runtime, LI_OBJ_ARCH_ARMV7);

    static const uint32_t startup_code[] = {
        0xEB000000u, /* BL 入口（重定位偏移 0） */
        0xEB000000u, /* BL li_rt_exit（重定位偏移 4） */
        0xE1200070u  /* BKPT #0 */
    };
    static const uint32_t exit_code[] = {
        0xE3A070F8u, /* MOV r7, #248（Linux ARM exit_group） */
        0xEF000000u, /* SVC #0 */
        0xE1200070u  /* BKPT #0 */
    };
    if (!emit_words(startup, startup_code,
                    sizeof(startup_code) / sizeof(startup_code[0])) ||
        !emit_words(runtime, exit_code,
                    sizeof(exit_code) / sizeof(exit_code[0]))) {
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
                            LI_RELOC_ARMV7_CALL24, -8) < 0 ||
        li_object_add_reloc(startup, 4, (uint32_t)exit_sym,
                            LI_RELOC_ARMV7_CALL24, -8) < 0 ||
        !emit_divmod(runtime, "li_rt_idiv", false) ||
        !emit_divmod(runtime, "li_rt_imod", true)) {
        li_object_free(startup);
        li_object_free(runtime);
        return false;
    }
    return true;
}
