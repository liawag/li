/* 中文：ARMv7E-M Thumb-2 自研启动代码与最小运行时对象生成（M6，
 *      thumbv7em-none-eabihf）。含纯寄存器恢复除法 li_rt_idiv / li_rt_imod
 *      （仅用 r0-r4，入口 push {r4,lr}，参数在入口 SP 的 [sp,#0]/[sp,#8]，
 *      压栈后即 [sp,#8]/[sp,#16]；不依赖 libgcc/libc）。除零以 BKPT 陷阱终止
 *      （panic=abort 近似，LI-PANIC-0002）。
 * English: Self-built startup and minimal runtime object emission for ARMv7E-M
 *      Thumb-2 (M6, thumbv7em-none-eabihf). Contains register-only restoring
 *      division li_rt_idiv / li_rt_imod (uses only r0-r4; entry push {r4,lr};
 *      arguments at entry SP [sp,#0]/[sp,#8], i.e. [sp,#8]/[sp,#16] after the
 *      push; no libgcc/libc dependency). Divide-by-zero terminates via BKPT
 *      (panic=abort approximation, LI-PANIC-0002). */
#include "li/thumbv7em.h"

#include <string.h>

static bool emit_halfwords(li_object *obj, const uint16_t *hws, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        uint8_t raw[2] = {
            (uint8_t)(hws[i] & 0xFFu),
            (uint8_t)((hws[i] >> 8) & 0xFFu)
        };
        if (!li_object_append_text(obj, raw, sizeof(raw))) {
            return false;
        }
    }
    return true;
}

/* 中文：BL 占位编码（imm11/J1/J2 由链接器按 LI_RELOC_THUMB_BL22 回填）。 */
static const uint16_t thumb_bl_placeholder[2] = { 0xF000u, 0xD000u };

/* 中文：li_rt_idiv（Thumb-2 逐位恢复除法；r0=商，r2=余，r4 bit0/1 记 a/b 符号）。
 * English: li_rt_idiv (Thumb-2 bitwise restoring division; r0=quotient,
 *      r2=remainder, r4 bit0/1 record sign(a)/sign(b)). */
static const uint16_t thumb_idiv_code[] = {
    0xB510u, /* push {r4, lr} */
    0x9802u, /* ldr r0, [sp, #8]  a */
    0x9904u, /* ldr r1, [sp, #16] b */
    0x2200u, /* movs r2, #0 */
    0x2400u, /* movs r4, #0 */
    0x2900u, /* cmp r1, #0 */
    0xD100u, /* bne +0 -> next */
    0xBE00u, /* bkpt #0 (divide by zero) */
    0x2800u, /* cmp r0, #0 */
    0xDA01u, /* bge +2 */
    0x4240u, /* rsbs r0, r0, #0 */
    0x1C64u, /* adds r4, r4, #1 */
    0x2900u, /* cmp r1, #0 */
    0xDA01u, /* bge +2 */
    0x4249u, /* rsbs r1, r1, #0 */
    0x1CA4u, /* adds r4, r4, #2 */
    0x2320u, /* movs r3, #32 */
    0x0040u, /* lsls r0, r0, #1 */
    0x4152u, /* adcs r2, r2 */
    0x428Au, /* cmp r2, r1 */
    0xD301u, /* blo +2 (skip subtract) */
    0x1A52u, /* subs r2, r2, r1 */
    0x1C40u, /* adds r0, r0, #1 */
    0x1E5Bu, /* subs r3, r3, #1 */
    0xD1F7u, /* bne -18 (loop) */
    0x0863u, /* lsrs r3, r4, #1 */
    0x405Cu, /* eors r4, r3 */
    0x07E4u, /* lsls r4, r4, #31 (N = sign) */
    0xD500u, /* bpl +0 */
    0x4240u, /* rsbs r0, r0, #0 */
    0xBD10u  /* pop {r4, pc} */
};

/* 中文：li_rt_imod（同上，取模结果 r0；余数符号取被除数）。 */
/* English: li_rt_imod (same core; remainder in r0, sign follows dividend). */
static const uint16_t thumb_imod_code[] = {
    0xB510u, /* push {r4, lr} */
    0x9802u, /* ldr r0, [sp, #8] */
    0x9904u, /* ldr r1, [sp, #16] */
    0x2200u, /* movs r2, #0 */
    0x2400u, /* movs r4, #0 */
    0x2900u, /* cmp r1, #0 */
    0xD100u, /* bne +0 */
    0xBE00u, /* bkpt #0 */
    0x2800u, /* cmp r0, #0 */
    0xDA01u, /* bge +2 */
    0x4240u, /* rsbs r0, r0, #0 */
    0x1C64u, /* adds r4, r4, #1 */
    0x2900u, /* cmp r1, #0 */
    0xDA01u, /* bge +2 */
    0x4249u, /* rsbs r1, r1, #0 */
    0x1CA4u, /* adds r4, r4, #2 */
    0x2320u, /* movs r3, #32 */
    0x0040u, /* lsls r0, r0, #1 */
    0x4152u, /* adcs r2, r2 */
    0x428Au, /* cmp r2, r1 */
    0xD301u, /* blo +2 */
    0x1A52u, /* subs r2, r2, r1 */
    0x1C40u, /* adds r0, r0, #1 */
    0x1E5Bu, /* subs r3, r3, #1 */
    0xD1F7u, /* bne loop */
    0x2301u, /* movs r3, #1 */
    0x421Cu, /* tst r4, r3 */
    0xD000u, /* beq +0 */
    0x4252u, /* rsbs r2, r2, #0 */
    0x4610u, /* mov r0, r2 */
    0xBD10u  /* pop {r4, pc} */
};

static bool emit_divmods(li_object *obj)
{
    uint32_t idiv_off = (uint32_t)obj->text.len;
    if (!emit_halfwords(obj, thumb_idiv_code,
                        sizeof(thumb_idiv_code) / sizeof(thumb_idiv_code[0])) ||
        li_object_add_symbol(obj, "li_rt_idiv", 10, LI_OBJ_BIND_GLOBAL,
                             LI_OBJ_SEC_TEXT, idiv_off) < 0) {
        return false;
    }
    uint32_t imod_off = (uint32_t)obj->text.len;
    if (!emit_halfwords(obj, thumb_imod_code,
                        sizeof(thumb_imod_code) / sizeof(thumb_imod_code[0])) ||
        li_object_add_symbol(obj, "li_rt_imod", 10, LI_OBJ_BIND_GLOBAL,
                             LI_OBJ_SEC_TEXT, imod_off) < 0) {
        return false;
    }
    return true;
}

bool li_thumbv7em_runtime_objects(const char *entry_name, size_t entry_len,
                                  li_object *startup, li_object *runtime)
{
    if (entry_name == NULL || startup == NULL || runtime == NULL) {
        return false;
    }
    li_object_init(startup, LI_OBJ_ARCH_THUMBV7EM);
    li_object_init(runtime, LI_OBJ_ARCH_THUMBV7EM);

    /* 中文：_start：BL 入口；BL li_rt_exit；BKPT 陷阱。 */
    /* English: _start: BL entry; BL li_rt_exit; BKPT trap. */
    uint32_t start_off = (uint32_t)startup->text.len;
    if (!emit_halfwords(startup, thumb_bl_placeholder, 2) ||
        !emit_halfwords(startup, thumb_bl_placeholder, 2) ||
        !emit_halfwords(startup, (const uint16_t[]){ 0xBE00u }, 1)) {
        li_object_free(startup);
        li_object_free(runtime);
        return false;
    }
    /* 中文：li_rt_exit：movs r7,#248（exit_group）；svc #0；bkpt #0。 */
    /* English: li_rt_exit: movs r7,#248 (exit_group); svc #0; bkpt #0. */
    static const uint16_t exit_code[] = { 0x27F8u, 0xDF00u, 0xBE00u };
    uint32_t exit_off = (uint32_t)runtime->text.len;
    if (!emit_halfwords(runtime, exit_code,
                        sizeof(exit_code) / sizeof(exit_code[0]))) {
        li_object_free(startup);
        li_object_free(runtime);
        return false;
    }
    int start_sym = li_object_add_symbol(startup, "_start", 6,
                                         LI_OBJ_BIND_GLOBAL,
                                         LI_OBJ_SEC_TEXT, start_off);
    int entry_sym = li_object_add_symbol(startup, entry_name, entry_len,
                                         LI_OBJ_BIND_GLOBAL,
                                         LI_OBJ_SEC_UNDEFINED, 0);
    int exit_sym = li_object_add_symbol(startup, "li_rt_exit", 10,
                                        LI_OBJ_BIND_GLOBAL,
                                        LI_OBJ_SEC_UNDEFINED, 0);
    int runtime_exit_sym = li_object_add_symbol(runtime, "li_rt_exit", 10,
                                                LI_OBJ_BIND_GLOBAL,
                                                LI_OBJ_SEC_TEXT, exit_off);
    if (start_sym < 0 || entry_sym < 0 || exit_sym < 0 ||
        runtime_exit_sym < 0 ||
        li_object_add_reloc(startup, start_off, (uint32_t)entry_sym,
                            LI_RELOC_THUMB_BL22, 0) < 0 ||
        li_object_add_reloc(startup, start_off + 4, (uint32_t)exit_sym,
                            LI_RELOC_THUMB_BL22, 0) < 0 ||
        !emit_divmods(runtime)) {
        li_object_free(startup);
        li_object_free(runtime);
        return false;
    }
    return true;
}

bool li_thumbv7em_runtime_objects_bare(const char *entry_name,
                                       size_t entry_len, li_object *startup,
                                       li_object *runtime)
{
    if (entry_name == NULL || startup == NULL || runtime == NULL) {
        return false;
    }
    li_object_init(startup, LI_OBJ_ARCH_THUMBV7EM);
    li_object_init(runtime, LI_OBJ_ARCH_THUMBV7EM);
    /* 中文：裸机 _start：BL 入口；BKPT #0（panic=abort 近似终止陷阱）。 */
    /* English: Bare-metal _start: BL entry; BKPT #0 (panic=abort terminal trap). */
    uint32_t start_off = (uint32_t)startup->text.len;
    if (!emit_halfwords(startup, thumb_bl_placeholder, 2) ||
        !emit_halfwords(startup, (const uint16_t[]){ 0xBE00u }, 1)) {
        li_object_free(startup);
        li_object_free(runtime);
        return false;
    }
    int start_sym = li_object_add_symbol(startup, "_start", 6,
                                         LI_OBJ_BIND_GLOBAL,
                                         LI_OBJ_SEC_TEXT, start_off);
    int entry_sym = li_object_add_symbol(startup, entry_name, entry_len,
                                         LI_OBJ_BIND_GLOBAL,
                                         LI_OBJ_SEC_UNDEFINED, 0);
    if (start_sym < 0 || entry_sym < 0 ||
        li_object_add_reloc(startup, start_off, (uint32_t)entry_sym,
                            LI_RELOC_THUMB_BL22, 0) < 0 ||
        !emit_divmods(runtime)) {
        li_object_free(startup);
        li_object_free(runtime);
        return false;
    }
    return true;
}
