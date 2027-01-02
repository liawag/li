/* 中文：li 语义分析与类型检查实现（M2：类型系统与所有权子集）。 */
/* English: li semantic analysis and type checking (M2: type-system and ownership subset). */
#include "li/sema.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 中文：诊断类型文本缓冲刻意使用“尽力而为”构造——深层嵌套类型的文本在 64 字节
 * 缓冲内必然截断，snprintf 的安全截断正是预期行为；禁用 GCC -O2 下的
 * format-truncation 提醒（clang 与 ASan 构建不产生该提醒）。
 * English: Diagnostic type-text buffers are deliberately best-effort—the text of
 * deeply nested types necessarily truncates within 64-byte buffers, and snprintf's
 * safe truncation is the intended behavior; silence the GCC -O2 format-truncation
 * reminder (clang and ASan builds do not produce it). */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wformat-truncation"
#endif

#define LI_MAX_LOCALS 60
#define LI_MAX_TUPLE_ARITY 64

typedef struct {
    const char *name;
    size_t len;
    const li_type *type;
    int slot;
    bool is_mut;
    bool moved;           /* 中文：非 Copy 值已移动，读取即 LI-OWN-0001。 / English: non-Copy value was moved; reading it is LI-OWN-0001. */
    bool is_param;        /* 中文：形参；返回引用的来源判定用。 / English: parameter; used to judge return-reference sources. */
    bool borrowed_shared; /* 中文：语句级共享借用标记。 / English: statement-level shared borrow flag. */
    bool borrowed_mut;    /* 中文：语句级可变借用标记。 / English: statement-level mutable borrow flag. */
} local_var;

typedef struct {
    li_program *program;
    li_sema_result *out;
    local_var locals[LI_MAX_LOCALS];
    size_t local_count;
    int slot_high;
    int loop_depth;
    int unsafe_depth; /* 中文：>0 表示处于 unsafe { } 块或 unsafe fn 内。 / English: >0 inside an unsafe { } block or unsafe fn. */
    li_fn *fn;
    /* 中文：函数名哈希表（开放寻址；槽位存 fn_index + 1，0 表示空），消除按函数数量线性扫描的二次复杂度。 */
    /* English: function-name hash table (open addressing; slot holds fn_index + 1, 0 means empty) to remove quadratic linear scans over functions. */
    int *fn_slots;
    size_t fn_slot_cap;
    int *alias_slots;
    size_t alias_slot_cap;
    /* 中文：调用点类型参数推断表：键为类型参数（名字），值为具体类型。 / English: call-site type parameter inference table: keys are type parameters (names), values are concrete types. */
} sema;

static void sema_error(sema *s, uint32_t line, uint32_t col, const char *code,
                       const char *fmt, ...)
{
    li_sema_result *out = s->out;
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

static bool name_eq(const char *a, size_t alen, const char *b, size_t blen)
{
    return alen == blen && memcmp(a, b, alen) == 0;
}

static const li_struct_def *find_struct_def(const sema *s, const char *name,
                                            size_t len)
{
    if (s->program == NULL || name == NULL) {
        return NULL;
    }
    for (size_t i = 0; i < s->program->struct_count; i++) {
        const li_struct_def *sd = &s->program->structs[i];
        if (sd->len == len && memcmp(sd->name, name, len) == 0) {
            return sd;
        }
    }
    return NULL;
}

static const li_struct_def *struct_def_of_type(const sema *s,
                                               const li_type *t)
{
    if (t == NULL || t->kind != LI_TK_STRUCT) {
        return NULL;
    }
    return find_struct_def(s, t->param_name, t->param_len);
}

static bool struct_field_type_ok(const sema *s, const li_type *t)
{
    if (t == NULL) {
        return false;
    }
    if (t->kind == LI_TK_I32 || t->kind == LI_TK_BOOL ||
        t->kind == LI_TK_F32 || t->kind == LI_TK_F64) {
        return true;
    }
    return t->kind == LI_TK_STRUCT && struct_def_of_type(s, t) != NULL;
}

static size_t struct_flat_size_depth(const sema *s, const li_struct_def *sd,
                                     int depth)
{
    if (sd == NULL || depth > 16) {
        return 0;
    }
    size_t total = 0;
    for (size_t i = 0; i < sd->field_count; i++) {
        const li_type *ft = sd->fields[i].type;
        if (ft != NULL && ft->kind == LI_TK_STRUCT) {
            size_t sub = struct_flat_size_depth(
                s, struct_def_of_type(s, ft), depth + 1);
            if (sub == 0) {
                return 0;
            }
            total += sub;
        } else {
            total++;
        }
    }
    return total == 0 ? 1 : total;
}

static size_t struct_flat_size(const sema *s, const li_struct_def *sd)
{
    return struct_flat_size_depth(s, sd, 0);
}

/* 中文：FNV-1a 32 位哈希，用于函数名哈希表。 */
/* English: FNV-1a 32-bit hash for the function-name hash table. */
static uint32_t hash_name(const char *s, size_t len)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; i++) {
        h ^= (uint32_t)(unsigned char)s[i];
        h *= 16777619u;
    }
    return h;
}

/* 中文：按名字查找函数下标（未找到返回 -1）；表未建立时返回 -1。 */
/* English: Look up a function index by name (returns -1 when absent); returns -1 if the table is not built. */
static int fn_lookup(const sema *s, const char *name, size_t len)
{
    if (s->fn_slot_cap == 0 || s->fn_slots == NULL) {
        return -1;
    }
    size_t mask = s->fn_slot_cap - 1;
    size_t i = (size_t)hash_name(name, len) & mask;
    for (;;) {
        int v = s->fn_slots[i];
        if (v == 0) {
            break;
        }
        const li_fn *f = &s->program->fns[v - 1];
        if (name_eq(f->name, f->len, name, len)) {
            return v - 1;
        }
        i = (i + 1) & mask;
    }
    /* 中文：未命中规范名时查 @bilingual 别名表；别名解析到同一函数身份。 */
    /* English: On a canonical miss, search the @bilingual alias table; aliases resolve to the same function identity. */
    if (s->alias_slot_cap == 0 || s->alias_slots == NULL) {
        return -1;
    }
    mask = s->alias_slot_cap - 1;
    i = (size_t)hash_name(name, len) & mask;
    for (;;) {
        int v = s->alias_slots[i];
        if (v == 0) {
            return -1;
        }
        const li_fn *f = &s->program->fns[v - 1];
        if (f->bilingual_name != NULL &&
            name_eq(f->bilingual_name, f->bilingual_len, name, len)) {
            return v - 1;
        }
        i = (i + 1) & mask;
    }
}

/* 中文：把函数下标写入哈希表；若同名函数已存在则返回 false（重复定义）。 */
/* English: Insert a function index into the hash table; returns false when a same-named function already exists (duplicate definition). */
static bool fn_insert(sema *s, size_t index)
{
    const li_fn *f = &s->program->fns[index];
    size_t mask = s->fn_slot_cap - 1;
    size_t i = (size_t)hash_name(f->name, f->len) & mask;
    for (;;) {
        int v = s->fn_slots[i];
        if (v == 0) {
            s->fn_slots[i] = (int)index + 1;
            return true;
        }
        const li_fn *g = &s->program->fns[v - 1];
        if (name_eq(g->name, g->len, f->name, f->len)) {
            return false;
        }
        i = (i + 1) & mask;
    }
}

/* 中文：为 fn_count 个函数分配 2 的幂容量哈希表；分配失败返回 false。 */
/* English: Allocate a power-of-two hash table for fn_count functions; returns false on allocation failure. */
static bool fn_table_init(sema *s, size_t fn_count)
{
    if (fn_count == 0) {
        s->fn_slots = NULL;
        s->fn_slot_cap = 0;
        s->alias_slots = NULL;
        s->alias_slot_cap = 0;
        return true;
    }
    size_t cap = 16;
    while (cap < fn_count * 2) {
        if (cap > ((size_t)-1) / 2) {
            return false;
        }
        cap *= 2;
    }
    s->fn_slots = (int *)calloc(cap, sizeof(int));
    s->alias_slots = (int *)calloc(cap, sizeof(int));
    if (s->fn_slots == NULL || s->alias_slots == NULL) {
        free(s->fn_slots);
        free(s->alias_slots);
        s->fn_slots = NULL;
        s->alias_slots = NULL;
        return false;
    }
    s->fn_slot_cap = cap;
    s->alias_slot_cap = cap;
    return true;
}

/* 中文：插入 @bilingual 别名并检查与规范名/既有别名冲突（LI-BILINGUAL-0001）。 */
/* English: Insert a @bilingual alias and reject conflicts with canonical names or earlier aliases (LI-BILINGUAL-0001). */
static bool alias_insert(sema *s, size_t index)
{
    const li_fn *f = &s->program->fns[index];
    if (f->bilingual_name == NULL || f->bilingual_len == 0) {
        return true;
    }
    if (fn_lookup(s, f->bilingual_name, f->bilingual_len) >= 0) {
        return false;
    }
    size_t mask = s->alias_slot_cap - 1;
    size_t i = (size_t)hash_name(f->bilingual_name, f->bilingual_len) & mask;
    for (;;) {
        int v = s->alias_slots[i];
        if (v == 0) {
            s->alias_slots[i] = (int)index + 1;
            return true;
        }
        if (v == (int)index + 1) {
            return true;
        }
        i = (i + 1) & mask;
    }
}

static int find_local(sema *s, const char *name, size_t len)
{
    for (size_t i = s->local_count; i > 0; i--) {
        if (name_eq(s->locals[i - 1].name, s->locals[i - 1].len, name, len)) {
            return (int)(i - 1);
        }
    }
    return -1;
}

/* 中文：类型缓存节点；进程生命周期内只增不减，数量受程序规模约束。 */
/* English: Type cache node; grows monotonically for the process lifetime, bounded by program size. */
typedef struct tcache {
    struct tcache *next;
    li_type t;
} tcache;

static tcache *g_type_cache;

/* 中文：构造引用/指针/句柄类型（缓存去重）。 */
/* English: Construct a reference/pointer/handle type (cache-deduplicated). */
static const li_type *cons_type(li_type_kind kind, const li_type *elem)
{
    for (tcache *n = g_type_cache; n != NULL; n = n->next) {
        if (n->t.kind == kind && li_type_equal(n->t.elem, elem)) {
            return &n->t;
        }
    }
    tcache *n = (tcache *)malloc(sizeof(tcache));
    if (n == NULL) {
        return li_ty_error();
    }
    n->next = g_type_cache;
    n->t.kind = kind;
    n->t.elem = elem;
    n->t.elems = NULL;
    n->t.count = 0;
    n->t.array_len = 0;
    g_type_cache = n;
    return &n->t;
}

/* 中文：构造元组类型（缓存去重）。 */
/* English: Construct a tuple type (cache-deduplicated). */
static const li_type *cons_tuple(const li_type **elems, size_t count)
{
    for (tcache *n = g_type_cache; n != NULL; n = n->next) {
        if (n->t.kind != LI_TK_TUPLE || n->t.count != count) {
            continue;
        }
        bool same = true;
        for (size_t i = 0; i < count; i++) {
            if (!li_type_equal(n->t.elems[i], elems[i])) {
                same = false;
                break;
            }
        }
        if (same) {
            return &n->t;
        }
    }
    tcache *n = (tcache *)malloc(sizeof(tcache));
    if (n == NULL) {
        return li_ty_error();
    }
    const li_type **arr = NULL;
    if (count > 0) {
        arr = (const li_type **)malloc(count * sizeof(li_type *));
        if (arr == NULL) {
            free(n);
            return li_ty_error();
        }
        for (size_t i = 0; i < count; i++) {
            arr[i] = elems[i];
        }
    }
    n->next = g_type_cache;
    n->t.kind = LI_TK_TUPLE;
    n->t.elem = NULL;
    n->t.elems = arr;
    n->t.count = count;
    n->t.array_len = 0;
    g_type_cache = n;
    return &n->t;
}

/* 中文：构造数组类型（缓存去重）。 */
/* English: Construct an array type (cache-deduplicated). */
static const li_type *cons_array(const li_type *elem, uint64_t len)
{
    for (tcache *n = g_type_cache; n != NULL; n = n->next) {
        if (n->t.kind == LI_TK_ARRAY && n->t.array_len == len &&
            li_type_equal(n->t.elem, elem)) {
            return &n->t;
        }
    }
    tcache *n = (tcache *)malloc(sizeof(tcache));
    if (n == NULL) {
        return li_ty_error();
    }
    n->next = g_type_cache;
    n->t.kind = LI_TK_ARRAY;
    n->t.elem = elem;
    n->t.elems = NULL;
    n->t.count = 0;
    n->t.array_len = len;
    g_type_cache = n;
    return &n->t;
}

/* 中文：错误类型判定。 */
/* English: Error-type predicate. */
static bool is_err(const li_type *t)
{
    return t == NULL || t->kind == LI_TK_ERROR;
}

/* 中文：是否内存模式句柄类型。 */
/* English: Whether the type is a memory-mode handle. */
static bool is_handle(const li_type *t)
{
    return t != NULL &&
           (t->kind == LI_TK_GC || t->kind == LI_TK_RC || t->kind == LI_TK_ARC);
}

/* 中文：类型文本（诊断消息用，定长缓冲，递归深度受类型嵌套限制）。 */
/* English: Type text for diagnostics (fixed buffer; recursion bounded by type nesting). */
static void type_text(const li_type *t, char *buf, size_t cap)
{
    if (t == NULL) {
        snprintf(buf, cap, "?");
        return;
    }
    switch (t->kind) {
    case LI_TK_UNIT: snprintf(buf, cap, "()"); return;
    case LI_TK_NEVER: snprintf(buf, cap, "!"); return;
    case LI_TK_BOOL: snprintf(buf, cap, "bool"); return;
    case LI_TK_I8: snprintf(buf, cap, "i8"); return;
    case LI_TK_I16: snprintf(buf, cap, "i16"); return;
    case LI_TK_I32: snprintf(buf, cap, "i32"); return;
    case LI_TK_I64: snprintf(buf, cap, "i64"); return;
    case LI_TK_ISIZE: snprintf(buf, cap, "isize"); return;
    case LI_TK_U8: snprintf(buf, cap, "u8"); return;
    case LI_TK_U16: snprintf(buf, cap, "u16"); return;
    case LI_TK_U32: snprintf(buf, cap, "u32"); return;
    case LI_TK_U64: snprintf(buf, cap, "u64"); return;
    case LI_TK_USIZE: snprintf(buf, cap, "usize"); return;
    case LI_TK_F32: snprintf(buf, cap, "f32"); return;
    case LI_TK_F64: snprintf(buf, cap, "f64"); return;
    case LI_TK_STRUCT:
        if (t->param_name != NULL && t->param_len != 0) {
            snprintf(buf, cap, "%.*s", (int)t->param_len, t->param_name);
        } else {
            snprintf(buf, cap, "struct");
        }
        return;
    case LI_TK_CHAR: snprintf(buf, cap, "char"); return;
    case LI_TK_STR: snprintf(buf, cap, "str"); return;
    case LI_TK_REF:
    case LI_TK_MUT_REF:
    case LI_TK_RAW_CONST:
    case LI_TK_RAW_MUT:
    case LI_TK_GC:
    case LI_TK_RC:
    case LI_TK_ARC: {
        char sub[64];
        type_text(t->elem, sub, sizeof(sub));
        const char *pre;
        bool angle = false;
        switch (t->kind) {
        case LI_TK_REF: pre = "&"; break;
        case LI_TK_MUT_REF: pre = "&mut "; break;
        case LI_TK_RAW_CONST: pre = "*const "; break;
        case LI_TK_RAW_MUT: pre = "*mut "; break;
        case LI_TK_GC: pre = "Gc<"; angle = true; break;
        case LI_TK_RC: pre = "Rc<"; angle = true; break;
        default: pre = "Arc<"; angle = true; break;
        }
        if (angle) {
            snprintf(buf, cap, "%s%s>", pre, sub);
        } else {
            snprintf(buf, cap, "%s%s", pre, sub);
        }
        return;
    }
    case LI_TK_TUPLE: {
        size_t off = 0;
        off += (size_t)snprintf(buf + off, cap - off, "(");
        for (size_t i = 0; i < t->count && off + 1 < cap; i++) {
            char sub[48];
            type_text(t->elems[i], sub, sizeof(sub));
            off += (size_t)snprintf(buf + off, cap - off, "%s%s",
                                    i == 0 ? "" : ", ", sub);
        }
        snprintf(buf + off, cap - off, t->count == 1 ? ",)" : ")");
        return;
    }
    case LI_TK_ARRAY: {
        char sub[64];
        type_text(t->elem, sub, sizeof(sub));
        snprintf(buf, cap, "[%s; %llu]", sub,
                 (unsigned long long)t->array_len);
        return;
    }
    default:
        snprintf(buf, cap, "error");
        return;
    }
}

/* 中文：跨内存模式隐式转换检查：两个句柄模式不同则报 LI-TYPE-0072 并返回 true。 */
/* English: Cross-memory-mode implicit conversion check: different handle modes emit LI-TYPE-0072 and return true. */
static bool cross_memory_mode_error(sema *s, uint32_t line, uint32_t col,
                                    const li_type *actual,
                                    const li_type *expected)
{
    if (is_handle(actual) && is_handle(expected) &&
        actual->kind != expected->kind) {
        char a[64];
        char b[64];
        type_text(actual, a, sizeof(a));
        type_text(expected, b, sizeof(b));
        sema_error(s, line, col, "LI-TYPE-0072",
                   "implicit conversion across memory modes is not allowed "
                   "(%s -> %s)", a, b);
        return true;
    }
    return false;
}

/* 中文：整数字面量是否落在目标整数类型范围内（字面量非负，负号由一元运算承担）。 */
/* English: Whether an integer literal fits the target integer type (literals are non-negative; negation is unary). */
static bool int_fits(const li_type *t, uint64_t v)
{
    switch (t->kind) {
    case LI_TK_I8: return v <= 0x7Fu;
    case LI_TK_I16: return v <= 0x7FFFu;
    case LI_TK_I32: return v <= 0x7FFFFFFFu;
    case LI_TK_I64:
    case LI_TK_ISIZE: return v <= 0x7FFFFFFFFFFFFFFFllu;
    case LI_TK_U8: return v <= 0xFFu;
    case LI_TK_U16: return v <= 0xFFFFu;
    case LI_TK_U32: return v <= 0xFFFFFFFFllu;
    case LI_TK_U64:
    case LI_TK_USIZE: return true;
    default: return false;
    }
}

/* 中文：浮点字面量是否落在目标浮点类型范围内（不依赖 libm，手写 NaN/无穷判定）。 */
/* English: Whether a float literal fits the target float type (no libm; manual NaN/infinity checks). */
static bool float_fits(const li_type *t, double v)
{
    if (v != v) {
        return false; /* 中文：NaN。 / English: NaN. */
    }
    if (t->kind == LI_TK_F32) {
        return v <= 3.4028234663852886e+38 && v >= -3.4028234663852886e+38;
    }
    if (t->kind == LI_TK_F64) {
        return v <= 1.7976931348623157e+308 &&
               v >= -1.7976931348623157e+308;
    }
    return false;
}

/* 中文：若表达式是对非 Copy 局部变量的读取，把源标记为已移动。 */
/* English: If the expression reads a non-Copy local, mark the source as moved. */
static void mark_moved_if_ident(sema *s, const li_expr *e, const li_type *t)
{
    if (e == NULL || e->kind != LI_EXPR_IDENT || is_err(t) ||
        li_type_is_copy(t)) {
        return;
    }
    int vi = find_local(s, e->u.ident.name, e->u.ident.len);
    if (vi >= 0) {
        s->locals[vi].moved = true;
    }
}

static const li_type *check_expr(sema *s, li_expr *e,
                                 const li_type *expected);

static const li_type *check_expr_inner(sema *s, li_expr *e,
                                       const li_type *expected)
{
    switch (e->kind) {
    case LI_EXPR_INT: {
        uint64_t v = e->u.int_value;
        /* 中文：期望类型为整数时按期望收窄并做范围检查；否则回退 i32。 */
        /* English: Narrow to the expected integer type with a range check; otherwise fall back to i32. */
        if (expected != NULL && !is_err(expected) &&
            li_type_is_int(expected)) {
            if (!int_fits(expected, v)) {
                char name[16];
                type_text(expected, name, sizeof(name));
                sema_error(s, e->line, e->col, "LI-TYPE-0010",
                           "integer literal %llu out of range for %s",
                           (unsigned long long)v, name);
            }
            return expected;
        }
        if (!int_fits(li_ty_i32(), v)) {
            sema_error(s, e->line, e->col, "LI-TYPE-0010",
                       "integer literal %llu out of range for default type i32",
                       (unsigned long long)v);
        }
        return li_ty_i32();
    }
    case LI_EXPR_FLOAT: {
        double v = e->u.float_value;
        const li_type *ft = (expected != NULL && !is_err(expected) &&
                             li_type_is_float(expected))
                                ? expected
                                : (e->type != NULL && !is_err(e->type)
                                       ? e->type
                                       : li_ty_f64());
        if (!float_fits(ft, v)) {
            char name[16];
            type_text(ft, name, sizeof(name));
            sema_error(s, e->line, e->col, "LI-TYPE-0010",
                       "float literal %g out of range for %s", v, name);
        }
        return ft;
    }
    case LI_EXPR_CHAR:
        return li_ty_char();
    case LI_EXPR_BOOL:
        return li_ty_bool();
    case LI_EXPR_IDENT: {
        int idx = find_local(s, e->u.ident.name, e->u.ident.len);
        if (idx < 0) {
            sema_error(s, e->line, e->col, "LI-NAME-0001",
                       "undeclared variable '%.*s'",
                       (int)e->u.ident.len, e->u.ident.name);
            return li_ty_error();
        }
        local_var *v = &s->locals[idx];
        if (v->moved) {
            sema_error(s, e->line, e->col, "LI-OWN-0001",
                       "use of moved value '%.*s'",
                       (int)v->len, v->name);
            return v->type;
        }
        e->u.ident.slot = v->slot;
        return v->type;
    }
    case LI_EXPR_UNARY: {
        const li_type *t = check_expr(s, e->u.unary.operand, NULL);
        if (is_err(t)) {
            return li_ty_error();
        }
        int op = e->u.unary.op;
        if (op == LI_TT_MINUS) {
            if (li_type_is_int(t) || li_type_is_float(t)) {
                return t;
            }
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "unary '-' requires an integer or float operand");
            return li_ty_error();
        }
        if (op == LI_TT_BANG) {
            if (li_type_equal(t, li_ty_bool())) {
                return li_ty_bool();
            }
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "unary '!' requires bool");
            return li_ty_error();
        }
        return li_ty_error();
    }
    case LI_EXPR_BINARY: {
        const li_type *lt = check_expr(s, e->u.binary.lhs, expected);
        const li_type *rt = check_expr(s, e->u.binary.rhs, expected);
        if (is_err(lt) || is_err(rt)) {
            return li_ty_error();
        }
        int op = e->u.binary.op;
        bool numeric_same = li_type_equal(lt, rt) &&
                            (li_type_is_int(lt) || li_type_is_float(lt));
        if (op == LI_TT_PLUS || op == LI_TT_MINUS || op == LI_TT_STAR ||
            op == LI_TT_SLASH || op == LI_TT_PERCENT) {
            if (numeric_same) {
                return lt;
            }
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "arithmetic operators require same integer or float "
                       "operand types");
            return li_ty_error();
        }
        if (op == LI_TT_LT || op == LI_TT_LE || op == LI_TT_GT ||
            op == LI_TT_GE) {
            if (numeric_same) {
                return li_ty_bool();
            }
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "ordering comparisons require same integer or float "
                       "operand types");
            return li_ty_error();
        }
        if (op == LI_TT_EQEQ || op == LI_TT_NE) {
            if (li_type_equal(lt, rt)) {
                return li_ty_bool();
            }
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "equality operands must have the same type");
            return li_ty_error();
        }
        if (op == LI_TT_AMPAMP || op == LI_TT_PIPEPIPE) {
            if (li_type_equal(lt, li_ty_bool()) &&
                li_type_equal(rt, li_ty_bool())) {
                return li_ty_bool();
            }
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "logical operators require bool operands");
            return li_ty_error();
        }
        sema_error(s, e->line, e->col, "LI-TYPE-0001",
                   "unsupported binary operator in M2 subset");
        return li_ty_error();
    }
    case LI_EXPR_ASSIGN: {
        li_expr *target = e->u.assign.target;
        if (target == NULL) {
            sema_error(s, e->line, e->col, "LI-TYPE-0004",
                       "assignment target must be a variable");
            return li_ty_error();
        }
        if (target->kind == LI_EXPR_INDEX &&
            target->u.index.base != NULL &&
            target->u.index.base->kind == LI_EXPR_IDENT) {
            li_expr *base = target->u.index.base;
            int idx = find_local(s, base->u.ident.name, base->u.ident.len);
            if (idx < 0) {
                sema_error(s, base->line, base->col, "LI-NAME-0001",
                           "undeclared variable '%.*s'",
                           (int)base->u.ident.len, base->u.ident.name);
                return li_ty_error();
            }
            local_var *v = &s->locals[idx];
            if (v->type == NULL || v->type->kind != LI_TK_ARRAY ||
                target->u.index.index == NULL) {
                sema_error(s, target->line, target->col, "LI-TYPE-0001",
                           "array assignment requires a local array");
                return li_ty_error();
            }
            const li_type *it = check_expr(s, target->u.index.index, NULL);
            if (is_err(it) || !li_type_is_int(it)) {
                sema_error(s, target->line, target->col, "LI-TYPE-0001",
                           "array index must be an integer");
                return li_ty_error();
            }
            if (target->u.index.index->kind == LI_EXPR_INT &&
                target->u.index.index->u.int_value >= v->type->array_len) {
                sema_error(s, target->line, target->col, "LI-TYPE-0001",
                           "constant array index out of range");
                return li_ty_error();
            }
            if (!v->is_mut) {
                sema_error(s, target->line, target->col, "LI-OWN-0001",
                           "cannot assign to immutable array variable '%.*s'",
                           (int)v->len, v->name);
            }
            base->u.ident.slot = v->slot;
            base->type = v->type;
            target->type = v->type->elem;
            const li_type *vt = check_expr(s, e->u.assign.value, v->type->elem);
            if (is_err(vt)) {
                return li_ty_error();
            }
            if (!li_type_equal(vt, v->type->elem)) {
                sema_error(s, e->line, e->col, "LI-TYPE-0001",
                           "assignment type does not match array element type");
                return li_ty_error();
            }
            return v->type->elem;
        }
        if (target->kind == LI_EXPR_FIELD &&
            target->u.field.base != NULL &&
            target->u.field.base->kind == LI_EXPR_IDENT) {
            li_expr *base = target->u.field.base;
            int idx = find_local(s, base->u.ident.name, base->u.ident.len);
            if (idx < 0) {
                sema_error(s, base->line, base->col, "LI-NAME-0001",
                           "undeclared variable '%.*s'",
                           (int)base->u.ident.len, base->u.ident.name);
                return li_ty_error();
            }
            local_var *v = &s->locals[idx];
            const li_struct_def *sd = struct_def_of_type(s, v->type);
            if (sd == NULL || !target->u.field.named) {
                sema_error(s, target->line, target->col, "LI-TYPE-0001",
                           "field assignment requires a struct local");
                return li_ty_error();
            }
            if (!v->is_mut) {
                sema_error(s, target->line, target->col, "LI-OWN-0001",
                           "cannot assign to immutable struct variable '%.*s'",
                           (int)v->len, v->name);
            }
            size_t fi = sd->field_count;
            for (size_t k = 0; k < sd->field_count; k++) {
                if (name_eq(sd->fields[k].name, sd->fields[k].len,
                            target->u.field.name,
                            target->u.field.name_len)) {
                    fi = k;
                    break;
                }
            }
            if (fi == sd->field_count) {
                sema_error(s, target->line, target->col, "LI-TYPE-0001",
                           "unknown struct field in assignment");
                return li_ty_error();
            }
            target->u.field.field_index = fi;
            base->u.ident.slot = v->slot;
            target->type = sd->fields[fi].type;
            const li_type *vt = check_expr(s, e->u.assign.value,
                                           sd->fields[fi].type);
            if (is_err(vt)) {
                return li_ty_error();
            }
            if (!li_type_equal(vt, sd->fields[fi].type)) {
                sema_error(s, e->line, e->col, "LI-TYPE-0001",
                           "assignment type does not match struct field type");
                return li_ty_error();
            }
            return sd->fields[fi].type;
        }
        if (target->kind == LI_EXPR_IDENT) {
            int idx = find_local(s, target->u.ident.name, target->u.ident.len);
            if (idx < 0) {
                sema_error(s, target->line, target->col, "LI-NAME-0001",
                           "undeclared variable '%.*s'",
                           (int)target->u.ident.len, target->u.ident.name);
                return li_ty_error();
            }
            local_var *v = &s->locals[idx];
            if (!v->is_mut) {
                sema_error(s, target->line, target->col, "LI-OWN-0001",
                           "cannot assign to immutable variable '%.*s'",
                           (int)v->len, v->name);
            }
            target->u.ident.slot = v->slot;
            target->type = v->type;
            const li_type *vt = check_expr(s, e->u.assign.value, v->type);
            if (is_err(vt)) {
                return li_ty_error();
            }
            if (!li_type_equal(vt, v->type)) {
                if (!cross_memory_mode_error(s, e->line, e->col, vt, v->type)) {
                    sema_error(s, e->line, e->col, "LI-TYPE-0001",
                               "assignment type mismatch");
                }
                return li_ty_error();
            }
            /* 中文：非 Copy 赋值是移动：源标记已移动，目标重新初始化。 */
            /* English: Non-Copy assignment moves: mark the source moved and reinitialize the target. */
            mark_moved_if_ident(s, e->u.assign.value, vt);
            v->moved = false;
            return vt;
        }
        if (target->kind == LI_EXPR_DEREF) {
            const li_type *ot = check_expr(s, target->u.deref.operand, NULL);
            if (is_err(ot)) {
                return li_ty_error();
            }
            if (ot->kind == LI_TK_MUT_REF) {
                li_expr *op = target->u.deref.operand;
                if (op->kind == LI_EXPR_IDENT) {
                    int idx = find_local(s, op->u.ident.name, op->u.ident.len);
                    if (idx >= 0 && !s->locals[idx].is_mut) {
                        sema_error(s, op->line, op->col, "LI-OWN-0001",
                                   "cannot write through a shared borrow of "
                                   "immutable variable '%.*s'",
                                   (int)s->locals[idx].len,
                                   s->locals[idx].name);
                    }
                }
                const li_type *vt =
                    check_expr(s, e->u.assign.value, ot->elem);
                if (is_err(vt)) {
                    return li_ty_error();
                }
                if (!li_type_equal(vt, ot->elem)) {
                    if (!cross_memory_mode_error(s, e->line, e->col, vt,
                                                 ot->elem)) {
                        sema_error(s, e->line, e->col, "LI-TYPE-0001",
                                   "assignment through mutable reference type "
                                   "mismatch");
                    }
                    return li_ty_error();
                }
                mark_moved_if_ident(s, e->u.assign.value, vt);
                return vt;
            }
            if (ot->kind == LI_TK_RAW_MUT) {
                if (s->unsafe_depth == 0) {
                    sema_error(s, e->line, e->col, "LI-UNSAFE-0001",
                               "write through a raw pointer outside unsafe "
                               "context");
                }
                const li_type *vt =
                    check_expr(s, e->u.assign.value, ot->elem);
                if (is_err(vt)) {
                    return li_ty_error();
                }
                if (!li_type_equal(vt, ot->elem)) {
                    sema_error(s, e->line, e->col, "LI-TYPE-0001",
                               "assignment through raw pointer type mismatch");
                    return li_ty_error();
                }
                mark_moved_if_ident(s, e->u.assign.value, vt);
                return vt;
            }
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "cannot assign through this dereference");
            return li_ty_error();
        }
        sema_error(s, target->line, target->col, "LI-TYPE-0004",
                   "assignment target must be a variable");
        return li_ty_error();
    }
    case LI_EXPR_CALL: {
        int fn_index = fn_lookup(s, e->u.call.name, e->u.call.len);
        if (fn_index < 0) {
            sema_error(s, e->line, e->col, "LI-NAME-0001",
                       "undeclared function '%.*s'",
                       (int)e->u.call.len, e->u.call.name);
            return li_ty_error();
        }
        li_fn *callee = &s->program->fns[fn_index];
        e->u.call.fn_index = fn_index;
        if (li_fn_is_extern(callee) && s->unsafe_depth == 0) {
            sema_error(s, e->line, e->col, "LI-UNSAFE-0001",
                       "call to extern function '%.*s' outside unsafe context",
                       (int)e->u.call.len, e->u.call.name);
        }

        /* 中文：泛型基础（调用点类型参数推断）。 / English: generics basics (call-site type argument inference). */
        /* 中文：推断表：形参中出现的类型参数类型 → 由实参推断出的具体类型。 / English: inference table: type-parameter types appearing in parameters → concrete types inferred from arguments. */
        const li_type *tp_param[8];
        const li_type *tp_actual[8];
        size_t tp_count = 0;
        bool generic_call = callee->type_param_count != 0;

        for (size_t i = 0; i < e->u.call.arg_count; i++) {
            const li_type *pt =
                i < callee->param_count ? callee->params[i].type : NULL;
            /* 中文：形参是类型参数时不设期望类型（具体类型由推断决定）。 / English: no expected type when the parameter is a type parameter (its concrete type is decided by inference). */
            const li_type *arg_expected =
                (pt != NULL && pt->kind == LI_TK_TYPE_PARAM) ? NULL : pt;
            const li_type *at = check_expr(s, e->u.call.args[i], arg_expected);
            e->u.call.args[i]->type = at;
        }

        /* 中文：从实参类型推断类型参数的实际类型；同名类型参数的多个实参必须一致。 / English: infer concrete types from argument types; multiple arguments for the same type parameter must agree. */
        if (generic_call) {
            for (size_t i = 0;
                 i < e->u.call.arg_count && i < callee->param_count; i++) {
                const li_type *pt = callee->params[i].type;
                if (pt == NULL || pt->kind != LI_TK_TYPE_PARAM) {
                    continue;
                }
                const li_type *at = e->u.call.args[i]->type;
                if (is_err(at)) {
                    continue;
                }
                bool found = false;
                for (size_t j = 0; j < tp_count; j++) {
                    if (li_type_equal(pt, tp_param[j])) {
                        found = true;
                        if (tp_actual[j] != NULL &&
                            !li_type_equal(tp_actual[j], at)) {
                            sema_error(
                                s, e->line, e->col, "LI-TYPE-0031",
                                "type parameter '%.*s' inferred as conflicting "
                                "types in call to '%.*s'",
                                (int)pt->param_len, pt->param_name,
                                (int)callee->len, callee->name);
                        }
                        break;
                    }
                }
                if (!found && tp_count < 8) {
                    tp_param[tp_count] = pt;
                    tp_actual[tp_count] = at;
                    tp_count++;
                }
            }
        }
        if (e->u.call.arg_count > 8) {
            sema_error(s, e->line, e->col, "LI-TYPE-0002",
                       "at most 8 arguments are supported in M2 subset");
        }
        bool variadic = callee->ffi != NULL && callee->ffi->is_variadic;
        if (e->u.call.arg_count != callee->param_count &&
            !(variadic && e->u.call.arg_count > callee->param_count)) {
            sema_error(s, e->line, e->col, "LI-TYPE-0002",
                       "function '%.*s' expects %zu arguments, got %zu",
                       (int)callee->len, callee->name, callee->param_count,
                       e->u.call.arg_count);
            return callee->return_type;
        }
        if (variadic) {
            for (size_t i = callee->param_count; i < e->u.call.arg_count; i++) {
                const li_type *at = e->u.call.args[i]->type;
                if (at != NULL && at->kind == LI_TK_BOOL) {
                    sema_error(s, e->u.call.args[i]->line,
                               e->u.call.args[i]->col, "LI-FFI-0004",
                               "variadic argument %zu of type bool requires "
                               "explicit C default promotion to i32", i + 1);
                }
            }
        }
        for (size_t i = 0; i < e->u.call.arg_count && i < callee->param_count; i++) {
            const li_type *at = e->u.call.args[i]->type;
            const li_type *pt = callee->params[i].type;
            if (is_err(at)) {
                continue;
            }
            /* 中文：泛型基础：形参是类型参数时，实参即定义其类型，跳过相等检查。 / English: generics basics: when the parameter is a type parameter, the argument defines its type; skip the equality check. */
            if (pt != NULL && pt->kind == LI_TK_TYPE_PARAM) {
                continue;
            }
            if (!li_type_equal(at, pt)) {
                if (!cross_memory_mode_error(s, e->u.call.args[i]->line,
                                             e->u.call.args[i]->col, at,
                                             pt)) {
                    sema_error(s, e->u.call.args[i]->line,
                               e->u.call.args[i]->col, "LI-TYPE-0002",
                               "argument %zu type mismatch", i + 1);
                }
                continue;
            }
            /* 中文：按值传参对非 Copy 类型是移动。 / English: Pass-by-value moves non-Copy types. */
            mark_moved_if_ident(s, e->u.call.args[i], at);
        }
        /* 中文：泛型基础：返回类型是类型参数时，返回推断出的实际类型；无法推断则 LI-TYPE-0031。 / English: generics basics: when the return type is a type parameter, return the inferred concrete type; LI-TYPE-0031 if it cannot be inferred. */
        if (generic_call && callee->return_type != NULL &&
            callee->return_type->kind == LI_TK_TYPE_PARAM) {
            for (size_t j = 0; j < tp_count; j++) {
                if (li_type_equal(callee->return_type, tp_param[j])) {
                    if (tp_actual[j] == NULL) {
                        sema_error(s, e->line, e->col, "LI-TYPE-0031",
                                   "cannot infer type parameter '%.*s' in "
                                   "call to '%.*s'",
                                   (int)callee->return_type->param_len,
                                   callee->return_type->param_name,
                                   (int)callee->len, callee->name);
                        return li_ty_error();
                    }
                    return tp_actual[j];
                }
            }
            sema_error(s, e->line, e->col, "LI-TYPE-0031",
                       "cannot infer type parameter '%.*s' in call to '%.*s'",
                       (int)callee->return_type->param_len,
                       callee->return_type->param_name,
                       (int)callee->len, callee->name);
            return li_ty_error();
        }
        return callee->return_type;
    }
    case LI_EXPR_BORROW: {
        li_expr *tg = e->u.borrow.target;
        if (tg == NULL) {
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "borrow target is missing");
            return li_ty_error();
        }
        const li_type *tt = check_expr(s, tg, NULL);
        if (is_err(tt)) {
            return li_ty_error();
        }
        if (tg->kind != LI_EXPR_IDENT && tg->kind != LI_EXPR_DEREF &&
            tg->kind != LI_EXPR_INDEX && tg->kind != LI_EXPR_FIELD &&
            tg->kind != LI_EXPR_BORROW) {
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "cannot borrow this expression (expected a place)");
            return cons_type(e->u.borrow.is_mut ? LI_TK_MUT_REF : LI_TK_REF,
                             tt);
        }
        if (tg->kind == LI_EXPR_IDENT) {
            int idx = find_local(s, tg->u.ident.name, tg->u.ident.len);
            if (idx < 0) {
                sema_error(s, tg->line, tg->col, "LI-NAME-0001",
                           "undeclared variable '%.*s'",
                           (int)tg->u.ident.len, tg->u.ident.name);
                return li_ty_error();
            }
            local_var *v = &s->locals[idx];
            tg->u.ident.slot = v->slot;
            if (v->moved) {
                sema_error(s, e->line, e->col, "LI-OWN-0001",
                           "cannot borrow moved value '%.*s'",
                           (int)v->len, v->name);
                return cons_type(e->u.borrow.is_mut ? LI_TK_MUT_REF
                                                    : LI_TK_REF, tt);
            }
            if (e->u.borrow.is_mut) {
                if (!v->is_mut) {
                    sema_error(s, e->line, e->col, "LI-OWN-0001",
                               "cannot borrow immutable variable '%.*s' as "
                               "mutable", (int)v->len, v->name);
                } else if (v->borrowed_shared || v->borrowed_mut) {
                    sema_error(s, e->line, e->col, "LI-BORROW-0010",
                               "conflicting mutable borrow of '%.*s'",
                               (int)v->len, v->name);
                } else {
                    v->borrowed_mut = true;
                }
            } else {
                if (v->borrowed_mut) {
                    sema_error(s, e->line, e->col, "LI-BORROW-0010",
                               "cannot share-borrow '%.*s' while it is "
                               "mutably borrowed", (int)v->len, v->name);
                } else {
                    v->borrowed_shared = true;
                }
            }
        }
        return cons_type(e->u.borrow.is_mut ? LI_TK_MUT_REF : LI_TK_REF, tt);
    }
    case LI_EXPR_DEREF: {
        const li_type *ot = check_expr(s, e->u.deref.operand, NULL);
        if (is_err(ot)) {
            return li_ty_error();
        }
        switch (ot->kind) {
        case LI_TK_REF:
        case LI_TK_MUT_REF:
            return ot->elem;
        case LI_TK_RAW_CONST:
        case LI_TK_RAW_MUT:
            if (s->unsafe_depth == 0) {
                sema_error(s, e->line, e->col, "LI-UNSAFE-0001",
                           "raw pointer dereference outside unsafe context");
            }
            return ot->elem;
        case LI_TK_GC:
        case LI_TK_RC:
        case LI_TK_ARC:
            return ot->elem;
        default:
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "cannot dereference this type");
            return li_ty_error();
        }
    }
    case LI_EXPR_TUPLE: {
        size_t n = e->u.tuple.count;
        if (n == 0) {
            return li_ty_unit();
        }
        if (n > LI_MAX_TUPLE_ARITY) {
            sema_error(s, e->line, e->col, "LI-TYPE-0005",
                       "tuple literal exceeds the pilot element limit (%d)",
                       LI_MAX_TUPLE_ARITY);
            return li_ty_error();
        }
        const li_type *elems[LI_MAX_TUPLE_ARITY];
        bool any_err = false;
        for (size_t i = 0; i < n; i++) {
            const li_type *item_expected =
                (expected != NULL && !is_err(expected) &&
                 expected->kind == LI_TK_TUPLE && expected->count == n)
                    ? expected->elems[i]
                    : NULL;
            elems[i] = check_expr(s, e->u.tuple.items[i], item_expected);
            if (is_err(elems[i])) {
                any_err = true;
            }
        }
        if (any_err) {
            return li_ty_error();
        }
        return cons_tuple(elems, n);
    }
    case LI_EXPR_ARRAY: {
        size_t n = e->u.array.count;
        if (n == 0) {
            sema_error(s, e->line, e->col, "LI-TYPE-0020",
                       "array element type cannot be determined from an empty "
                       "array literal");
            return li_ty_error();
        }
        if (n > LI_MAX_TUPLE_ARITY) {
            sema_error(s, e->line, e->col, "LI-TYPE-0005",
                       "array literal exceeds the pilot element limit (%d)",
                       LI_MAX_TUPLE_ARITY);
            return li_ty_error();
        }
        const li_type *exp_elem =
            (expected != NULL && !is_err(expected) &&
             expected->kind == LI_TK_ARRAY && expected->array_len == n)
                ? expected->elem
                : NULL;
        const li_type *first =
            check_expr(s, e->u.array.items[0], exp_elem);
        if (is_err(first)) {
            return li_ty_error();
        }
        for (size_t i = 1; i < n; i++) {
            const li_type *ti =
                check_expr(s, e->u.array.items[i], exp_elem);
            if (is_err(ti)) {
                return li_ty_error();
            }
            if (!li_type_equal(ti, first)) {
                sema_error(s, e->u.array.items[i]->line,
                           e->u.array.items[i]->col, "LI-TYPE-0001",
                           "array literal elements must have the same type");
                return li_ty_error();
            }
        }
        return cons_array(first, (uint64_t)n);
    }
    case LI_EXPR_INDEX: {
        const li_type *bt = check_expr(s, e->u.index.base, NULL);
        const li_type *it = check_expr(s, e->u.index.index, NULL);
        if (is_err(bt) || is_err(it)) {
            return li_ty_error();
        }
        if (bt->kind != LI_TK_ARRAY) {
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "indexing requires an array type in M2 subset");
            return li_ty_error();
        }
        if (!li_type_is_int(it)) {
            sema_error(s, e->u.index.index->line, e->u.index.index->col,
                       "LI-TYPE-0001", "array index must be an integer");
            return li_ty_error();
        }
        if (e->u.index.base->kind != LI_EXPR_IDENT) {
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "array access requires a local array");
            return li_ty_error();
        }
        if (e->u.index.index->kind == LI_EXPR_INT &&
            e->u.index.index->u.int_value >= bt->array_len) {
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "constant array index out of range");
            return li_ty_error();
        }
        return bt->elem;
    }
    case LI_EXPR_FIELD: {
        const li_type *bt = check_expr(s, e->u.field.base, NULL);
        if (is_err(bt)) {
            return li_ty_error();
        }
        if (bt->kind == LI_TK_STRUCT) {
            const li_struct_def *sd = struct_def_of_type(s, bt);
            if (sd == NULL) {
                sema_error(s, e->line, e->col, "LI-TYPE-0001",
                           "unknown struct type");
                return li_ty_error();
            }
            if (!e->u.field.named) {
                sema_error(s, e->line, e->col, "LI-TYPE-0001",
                           "struct field access requires a field name");
                return li_ty_error();
            }
            for (size_t i = 0; i < sd->field_count; i++) {
                if (name_eq(sd->fields[i].name, sd->fields[i].len,
                            e->u.field.name, e->u.field.name_len)) {
                    e->u.field.field_index = i;
                    return sd->fields[i].type;
                }
            }
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "unknown field '%.*s' on struct '%.*s'",
                       (int)e->u.field.name_len, e->u.field.name,
                       (int)sd->len, sd->name);
            return li_ty_error();
        }
        if (bt->kind != LI_TK_TUPLE) {
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "field access requires a tuple or struct type");
            return li_ty_error();
        }
        if (e->u.field.named) {
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "named field access requires a struct type");
            return li_ty_error();
        }
        if (e->u.field.field_index >= bt->count) {
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "tuple field index out of range");
            return li_ty_error();
        }
        return bt->elems[e->u.field.field_index];
    }
    case LI_EXPR_STRUCT_LIT: {
        const li_struct_def *sd = find_struct_def(
            s, e->u.struct_lit.name, e->u.struct_lit.len);
        if (sd == NULL) {
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "unknown struct '%.*s'",
                       (int)e->u.struct_lit.len, e->u.struct_lit.name);
            return li_ty_error();
        }
        bool seen[64] = { false };
        if (sd->field_count > 64) {
            sema_error(s, e->line, e->col, "LI-TYPE-0005",
                       "struct has too many fields");
            return li_ty_error();
        }
        for (uint32_t i = 0; i < e->u.struct_lit.count; i++) {
            size_t fi = sd->field_count;
            for (size_t k = 0; k < sd->field_count; k++) {
                if (name_eq(sd->fields[k].name, sd->fields[k].len,
                            e->u.struct_lit.field_names[i],
                            e->u.struct_lit.field_lens[i])) {
                    fi = k;
                    break;
                }
            }
            if (fi == sd->field_count) {
                sema_error(s, e->line, e->col, "LI-TYPE-0001",
                           "unknown field in struct literal");
                continue;
            }
            if (seen[fi]) {
                sema_error(s, e->line, e->col, "LI-TYPE-0001",
                           "duplicate field in struct literal");
                continue;
            }
            seen[fi] = true;
            const li_type *vt = check_expr(s, e->u.struct_lit.values[i],
                                           sd->fields[fi].type);
            if (!is_err(vt) &&
                !li_type_equal(vt, sd->fields[fi].type)) {
                sema_error(s, e->u.struct_lit.values[i]->line,
                           e->u.struct_lit.values[i]->col, "LI-TYPE-0001",
                           "struct field initializer type mismatch");
            }
        }
        for (size_t k = 0; k < sd->field_count; k++) {
            if (!seen[k]) {
                sema_error(s, e->line, e->col, "LI-TYPE-0001",
                           "missing field '%.*s' in struct literal",
                           (int)sd->fields[k].len, sd->fields[k].name);
            }
        }
        return sd->type;
    }
    }
    return li_ty_error();
}

static const li_type *check_expr(sema *s, li_expr *e,
                                 const li_type *expected)
{
    if (e == NULL) {
        return li_ty_error();
    }
    e->type = check_expr_inner(s, e, expected);
    return e->type;
}

static bool block_contains_break(const li_block *b)
{
    if (b == NULL) {
        return false;
    }
    for (size_t i = 0; i < b->stmt_count; i++) {
        const li_stmt *s = b->stmts[i];
        if (s->kind == LI_STMT_BREAK) {
            return true;
        }
        if (s->kind == LI_STMT_IF) {
            if (block_contains_break(s->u.if_stmt.then_block) ||
                block_contains_break(s->u.if_stmt.else_block)) {
                return true;
            }
        }
        /* 中文：内层循环中的 break 不跳出外层循环。 */
        /* English: A break inside a nested loop does not exit the outer loop. */
    }
    return false;
}

static bool block_always_returns(const li_block *b)
{
    if (b == NULL || b->stmt_count == 0) {
        return false;
    }
    /* 中文：块内任一语句若在所有路径上返回/发散，则后续语句不可达，块不会落到末尾。 */
    /* English: if any statement returns/diverges on all paths, following statements are unreachable and the block cannot fall through. */
    for (size_t i = 0; i < b->stmt_count; i++) {
        const li_stmt *st = b->stmts[i];
        if (st->kind == LI_STMT_RETURN) {
            return true;
        }
        if (st->kind == LI_STMT_IF && st->u.if_stmt.else_block != NULL) {
            if (block_always_returns(st->u.if_stmt.then_block) &&
                block_always_returns(st->u.if_stmt.else_block)) {
                return true;
            }
        }
        if (st->kind == LI_STMT_LOOP) {
            if (!block_contains_break(st->u.loop_stmt.body)) {
                return true;
            }
        }
    }
    return false;
}

static void check_block(sema *s, const li_block *block,
                        const li_type *expected_ret);

/* 中文：语句级借用跟踪（保守）：每条语句开始前清除借用标记，借用存活到所在语句结束。 */
/* English: Statement-level borrow tracking (conservative): clear borrow flags before each statement; a borrow lives until the end of its enclosing statement. */
static void reset_borrows(sema *s)
{
    for (size_t i = 0; i < s->local_count; i++) {
        s->locals[i].borrowed_shared = false;
        s->locals[i].borrowed_mut = false;
    }
}

static void check_stmt(sema *s, const li_stmt *stmt,
                       const li_type *expected_ret)
{
    switch (stmt->kind) {
    case LI_STMT_LET: {
        const li_type *decl =
            stmt->u.let.has_type ? stmt->u.let.declared_type : NULL;
        const li_type *init_type = li_ty_error();
        if (stmt->u.let.init != NULL) {
            init_type = check_expr(s, stmt->u.let.init, decl);
        }
        const li_type *final_type =
            (decl != NULL && !is_err(decl)) ? decl : init_type;
        if (decl != NULL && !is_err(decl) && !is_err(init_type) &&
            !li_type_equal(init_type, decl)) {
            if (!cross_memory_mode_error(s, stmt->line, stmt->col, init_type,
                                         decl)) {
                sema_error(s, stmt->line, stmt->col, "LI-TYPE-0001",
                           "let initializer type does not match annotation");
            }
        }
        if (is_err(final_type)) {
            final_type = li_ty_i32();
        }
        size_t slots_needed = 1;
        const li_struct_def *let_sd = struct_def_of_type(s, final_type);
        if (final_type != NULL && final_type->kind == LI_TK_ARRAY) {
            if (stmt->u.let.init == NULL ||
                stmt->u.let.init->kind != LI_EXPR_ARRAY) {
                sema_error(s, stmt->line, stmt->col, "LI-TYPE-0001",
                           "array locals must be initialized by an array literal");
            }
            slots_needed = final_type->array_len == 0
                               ? 1
                               : (size_t)final_type->array_len;
        } else if (let_sd != NULL) {
            if (stmt->u.let.init == NULL ||
                stmt->u.let.init->kind != LI_EXPR_STRUCT_LIT) {
                sema_error(s, stmt->line, stmt->col, "LI-TYPE-0001",
                           "struct locals must be initialized by a struct literal");
            }
            slots_needed = struct_flat_size(s, let_sd);
        }
        if (s->local_count >= LI_MAX_LOCALS ||
            s->slot_high + (int)slots_needed > LI_MAX_LOCALS) {
            sema_error(s, stmt->line, stmt->col, "LI-TYPE-0005",
                       "too many local variables in one function (limit %d)",
                       LI_MAX_LOCALS);
            return;
        }
        /* 中文：let 初始化对非 Copy 局部变量是移动（类型一致时才标记，避免级联误报）。 */
        /* English: A let initializer moves a non-Copy local (marked only when types agree, to avoid cascades). */
        if (stmt->u.let.init != NULL && !is_err(init_type) &&
            (decl == NULL || is_err(decl) || li_type_equal(init_type, decl))) {
            mark_moved_if_ident(s, stmt->u.let.init, final_type);
        }
        int slot = s->slot_high;
        s->slot_high += (int)slots_needed;
        local_var *v = &s->locals[s->local_count++];
        v->name = stmt->u.let.name;
        v->len = stmt->u.let.len;
        v->type = final_type;
        v->slot = slot;
        v->is_mut = stmt->u.let.is_mut;
        v->moved = false;
        v->is_param = false;
        v->borrowed_shared = false;
        v->borrowed_mut = false;
        /* 中文：把槽位写回语句节点。 / English: Write the slot back into the statement node. */
        ((li_stmt *)stmt)->u.let.slot = slot;
        break;
    }
    case LI_STMT_RETURN: {
        const li_type *actual = li_ty_unit();
        if (stmt->u.ret.value != NULL) {
            actual = check_expr(s, stmt->u.ret.value, expected_ret);
            /* 中文：返回对局部变量的借用是 LI-BORROW-0011；形参或更长寿来源允许。 */
            /* English: Returning a borrow of a local is LI-BORROW-0011; parameters or longer-lived sources are allowed. */
            if (stmt->u.ret.value->kind == LI_EXPR_BORROW) {
                li_expr *tg = stmt->u.ret.value->u.borrow.target;
                if (tg != NULL && tg->kind == LI_EXPR_IDENT) {
                    int idx = find_local(s, tg->u.ident.name, tg->u.ident.len);
                    if (idx >= 0 && !s->locals[idx].is_param) {
                        sema_error(s, stmt->line, stmt->col, "LI-BORROW-0011",
                                   "returned reference borrows local variable "
                                   "'%.*s'", (int)s->locals[idx].len,
                                   s->locals[idx].name);
                    }
                }
            }
            mark_moved_if_ident(s, stmt->u.ret.value, actual);
        }
        if (!is_err(actual) && !is_err(expected_ret) &&
            !li_type_equal(actual, expected_ret)) {
            if (!cross_memory_mode_error(s, stmt->line, stmt->col, actual,
                                         expected_ret)) {
                sema_error(s, stmt->line, stmt->col, "LI-TYPE-0001",
                           "return type mismatch");
            }
        }
        break;
    }
    case LI_STMT_EXPR:
        (void)check_expr(s, stmt->u.expr.value, NULL);
        break;
    case LI_STMT_IF: {
        (void)check_expr(s, stmt->u.if_stmt.cond, NULL);
        if (stmt->u.if_stmt.cond != NULL &&
            !is_err(stmt->u.if_stmt.cond->type) &&
            !li_type_equal(stmt->u.if_stmt.cond->type, li_ty_bool())) {
            sema_error(s, stmt->u.if_stmt.cond->line,
                       stmt->u.if_stmt.cond->col, "LI-TYPE-0001",
                       "if condition must be bool");
        }
        check_block(s, stmt->u.if_stmt.then_block, expected_ret);
        if (stmt->u.if_stmt.else_block != NULL) {
            check_block(s, stmt->u.if_stmt.else_block, expected_ret);
        }
        break;
    }
    case LI_STMT_WHILE: {
        (void)check_expr(s, stmt->u.while_stmt.cond, NULL);
        if (stmt->u.while_stmt.cond != NULL &&
            !is_err(stmt->u.while_stmt.cond->type) &&
            !li_type_equal(stmt->u.while_stmt.cond->type, li_ty_bool())) {
            sema_error(s, stmt->u.while_stmt.cond->line,
                       stmt->u.while_stmt.cond->col, "LI-TYPE-0001",
                       "while condition must be bool");
        }
        s->loop_depth++;
        check_block(s, stmt->u.while_stmt.body, expected_ret);
        s->loop_depth--;
        break;
    }
    case LI_STMT_LOOP:
        s->loop_depth++;
        check_block(s, stmt->u.loop_stmt.body, expected_ret);
        s->loop_depth--;
        break;
    case LI_STMT_UNSAFE:
        /* 中文：unsafe { } 块提升 unsafe 深度；不关闭所有权/借用/类型检查。 */
        /* English: unsafe { } blocks raise the unsafe depth; they do not disable ownership/borrow/type checks. */
        s->unsafe_depth++;
        check_block(s, stmt->u.unsafe_stmt.body, expected_ret);
        s->unsafe_depth--;
        break;
    case LI_STMT_BREAK:
    case LI_STMT_CONTINUE:
        if (s->loop_depth == 0) {
            sema_error(s, stmt->line, stmt->col, "LI-TYPE-0006",
                       "break/continue outside a loop");
        }
        break;
    }
}

static void check_block(sema *s, const li_block *block,
                        const li_type *expected_ret)
{
    if (block == NULL) {
        return;
    }
    size_t saved = s->local_count;
    for (size_t i = 0; i < block->stmt_count; i++) {
        reset_borrows(s);
        check_stmt(s, block->stmts[i], expected_ret);
    }
    s->local_count = saved;
}

bool li_sema(li_program *program, li_sema_result *out)
{
    if (program == NULL || out == NULL) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    out->entry_fn = -1;

    sema s;
    memset(&s, 0, sizeof(s));
    s.program = program;
    s.out = out;

    /* 中文：建立函数名哈希表后再做重名检查与调用解析，避免 O(n^2) 扫描。 */
    /* English: Build the function-name hash table before duplicate checks and call resolution to avoid O(n^2) scans. */
    if (!fn_table_init(&s, program->fn_count)) {
        out->oom = true;
        return false;
    }

    for (size_t i = 0; i < program->struct_count; i++) {
        const li_struct_def *sd = &program->structs[i];
        for (size_t j = 0; j < i; j++) {
            if (name_eq(program->structs[j].name, program->structs[j].len,
                        sd->name, sd->len)) {
                sema_error(&s, 1, 1, "LI-NAME-0004",
                           "duplicate struct '%.*s'", (int)sd->len, sd->name);
            }
        }
        if (sd->field_count != 0 && struct_flat_size(&s, sd) == 0) {
            sema_error(&s, 1, 1, "LI-TYPE-0001",
                       "recursive or too deeply nested struct '%.*s'",
                       (int)sd->len, sd->name);
        }
        for (size_t f = 0; f < sd->field_count; f++) {
            if (!struct_field_type_ok(&s, sd->fields[f].type)) {
                sema_error(&s, 1, 1, "LI-TYPE-0001",
                           "struct field '%.*s' must have a scalar type (i32/bool/f32/f64)",
                           (int)sd->fields[f].len, sd->fields[f].name);
            }
            for (size_t g = 0; g < f; g++) {
                if (name_eq(sd->fields[g].name, sd->fields[g].len,
                            sd->fields[f].name, sd->fields[f].len)) {
                    sema_error(&s, 1, 1, "LI-NAME-0004",
                               "duplicate struct field '%.*s'",
                               (int)sd->fields[f].len, sd->fields[f].name);
                }
            }
        }
    }

    for (size_t i = 0; i < program->fn_count; i++) {
        li_fn *f = &program->fns[i];
        f->fn_index = (int)i;
        if (!fn_insert(&s, i)) {
            sema_error(&s, f->line, f->col, "LI-NAME-0004",
                       "duplicate function '%.*s'",
                       (int)f->len, f->name);
        }
        if (li_fn_is_extern(f) && f->entry_kind[0] != '\0') {
            sema_error(&s, f->line, f->col, "LI-MOD-0009",
                       "extern declaration cannot be an entry function");
        }
        if (f->entry_kind[0] != '\0' && !li_fn_is_extern(f)) {
            if (strcmp(f->entry_kind, "main") != 0) {
                sema_error(&s, f->line, f->col, "LI-MOD-0007",
                           "entry kind '%s' is not supported in M2 subset",
                           f->entry_kind);
            }
            if (out->entry_fn >= 0) {
                sema_error(&s, f->line, f->col, "LI-MOD-0006",
                           "multiple entry functions");
            } else {
                out->entry_fn = (int)i;
            }
            if (f->param_count != 0) {
                sema_error(&s, f->line, f->col, "LI-MOD-0009",
                           "main entry must not take parameters");
            }
            if (!li_type_equal(f->return_type, li_ty_i32()) &&
                !li_type_equal(f->return_type, li_ty_unit())) {
                sema_error(&s, f->line, f->col, "LI-MOD-0009",
                           "main entry must return i32 or ()");
            }
        }
    }
    if (out->entry_fn < 0) {
        sema_error(&s, 1, 1, "LI-MOD-0005",
                   "no entry function marked with @entry(main)");
    }

    for (size_t i = 0; i < program->fn_count; i++) {
        li_fn *f = &program->fns[i];
        if (f->bilingual_name != NULL && f->bilingual_len != 0 &&
            !alias_insert(&s, i)) {
            sema_error(&s, f->line, f->col, "LI-BILINGUAL-0001",
                       "bilingual alias '%.*s' conflicts with an existing name",
                       (int)f->bilingual_len, f->bilingual_name);
        }
    }
    for (size_t i = 0; i < program->fn_count; i++) {
        li_fn *f = &program->fns[i];
        if (li_fn_is_extern(f)) {
            s.fn = f;
            for (size_t j = 0; j < f->param_count; j++) {
                f->params[j].slot = (int)j;
            }
            f->local_count = (int)f->param_count;
            continue;
        }
        s.fn = f;
        s.local_count = 0;
        s.slot_high = 0;
        s.loop_depth = 0;
        s.unsafe_depth = f->is_unsafe ? 1 : 0;
        for (size_t j = 0; j < f->param_count; j++) {
            if (s.local_count >= LI_MAX_LOCALS) {
                sema_error(&s, f->line, f->col, "LI-TYPE-0005",
                           "too many parameters");
                break;
            }
            local_var *v = &s.locals[s.local_count++];
            v->name = f->params[j].name;
            v->len = f->params[j].len;
            v->type = f->params[j].type;
            v->slot = s.slot_high++;
            v->is_mut = false;
            v->moved = false;
            v->is_param = true;
            v->borrowed_shared = false;
            v->borrowed_mut = false;
            f->params[j].slot = v->slot;
        }
        check_block(&s, &f->body, f->return_type);
        if (!li_type_equal(f->return_type, li_ty_unit()) &&
            !block_always_returns(&f->body) && !out->oom) {
            sema_error(&s, f->line, f->col, "LI-TYPE-0003",
                       "function '%.*s' may fall off the end without returning",
                       (int)f->len, f->name);
        }
        f->local_count = s.slot_high;
    }
    free(s.fn_slots);
    free(s.alias_slots);
    return !out->oom;
}

void li_sema_result_free(li_sema_result *result)
{
    if (result == NULL) {
        return;
    }
    free(result->diags);
    memset(result, 0, sizeof(*result));
}
