/* 中文：FFI 边界校验、符号修饰与外部接口描述实现（M7，LI-SPEC-LANG-080）。 */
/* English: FFI boundary validation, symbol mangling, and external interface descriptions (M7, LI-SPEC-LANG-080). */
#include "li/ffi.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void ffi_diag(li_ffi_result *out, uint32_t line, uint32_t col,
                     const char *code, const char *fmt, ...)
{
    if (out->diag_count == out->diag_cap) {
        size_t new_cap = out->diag_cap == 0 ? 8 : out->diag_cap * 2;
        li_diag *grown = (li_diag *)realloc(out->diags,
                                           new_cap * sizeof(li_diag));
        if (grown == NULL) {
            out->oom = true;
            return;
        }
        out->diags = grown;
        out->diag_cap = new_cap;
    }
    li_diag *d = &out->diags[out->diag_count++];
    memset(d, 0, sizeof(*d));
    snprintf(d->code, sizeof(d->code), "%s", code);
    d->line = line;
    d->col = col;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(d->message, sizeof(d->message), fmt, ap);
    va_end(ap);
}

static uint64_t ffi_hash_str(const char *s, size_t len)
{
    return li_fnv1a64((const uint8_t *)s, len);
}

static const char *ffi_abi_of(const li_fn *fn)
{
    if (fn->ffi != NULL && fn->ffi->abi[0] != '\0') {
        return fn->ffi->abi;
    }
    return "li";
}

static bool ffi_abi_is_li(const char *abi)
{
    return abi == NULL || abi[0] == '\0' || strcmp(abi, "li") == 0;
}

/* 中文：外部 C 符号名必须为 ASCII 标识符（[A-Za-z_][A-Za-z0-9_]*）。 */
/* English: External C symbol names must be ASCII identifiers ([A-Za-z_][A-Za-z0-9_]*). */
static bool ffi_valid_symbol(const char *name, size_t len)
{
    if (name == NULL || len == 0) {
        return false;
    }
    unsigned char c = (unsigned char)name[0];
    if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_')) {
        return false;
    }
    for (size_t i = 1; i < len; i++) {
        c = (unsigned char)name[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_')) {
            return false;
        }
    }
    return true;
}

/* 中文：按 08 §4 判断类型是否可出现在 FFI 边界；返回 0 安全、1 不安全（LI-FFI-0003）、2 布局溢出（保留）。 */
/* English: Whether a type may appear at the FFI boundary per 08 §4; 0 safe, 1 unsafe (LI-FFI-0003). */
static int ffi_type_safety(const li_type *t)
{
    if (t == NULL) {
        return 1;
    }
    switch (t->kind) {
    case LI_TK_UNIT:
    case LI_TK_BOOL:
    case LI_TK_I8:
    case LI_TK_I16:
    case LI_TK_I32:
    case LI_TK_I64:
    case LI_TK_ISIZE:
    case LI_TK_U8:
    case LI_TK_U16:
    case LI_TK_U32:
    case LI_TK_U64:
    case LI_TK_USIZE:
    case LI_TK_F32:
    case LI_TK_F64:
    case LI_TK_RAW_CONST:
    case LI_TK_RAW_MUT:
        return 0;
    case LI_TK_ARRAY:
        return t->elem != NULL && ffi_type_safety(t->elem) == 0 ? 0 : 1;
    default:
        return 1;
    }
}

/* 中文：类型名文本（接口描述使用）。 / English: Type name text (used by interface descriptions). */
static void ffi_type_text(const li_type *t, char *buf, size_t cap)
{
    if (t == NULL) {
        snprintf(buf, cap, "error");
        return;
    }
    switch (t->kind) {
    case LI_TK_UNIT: snprintf(buf, cap, "()"); break;
    case LI_TK_BOOL: snprintf(buf, cap, "bool"); break;
    case LI_TK_I8: snprintf(buf, cap, "i8"); break;
    case LI_TK_I16: snprintf(buf, cap, "i16"); break;
    case LI_TK_I32: snprintf(buf, cap, "i32"); break;
    case LI_TK_I64: snprintf(buf, cap, "i64"); break;
    case LI_TK_ISIZE: snprintf(buf, cap, "isize"); break;
    case LI_TK_U8: snprintf(buf, cap, "u8"); break;
    case LI_TK_U16: snprintf(buf, cap, "u16"); break;
    case LI_TK_U32: snprintf(buf, cap, "u32"); break;
    case LI_TK_U64: snprintf(buf, cap, "u64"); break;
    case LI_TK_USIZE: snprintf(buf, cap, "usize"); break;
    case LI_TK_F32: snprintf(buf, cap, "f32"); break;
    case LI_TK_F64: snprintf(buf, cap, "f64"); break;
    case LI_TK_CHAR: snprintf(buf, cap, "char"); break;
    case LI_TK_STR: snprintf(buf, cap, "str"); break;
    case LI_TK_REF: snprintf(buf, cap, "&T"); break;
    case LI_TK_MUT_REF: snprintf(buf, cap, "&mut T"); break;
    case LI_TK_RAW_CONST: snprintf(buf, cap, "*const T"); break;
    case LI_TK_RAW_MUT: snprintf(buf, cap, "*mut T"); break;
    default: snprintf(buf, cap, "composite"); break;
    }
}

/* 中文：FFI 值的 C 布局尺寸（与描述端序无关，按字节计）。 */
/* English: C layout size in bytes of an FFI value. */
static unsigned ffi_type_size(const li_type *t, int pointer_width)
{
    if (t == NULL) {
        return 0;
    }
    switch (t->kind) {
    case LI_TK_UNIT: return 0;
    case LI_TK_BOOL: return 1;
    case LI_TK_I8:
    case LI_TK_U8: return 1;
    case LI_TK_I16:
    case LI_TK_U16: return 2;
    case LI_TK_I32:
    case LI_TK_U32:
    case LI_TK_F32: return 4;
    case LI_TK_I64:
    case LI_TK_U64:
    case LI_TK_F64: return 8;
    case LI_TK_ISIZE:
    case LI_TK_USIZE:
    case LI_TK_RAW_CONST:
    case LI_TK_RAW_MUT: return pointer_width == 64 ? 8u : 4u;
    case LI_TK_ARRAY:
        return (unsigned)(t->array_len * ffi_type_size(t->elem, pointer_width));
    default: return (pointer_width == 64) ? 8u : 4u;
    }
}

/* 中文：检查数组布局尺寸乘法/地址空间溢出（LI-FFI-0006）。 */
/* English: Detect array layout size multiplication/address-space overflow (LI-FFI-0006). */
static bool ffi_layout_overflow(const li_type *t, int pointer_width)
{
    if (t == NULL) {
        return false;
    }
    if (t->kind != LI_TK_ARRAY) {
        return false;
    }
    if (ffi_layout_overflow(t->elem, pointer_width)) {
        return true;
    }
    uint64_t elem = ffi_type_size(t->elem, pointer_width);
    if (t->array_len != 0 && elem > UINT64_MAX / t->array_len) {
        return true;
    }
    uint64_t total = t->array_len * elem;
    if (pointer_width == 32) {
        return total > 0xFFFFFFFFull;
    }
    return total > 0x7FFFFFFFFFFFFFFFull;
}

static bool ffi_abi_supported(const char *abi, const li_target_desc *target)
{
    if (abi == NULL || abi[0] == '\0' || strcmp(abi, "li") == 0 ||
        strcmp(abi, "C") == 0 || strcmp(abi, "system") == 0) {
        return true;
    }
    if (strcmp(abi, "win64") == 0 || strcmp(abi, "sysv64") == 0) {
        return target != NULL && strcmp(target->arch, "x86_64") == 0;
    }
    if (strcmp(abi, "cdecl") == 0 || strcmp(abi, "stdcall") == 0 ||
        strcmp(abi, "fastcall") == 0 || strcmp(abi, "vectorcall") == 0) {
        /* 中文：32 位 x86 调用约定仅在 32 位 x86 目标可用；当前目标表无此类目标。 */
        /* English: 32-bit x86 conventions are available only on 32-bit x86 targets; none are in the current table. */
        return target != NULL &&
               (strcmp(target->arch, "x86") == 0 ||
                strcmp(target->arch, "i686") == 0);
    }
    return false;
}

/* 中文：判断函数体是否可能在 FFI 边界展开/陷阱（除法、取模或调用可能陷阱的函数）。 */
/* English: Whether a function body may unwind/trap at the FFI boundary (division, remainder, or calls to functions that may). */
static bool expr_may_panic(const li_program *program, const li_expr *e,
                           int depth);

static bool stmt_may_panic(const li_program *program, const li_stmt *s,
                           int depth)
{
    if (s == NULL || depth > 64) {
        return false;
    }
    switch (s->kind) {
    case LI_STMT_LET:
        return expr_may_panic(program, s->u.let.init, depth + 1);
    case LI_STMT_RETURN:
        return expr_may_panic(program, s->u.ret.value, depth + 1);
    case LI_STMT_EXPR:
        return expr_may_panic(program, s->u.expr.value, depth + 1);
    case LI_STMT_IF:
        if (expr_may_panic(program, s->u.if_stmt.cond, depth + 1)) {
            return true;
        }
        for (size_t i = 0; s->u.if_stmt.then_block != NULL &&
                           i < s->u.if_stmt.then_block->stmt_count; i++) {
            if (stmt_may_panic(program, s->u.if_stmt.then_block->stmts[i],
                               depth + 1)) {
                return true;
            }
        }
        for (size_t i = 0; s->u.if_stmt.else_block != NULL &&
                           i < s->u.if_stmt.else_block->stmt_count; i++) {
            if (stmt_may_panic(program, s->u.if_stmt.else_block->stmts[i],
                               depth + 1)) {
                return true;
            }
        }
        return false;
    case LI_STMT_WHILE:
        if (expr_may_panic(program, s->u.while_stmt.cond, depth + 1)) {
            return true;
        }
        for (size_t i = 0; s->u.while_stmt.body != NULL &&
                           i < s->u.while_stmt.body->stmt_count; i++) {
            if (stmt_may_panic(program, s->u.while_stmt.body->stmts[i],
                               depth + 1)) {
                return true;
            }
        }
        return false;
    case LI_STMT_LOOP:
        for (size_t i = 0; s->u.loop_stmt.body != NULL &&
                           i < s->u.loop_stmt.body->stmt_count; i++) {
            if (stmt_may_panic(program, s->u.loop_stmt.body->stmts[i],
                               depth + 1)) {
                return true;
            }
        }
        return false;
    case LI_STMT_UNSAFE:
        for (size_t i = 0; s->u.unsafe_stmt.body != NULL &&
                           i < s->u.unsafe_stmt.body->stmt_count; i++) {
            if (stmt_may_panic(program, s->u.unsafe_stmt.body->stmts[i],
                               depth + 1)) {
                return true;
            }
        }
        return false;
    default:
        return false;
    }
}

static bool expr_may_panic(const li_program *program, const li_expr *e,
                           int depth)
{
    if (e == NULL || depth > 64) {
        return false;
    }
    switch (e->kind) {
    case LI_EXPR_UNARY:
        return expr_may_panic(program, e->u.unary.operand, depth + 1);
    case LI_EXPR_BINARY:
        if (e->u.binary.op == LI_TT_SLASH || e->u.binary.op == LI_TT_PERCENT) {
            return true;
        }
        return expr_may_panic(program, e->u.binary.lhs, depth + 1) ||
               expr_may_panic(program, e->u.binary.rhs, depth + 1);
    case LI_EXPR_CALL: {
        for (uint32_t i = 0; i < e->u.call.arg_count; i++) {
            if (expr_may_panic(program, e->u.call.args[i], depth + 1)) {
                return true;
            }
        }
        if (e->u.call.fn_index >= 0 &&
            (size_t)e->u.call.fn_index < program->fn_count) {
            const li_fn *callee = &program->fns[e->u.call.fn_index];
            if (li_fn_is_extern(callee)) {
                return false;
            }
            for (size_t i = 0; i < callee->body.stmt_count; i++) {
                if (stmt_may_panic(program, callee->body.stmts[i],
                                   depth + 1)) {
                    return true;
                }
            }
        }
        return false;
    }
    case LI_EXPR_ASSIGN:
        return expr_may_panic(program, e->u.assign.target, depth + 1) ||
               expr_may_panic(program, e->u.assign.value, depth + 1);
    case LI_EXPR_BORROW:
        return expr_may_panic(program, e->u.borrow.target, depth + 1);
    case LI_EXPR_DEREF:
        return expr_may_panic(program, e->u.deref.operand, depth + 1);
    case LI_EXPR_TUPLE:
        for (size_t i = 0; i < e->u.tuple.count; i++) {
            if (expr_may_panic(program, e->u.tuple.items[i], depth + 1)) {
                return true;
            }
        }
        return false;
    case LI_EXPR_ARRAY:
        for (size_t i = 0; i < e->u.array.count; i++) {
            if (expr_may_panic(program, e->u.array.items[i], depth + 1)) {
                return true;
            }
        }
        return false;
    case LI_EXPR_INDEX:
        return expr_may_panic(program, e->u.index.base, depth + 1) ||
               expr_may_panic(program, e->u.index.index, depth + 1);
    case LI_EXPR_FIELD:
        return expr_may_panic(program, e->u.field.base, depth + 1);
    default:
        return false;
    }
}

/* 中文：函数的对外符号名（导入默认 link_name，导出默认 @export name，其次源名）。 */
/* English: The function's external symbol name (import default link_name, export default @export name, else source name). */
static void ffi_external_symbol(const li_fn *fn, char *buf, size_t cap)
{
    if (fn->ffi != NULL && fn->ffi->is_extern &&
        fn->ffi->link_name_len != 0) {
        snprintf(buf, cap, "%s", fn->ffi->link_name);
        return;
    }
    if (fn->ffi != NULL && fn->ffi->has_export &&
        fn->ffi->export_name_len != 0) {
        snprintf(buf, cap, "%s", fn->ffi->export_name);
        return;
    }
    size_t n = fn->len < cap - 1 ? fn->len : cap - 1;
    memcpy(buf, fn->name, n);
    buf[n] = '\0';
}

bool li_ffi_fn_is_c_abi(const li_fn *fn)
{
    if (fn == NULL || fn->ffi == NULL) {
        return false;
    }
    if (!fn->ffi->is_extern && !fn->ffi->has_export) {
        return false;
    }
    const char *abi = ffi_abi_of(fn);
    return strcmp(abi, "C") == 0 || strcmp(abi, "system") == 0 ||
           strcmp(abi, "sysv64") == 0 || strcmp(abi, "win64") == 0;
}

void li_ffi_fn_symbol(const li_fn *fn, char *buf, size_t cap)
{
    if (fn == NULL || buf == NULL || cap == 0) {
        return;
    }
    if (li_fn_is_extern(fn)) {
        ffi_external_symbol(fn, buf, cap);
        return;
    }
    if (fn->ffi != NULL && fn->ffi->has_export) {
        ffi_external_symbol(fn, buf, cap);
        return;
    }
    const char *abi = ffi_abi_of(fn);
    if (fn->entry_kind[0] != '\0' || !ffi_abi_is_li(abi)) {
        size_t n = fn->len < cap - 1 ? fn->len : cap - 1;
        memcpy(buf, fn->name, n);
        buf[n] = '\0';
        return;
    }
    /* 中文：内部符号修饰：_LI1_<项哈希16hex>_<项名>；哈希覆盖项路径与签名类型，跨编译单元/缓存稳定。 */
    /* English: Internal symbol mangling: _LI1_<item hash 16 hex>_<item name>; hash covers item path and signature types, stable across CUs/caches. */
    char sig[256];
    size_t pos = 0;
    int n = snprintf(sig + pos, sizeof(sig) - pos, "li-item-v1|%.*s|",
                     (int)fn->len, fn->name);
    if (n > 0) {
        pos += (size_t)n < sizeof(sig) ? (size_t)n : sizeof(sig) - 1;
    }
    for (size_t i = 0; i < fn->param_count && pos + 24 < sizeof(sig); i++) {
        char tb[32];
        ffi_type_text(fn->params[i].type, tb, sizeof(tb));
        n = snprintf(sig + pos, sizeof(sig) - pos, "%s,", tb);
        if (n > 0) {
            pos += (size_t)n < sizeof(sig) - pos ? (size_t)n : sizeof(sig) - pos - 1;
        }
    }
    char ret[32];
    ffi_type_text(fn->return_type, ret, sizeof(ret));
    if (pos + 40 < sizeof(sig)) {
        n = snprintf(sig + pos, sizeof(sig) - pos, "->%s", ret);
        if (n > 0) {
            pos += (size_t)n < sizeof(sig) - pos ? (size_t)n : sizeof(sig) - pos - 1;
        }
    }
    uint64_t h = ffi_hash_str(sig, pos);
    snprintf(buf, cap, "_LI1_%016llx_%.*s", (unsigned long long)h,
             (int)(fn->len < 64 ? fn->len : 64), fn->name);
}

void li_ffi_entry_symbol(const li_fn *fn, char *buf, size_t cap)
{
    if (fn != NULL && fn->ffi != NULL && fn->ffi->has_export &&
        fn->ffi->export_name_len != 0) {
        snprintf(buf, cap, "%s", fn->ffi->export_name);
        return;
    }
    size_t n = fn != NULL ? (fn->len < cap - 1 ? fn->len : cap - 1) : 0;
    if (fn != NULL) {
        memcpy(buf, fn->name, n);
    }
    buf[n] = '\0';
}

bool li_ffi_program_has_ffi(const li_program *program)
{
    if (program == NULL) {
        return false;
    }
    for (size_t i = 0; i < program->fn_count; i++) {
        if (program->fns[i].ffi != NULL) {
            return true;
        }
    }
    return false;
}

bool li_ffi_validate(const li_program *program, const li_target_desc *target,
                     li_ffi_result *out)
{
    if (program == NULL || out == NULL) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    bool any_ffi = false;
    for (size_t i = 0; i < program->fn_count; i++) {
        if (program->fns[i].ffi != NULL) {
            any_ffi = true;
            break;
        }
    }
    if (!any_ffi) {
        return true;
    }
    /* 中文：收集对外符号用于唯一性与冲突检查（普通内部符号已版本化修饰）。 */
    /* English: Collect external symbols for uniqueness/conflict checks (ordinary internal symbols are version-mangled). */
    const char **ext_syms = (const char **)calloc(program->fn_count,
                                                  sizeof(const char *));
    char (*ext_bufs)[128] = (char (*)[128])calloc(program->fn_count, 128);
    size_t *ext_fn = (size_t *)calloc(program->fn_count, sizeof(size_t));
    uint8_t *ext_kind = (uint8_t *)calloc(program->fn_count, sizeof(uint8_t));
    if (ext_syms == NULL || ext_bufs == NULL || ext_fn == NULL ||
        ext_kind == NULL) {
        free(ext_syms);
        free(ext_bufs);
        free(ext_fn);
        free(ext_kind);
        out->oom = true;
        return false;
    }
    size_t ext_count = 0;
    for (size_t i = 0; i < program->fn_count; i++) {
        const li_fn *fn = &program->fns[i];
        if (fn->ffi == NULL) {
            continue;
        }
        const li_ffi_info *info = fn->ffi;
        const char *abi = ffi_abi_of(fn);
        if (!ffi_abi_supported(abi, target)) {
            ffi_diag(out, fn->line, fn->col, "LI-FFI-0001",
                     "ABI '%s' is not supported on target '%s'", abi,
                     target != NULL ? target->triple : "unknown");
        } else if ((info->is_extern || info->has_export) &&
                   !ffi_abi_is_li(abi)) {
            /* 中文：自研 C ABI 兼容运行时目前仅实现 x86_64 Linux SysV；其他目标显式报 0001，避免静默错调用。 */
            /* English: The self-built C ABI compatibility runtime currently implements x86_64 Linux SysV only; other targets report 0001 rather than silently mis-calling. */
            bool c_target =
                target != NULL && strcmp(target->arch, "x86_64") == 0 &&
                strcmp(target->os_family, "linux") == 0 &&
                strcmp(target->executable_format, "elf64-static") == 0;
            if (!c_target) {
                ffi_diag(out, fn->line, fn->col, "LI-FFI-0001",
                         "C ABI '%s' is not implemented for target '%s'", abi,
                         target != NULL ? target->triple : "unknown");
            }
        }
        if (info->dynamic_link) {
            ffi_diag(out, fn->line, fn->col, "LI-FFI-0010",
                     "dynamic linking is not supported by target '%s'",
                     target != NULL ? target->triple : "unknown");
        }
        bool is_external = info->is_extern || info->has_export;
        if (is_external) {
            int pw = target != NULL ? target->pointer_width : 64;
            bool overflow = false;
            for (size_t p = 0; p < fn->param_count; p++) {
                if (ffi_layout_overflow(fn->params[p].type, pw)) {
                    ffi_diag(out, fn->line, fn->col, "LI-FFI-0006",
                             "FFI layout size overflow in parameter %zu", p + 1);
                    overflow = true;
                }
            }
            if (ffi_layout_overflow(fn->return_type, pw)) {
                ffi_diag(out, fn->line, fn->col, "LI-FFI-0006",
                         "FFI layout size overflow in return type");
                overflow = true;
            }
            (void)overflow;
        }
        if (info->is_extern) {
            char sym[128];
            ffi_external_symbol(fn, sym, sizeof(sym));
            if (!ffi_valid_symbol(sym, strlen(sym))) {
                ffi_diag(out, fn->line, fn->col, "LI-FFI-0002",
                         "external symbol name '%s' must be an ASCII identifier",
                         sym);
            }
            /* 中文：检查每个参数与返回类型的 FFI 安全性。 */
            /* English: Check FFI safety of every parameter and return type. */
            for (size_t p = 0; p < fn->param_count; p++) {
                if (ffi_type_safety(fn->params[p].type) != 0) {
                    char tb[32];
                    ffi_type_text(fn->params[p].type, tb, sizeof(tb));
                    ffi_diag(out, fn->line, fn->col, "LI-FFI-0003",
                             "type '%s' of parameter %zu is not FFI-safe", tb,
                             p + 1);
                }
            }
            if (ffi_type_safety(fn->return_type) != 0) {
                char tb[32];
                ffi_type_text(fn->return_type, tb, sizeof(tb));
                ffi_diag(out, fn->line, fn->col, "LI-FFI-0003",
                         "return type '%s' is not FFI-safe", tb);
            }
        }
        if (info->has_export) {
            if (info->is_extern) {
                ffi_diag(out, fn->line, fn->col, "LI-FFI-0002",
                         "@export cannot be applied to an extern declaration");
            }
            char sym[128];
            ffi_external_symbol(fn, sym, sizeof(sym));
            if (!ffi_valid_symbol(sym, strlen(sym))) {
                ffi_diag(out, fn->line, fn->col, "LI-FFI-0002",
                         "export name '%s' must be an ASCII identifier", sym);
            }
            for (size_t p = 0; p < fn->param_count; p++) {
                if (ffi_type_safety(fn->params[p].type) != 0) {
                    char tb[32];
                    ffi_type_text(fn->params[p].type, tb, sizeof(tb));
                    ffi_diag(out, fn->line, fn->col, "LI-FFI-0003",
                             "type '%s' of exported parameter %zu is not "
                             "FFI-safe", tb, p + 1);
                }
            }
            if (ffi_type_safety(fn->return_type) != 0) {
                char tb[32];
                ffi_type_text(fn->return_type, tb, sizeof(tb));
                ffi_diag(out, fn->line, fn->col, "LI-FFI-0003",
                         "exported return type '%s' is not FFI-safe", tb);
            }
            if (!info->abort_on_unwind) {
                bool may_panic = false;
                for (size_t s = 0; s < fn->body.stmt_count; s++) {
                    if (stmt_may_panic(program, fn->body.stmts[s], 0)) {
                        may_panic = true;
                        break;
                    }
                }
                if (may_panic) {
                    ffi_diag(out, fn->line, fn->col, "LI-FFI-0020",
                             "exported function '%s' may unwind across the FFI "
                             "boundary; catch it or add @abort_on_unwind",
                             sym);
                }
            }
        }
        if (is_external) {
            /* 中文：为每个对外符号保存名称副本并检查包内唯一性。 */
            /* English: Keep a name copy for each external symbol and check package-wide uniqueness. */
            char sym[128];
            ffi_external_symbol(fn, sym, sizeof(sym));
            /* 中文：同名导入与导出配对合法（解析到本包导出定义）；同类重复定义仍报 0002。 */
            /* English: A matching import/export pair with the same name is legal (resolves to the package export); duplicates within one kind still report 0002. */
            uint8_t kind = info->is_extern ? 1u : 2u;
            bool dup = false;
            for (size_t k = 0; k < ext_count; k++) {
                if (strcmp(ext_syms[k], sym) == 0) {
                    if (ext_kind[k] == kind) {
                        dup = true;
                    }
                    break;
                }
            }
            if (dup) {
                ffi_diag(out, fn->line, fn->col, "LI-FFI-0002",
                         "external symbol '%s' is declared more than once",
                         sym);
            } else {
                bool exists = false;
                for (size_t k = 0; k < ext_count; k++) {
                    if (strcmp(ext_syms[k], sym) == 0) {
                        exists = true;
                        break;
                    }
                }
                if (!exists) {
                    snprintf(ext_bufs[ext_count], 128, "%s", sym);
                    ext_syms[ext_count] = ext_bufs[ext_count];
                    ext_fn[ext_count] = i;
                    ext_kind[ext_count] = kind;
                    ext_count++;
                }
            }
        }
    }
    /* 中文：外部符号与入口（未修饰）符号名冲突检查。 */
    /* English: External symbols must not collide with unmangled entry symbols. */
    for (size_t i = 0; i < program->fn_count; i++) {
        const li_fn *fn = &program->fns[i];
        if (fn->entry_kind[0] == '\0' || (fn->ffi != NULL && fn->ffi->has_export)) {
            continue;
        }
        for (size_t k = 0; k < ext_count; k++) {
            if (ext_fn[k] != i && strncmp(ext_syms[k], fn->name, fn->len) == 0 &&
                ext_syms[k][fn->len] == '\0') {
                ffi_diag(out, fn->line, fn->col, "LI-FFI-0002",
                         "external symbol '%s' conflicts with internal item "
                         "symbol", ext_syms[k]);
            }
        }
    }
    free(ext_syms);
    free(ext_bufs);
    free(ext_fn);
    free(ext_kind);
    return !out->oom;
}

void li_ffi_result_free(li_ffi_result *result)
{
    if (result == NULL) {
        return;
    }
    free(result->diags);
    memset(result, 0, sizeof(*result));
}

static bool buf_addf(li_buf *out, const char *fmt, ...)
{
    char tmp[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n < 0) {
        return false;
    }
    if ((size_t)n >= sizeof(tmp)) {
        n = (int)sizeof(tmp) - 1;
    }
    return li_buf_append(out, tmp, (size_t)n);
}

bool li_ffi_descriptor(const li_program *program, const li_target_desc *target,
                       li_buf *out, char hash_hex[17])
{
    if (program == NULL || out == NULL) {
        return false;
    }
    li_buf_init(out);
    if (!buf_addf(out, "li-ffi-interface 1\n") ||
        !buf_addf(out, "package %016llx\n",
                  (unsigned long long)(program->package_hash != 0
                                           ? program->package_hash
                                           : ffi_hash_str("li", 2))) ||
        !buf_addf(out, "target %s\n",
                  target != NULL ? target->triple : "unknown") ||
        !buf_addf(out, "abi-version 1\n")) {
        li_buf_free(out);
        return false;
    }
    int pointer_width = target != NULL ? target->pointer_width : 64;
    const char *endian = target != NULL ? target->endianness : "little";
    for (size_t i = 0; i < program->fn_count; i++) {
        const li_fn *fn = &program->fns[i];
        if (fn->ffi == NULL ||
            (!fn->ffi->is_extern && !fn->ffi->has_export)) {
            continue;
        }
        char sym[128];
        ffi_external_symbol(fn, sym, sizeof(sym));
        const char *kind = fn->ffi->is_extern ? "import" : "export";
        char params[256];
        size_t ppos = 0;
        params[0] = '\0';
        for (size_t p = 0; p < fn->param_count; p++) {
            char tb[32];
            ffi_type_text(fn->params[p].type, tb, sizeof(tb));
            int n = snprintf(params + ppos, sizeof(params) - ppos, "%s%s:%u",
                             p == 0 ? "" : ",", tb,
                             ffi_type_size(fn->params[p].type,
                                           pointer_width));
            if (n > 0) {
                ppos += (size_t)n < sizeof(params) - ppos
                            ? (size_t)n
                            : sizeof(params) - ppos - 1;
            }
        }
        if (fn->ffi->is_variadic) {
            snprintf(params + ppos, sizeof(params) - ppos, "%s...",
                     ppos != 0 ? "," : "");
        }
        char rt[32];
        ffi_type_text(fn->return_type, rt, sizeof(rt));
        const char *boundary = fn->ffi->has_export
                                   ? (fn->ffi->abort_on_unwind ? "abort"
                                                               : "forbid-unwind")
                                   : "external";
        const char *link = fn->ffi->dynamic_link ? "dynamic" : "static";
        if (!buf_addf(out, "%s %s %s (%s)->%s layout[endian=%s,ret=%u] "
                           "boundary=%s link=%s\n",
                      kind, sym, ffi_abi_of(fn), params, rt, endian,
                      ffi_type_size(fn->return_type, pointer_width),
                      boundary, link)) {
            li_buf_free(out);
            return false;
        }
    }
    uint64_t h = ffi_hash_str(out->data != NULL ? (const char *)out->data : "",
                              out->len);
    if (hash_hex != NULL) {
        snprintf(hash_hex, 17, "%016llx", (unsigned long long)h);
    }
    if (!buf_addf(out, "hash %016llx\n", (unsigned long long)h)) {
        li_buf_free(out);
        return false;
    }
    return true;
}

/* 中文：从期望描述文本中读取头部字段值（简单行扫描）。 */
/* English: Read a header field value from expected description text (simple line scan). */
static void desc_field(const char *text, const char *key, char *out,
                       size_t cap)
{
    out[0] = '\0';
    size_t key_len = strlen(key);
    const char *p = text;
    while (p != NULL && *p != '\0') {
        const char *line_end = strchr(p, '\n');
        size_t len = line_end != NULL ? (size_t)(line_end - p) : strlen(p);
        if (len > key_len && strncmp(p, key, key_len) == 0 &&
            p[key_len] == ' ') {
            size_t vlen = len - key_len - 1;
            while (vlen > 0 && (p[key_len + 1 + vlen - 1] == '\r' ||
                                p[key_len + 1 + vlen - 1] == ' ')) {
                vlen--;
            }
            if (vlen >= cap) {
                vlen = cap - 1;
            }
            memcpy(out, p + key_len + 1, vlen);
            out[vlen] = '\0';
            return;
        }
        p = line_end != NULL ? line_end + 1 : NULL;
    }
}

bool li_ffi_check_descriptor(const li_program *program,
                             const li_target_desc *target,
                             const char *expected_text, li_ffi_result *out)
{
    if (program == NULL || expected_text == NULL || out == NULL) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    li_buf desc;
    char hash_hex[17];
    if (!li_ffi_descriptor(program, target, &desc, hash_hex)) {
        out->oom = true;
        return false;
    }
    bool only_comments = true;
    for (size_t i = 0; i < desc.len; i++) {
        char c = (char)desc.data[i];
        if (c != ' ' && c != '\n' && c != '\r' && c != '\t' && c != '#') {
            only_comments = false;
            break;
        }
    }
    (void)only_comments;
    char exp_hash[64];
    char exp_abi[32];
    desc_field(expected_text, "hash", exp_hash, sizeof(exp_hash));
    desc_field(expected_text, "abi-version", exp_abi, sizeof(exp_abi));
    li_buf_free(&desc);
    bool ok = true;
    if (exp_hash[0] == '\0' || strcmp(exp_hash, hash_hex) != 0) {
        ffi_diag(out, 1, 1, "LI-FFI-0008",
                 "interface description hash mismatch (expected '%s', "
                 "computed '%s')",
                 exp_hash[0] != '\0' ? exp_hash : "<missing>", hash_hex);
        ok = false;
    }
    if (exp_abi[0] != '\0' && strcmp(exp_abi, "1") != 0) {
        ffi_diag(out, 1, 1, "LI-FFI-0008",
                 "interface ABI version mismatch (expected '%s', compiler '1')",
                 exp_abi);
        ok = false;
    }
    /* 中文：逐项核对 @link(abi_version/hash) 声明的期望值与描述文件。 */
    for (size_t i = 0; i < program->fn_count; i++) {
        const li_fn *fn = &program->fns[i];
        if (fn->ffi == NULL) {
            continue;
        }
        if (fn->ffi->has_abi_version && exp_abi[0] != '\0' &&
            strcmp(fn->ffi->abi_version, exp_abi) != 0) {
            ffi_diag(out, fn->line, fn->col, "LI-FFI-0008",
                     "ABI version '%s' does not match interface description "
                     "'%s'", fn->ffi->abi_version, exp_abi);
            ok = false;
        }
        if (fn->ffi->has_desc_hash && exp_hash[0] != '\0' &&
            strcmp(fn->ffi->desc_hash, exp_hash) != 0) {
            ffi_diag(out, fn->line, fn->col, "LI-FFI-0008",
                     "interface description hash '%s' does not match '%s'",
                     fn->ffi->desc_hash, exp_hash);
            ok = false;
        }
    }
    return ok;
}
