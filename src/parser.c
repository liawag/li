/* 中文：li 语法分析器实现（M1 试点子集）。 */
/* English: li parser implementation (M1 pilot subset). */
#include "li/parser.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *src;
    const li_token *tokens;
    size_t count;
    size_t pos;
    li_arena *arena;      /* 中文：函数体 AST（表达式/语句）区域，降低后即可释放。 / English: function-body AST arena (expressions/statements), releasable after lowering. */
    li_arena *sig_arena;  /* 中文：函数签名、参数、类型区域，整个后端阶段保留。 / English: function signatures, params, and types arena, kept through the backend. */
    const li_cfg_config *cfg; /* 中文：显式构建配置（@cfg 求值）。 / English: explicit build config (@cfg evaluation). */
    li_parse_result *out;
    size_t fn_cap;
    /* 中文：当前正在解析的函数的类型参数名列表（泛型基础）。 / English: type parameter names of the function currently being parsed (generics basics). */
    const char **type_params;
    size_t *type_param_lens;
    size_t type_param_count;
    size_t type_param_cap;
} parser;

/* 中文：在区域内把数组容量翻倍并复制旧元素。 */
/* English: Double an array capacity in the arena and copy old elements. */
static void *p_grow(parser *p, li_arena *arena, void *old, size_t *cap,
                    size_t elem_size)
{
    size_t new_cap = *cap == 0 ? 4 : *cap * 2;
    void *fresh = li_arena_calloc(arena, new_cap, elem_size,
                                  _Alignof(void *));
    if (fresh == NULL) {
        p->out->oom = true;
        *cap = 0;
        return NULL;
    }
    if (old != NULL && *cap != 0) {
        memcpy(fresh, old, *cap * elem_size);
    }
    *cap = new_cap;
    return fresh;
}

static void p_error(parser *p, uint32_t line, uint32_t col, const char *code,
                    const char *fmt, ...)
{
    li_parse_result *out = p->out;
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

static const li_token *cur(parser *p)
{
    return &p->tokens[p->pos < p->count ? p->pos : p->count - 1];
}

static const li_token *advance(parser *p)
{
    const li_token *t = cur(p);
    if (p->pos + 1 < p->count) {
        p->pos++;
    }
    return t;
}

static bool is_kw(const li_token *t, li_kw kw)
{
    return t->kind == LI_TT_KEYWORD && t->kw == kw;
}

static bool is_tt(const li_token *t, li_tok_kind k)
{
    return t->kind == k;
}

static bool accept_kw(parser *p, li_kw kw)
{
    if (is_kw(cur(p), kw)) {
        advance(p);
        return true;
    }
    return false;
}

static bool accept_tt(parser *p, li_tok_kind k)
{
    if (is_tt(cur(p), k)) {
        advance(p);
        return true;
    }
    return false;
}

static bool expect_tt(parser *p, li_tok_kind k, const char *what)
{
    if (accept_tt(p, k)) {
        return true;
    }
    const li_token *t = cur(p);
    p_error(p, t->line, t->col, "LI-PARSE-0001", "expected %s", what);
    return false;
}

static const char *tok_text(parser *p, const li_token *t)
{
    return p->src + t->offset;
}

/* 中文：把 token 区间 [start,end) 的源码文本登记为 @cfg 谓词，保留谓词位置供 LI-CFG-* 诊断。 */
/* English: Register source text of token range [start,end) as an @cfg predicate, keeping its position for LI-CFG-* diagnostics. */
static bool p_add_cfg_pred(parser *p, li_cfg_pred **preds, size_t *count,
                           size_t start, size_t end)
{
    const li_token *first = &p->tokens[start];
    const li_token *last = &p->tokens[end - 1];
    li_cfg_pred *grown = (li_cfg_pred *)li_arena_calloc(
        p->sig_arena, *count + 1, sizeof(li_cfg_pred),
        _Alignof(li_cfg_pred));
    if (grown == NULL) {
        p->out->oom = true;
        return false;
    }
    if (*count > 0) {
        memcpy(grown, *preds, *count * sizeof(li_cfg_pred));
    }
    *preds = grown;
    li_cfg_pred *pred = &(*preds)[(*count)++];
    pred->line = first->line;
    pred->col = first->col;
    if (end > start) {
        pred->text = tok_text(p, first);
        pred->len = (size_t)(tok_text(p, last) + last->len -
                             tok_text(p, first));
    } else {
        pred->text = "";
        pred->len = 0;
    }
    return true;
}

/* 中文：求 @cfg 谓词值；错误写入 LI-CFG-* 诊断。cfg 为 NULL 时视为真。 */
/* English: Evaluate an @cfg predicate; errors are reported as LI-CFG-* diagnostics. NULL cfg evaluates to true. */
static bool p_eval_cfg(parser *p, const li_cfg_pred *pred)
{
    if (p->cfg == NULL) {
        return true;
    }
    li_cfg_diag err;
    int r = li_cfg_eval(pred->text, pred->len, p->cfg, &err);
    if (r < 0) {
        p_error(p, pred->line, pred->col, err.code, "%s", err.message);
        return false;
    }
    return r != 0;
}

/* 中文：在 token 数组中从 '('（下标 lparen）找到匹配的 ')' 以及顶层 ','。 */
/* English: Find the matching ')' and a top-level ',' starting at '(' (index lparen). */
static bool p_find_paren(parser *p, size_t lparen, size_t *close,
                         size_t *top_comma)
{
    int depth = 0;
    *close = p->count - 1;
    *top_comma = (size_t)-1;
    for (size_t i = lparen; i < p->count; i++) {
        li_tok_kind k = p->tokens[i].kind;
        if (k == LI_TT_LPAREN) {
            depth++;
        } else if (k == LI_TT_RPAREN) {
            depth--;
            if (depth == 0) {
                *close = i;
                return true;
            }
        } else if (k == LI_TT_COMMA && depth == 1 &&
                   *top_comma == (size_t)-1) {
            *top_comma = i;
        } else if (k == LI_TT_EOF) {
            break;
        }
    }
    return false;
}

static bool parse_one_attr(parser *p, li_cfg_pred **preds, size_t *count,
                           char *entry_kind, size_t entry_cap);

static bool parse_attrs(parser *p, li_cfg_pred **preds, size_t *count,
                        char *entry_kind, size_t entry_cap)
{
    while (is_tt(cur(p), LI_TT_AT)) {
        advance(p);
        if (!parse_one_attr(p, preds, count, entry_kind, entry_cap)) {
            return false;
        }
    }
    return true;
}

/* 中文：解析单个属性（cur 指向属性名，不含 '@'）；支持 @entry、@cfg、@cfg_attr。 */
/* English: Parse a single attribute (cur points at the name, without '@'); supports @entry, @cfg, @cfg_attr. */
static bool parse_one_attr(parser *p, li_cfg_pred **preds, size_t *count,
                           char *entry_kind, size_t entry_cap)
{
    const li_token *name = cur(p);
    if (!is_tt(name, LI_TT_IDENT)) {
        p_error(p, name->line, name->col, "LI-PARSE-0006",
                "expected attribute name after '@'");
        return false;
    }
    advance(p);
    if (name->len == 5 && memcmp(tok_text(p, name), "entry", 5) == 0) {
        if (!expect_tt(p, LI_TT_LPAREN, "'(' after @entry")) {
            return false;
        }
        const li_token *kind = cur(p);
        if (!is_tt(kind, LI_TT_IDENT)) {
            p_error(p, kind->line, kind->col, "LI-PARSE-0006",
                    "expected entry kind");
            return false;
        }
        advance(p);
        size_t n = kind->len < entry_cap - 1 ? kind->len : entry_cap - 1;
        memcpy(entry_kind, tok_text(p, kind), n);
        entry_kind[n] = '\0';
        return expect_tt(p, LI_TT_RPAREN, "')' after @entry kind");
    }
    if (name->len == 3 && memcmp(tok_text(p, name), "cfg", 3) == 0) {
        if (!expect_tt(p, LI_TT_LPAREN, "'(' after @cfg")) {
            return false;
        }
        size_t close, comma;
        if (!p_find_paren(p, p->pos - 1, &close, &comma)) {
            p_error(p, name->line, name->col, "LI-CFG-0001",
                    "unterminated @cfg predicate");
            return false;
        }
        if (!p_add_cfg_pred(p, preds, count, p->pos, close)) {
            return false;
        }
        p->pos = close + 1;
        return true;
    }
    if (name->len == 8 && memcmp(tok_text(p, name), "cfg_attr", 8) == 0) {
        if (!expect_tt(p, LI_TT_LPAREN, "'(' after @cfg_attr")) {
            return false;
        }
        size_t close, comma;
        if (!p_find_paren(p, p->pos - 1, &close, &comma)) {
            p_error(p, name->line, name->col, "LI-CFG-0001",
                    "unterminated @cfg_attr predicate");
            return false;
        }
        if (comma == (size_t)-1 || comma >= close || close <= comma + 1) {
            p_error(p, name->line, name->col, "LI-CFG-0001",
                    "@cfg_attr requires predicate and attribute");
            p->pos = close + 1;
            return false;
        }
        li_cfg_pred pred;
        pred.line = p->tokens[p->pos].line;
        pred.col = p->tokens[p->pos].col;
        pred.text = tok_text(p, &p->tokens[p->pos]);
        const li_token *last = &p->tokens[comma - 1];
        pred.len = (size_t)(tok_text(p, last) + last->len - pred.text);
        bool enabled = p_eval_cfg(p, &pred);
        if (p->cfg != NULL && !enabled && p->out->diag_count != 0) {
            /* 中文：谓词诊断错误，跳过内层属性。 / English: predicate diagnostic error; skip the inner attribute. */
            p->pos = close + 1;
            return true;
        }
        if (enabled) {
            /* 中文：展开内层属性（从外到内；可生成 @cfg / @cfg_attr / @entry）。 */
            /* English: expand the inner attribute outside-in (may produce @cfg / @cfg_attr / @entry). */
            p->pos = comma + 1;
            if (!parse_one_attr(p, preds, count, entry_kind, entry_cap)) {
                return false;
            }
            return expect_tt(p, LI_TT_RPAREN, "')' after @cfg_attr");
        }
        p->pos = close + 1;
        return true;
    }
    p_error(p, name->line, name->col, "LI-PARSE-0007",
            "unsupported attribute in M1 subset");
    return false;
}

static void sync_stmt(parser *p)
{
    while (!is_tt(cur(p), LI_TT_EOF)) {
        if (is_tt(cur(p), LI_TT_SEMI)) {
            advance(p);
            return;
        }
        if (is_tt(cur(p), LI_TT_RBRACE)) {
            return;
        }
        advance(p);
    }
}

static void sync_item(parser *p)
{
    while (!is_tt(cur(p), LI_TT_EOF)) {
        if (is_tt(cur(p), LI_TT_RBRACE)) {
            advance(p);
        } else if (is_kw(cur(p), LI_KW_FN) || is_kw(cur(p), LI_KW_PUB) ||
                   is_kw(cur(p), LI_KW_PRIV) || is_tt(cur(p), LI_TT_AT)) {
            return;
        } else {
            advance(p);
        }
    }
}

/* 中文：在 arena 中分配一个参数化类型。 / English: Allocate a parameterized type in the arena. */
static const li_type *new_type(parser *p, li_type_kind kind,
                               const li_type *elem)
{
    li_type *t = (li_type *)li_arena_calloc(p->sig_arena, 1, sizeof(li_type),
                                            _Alignof(li_type));
    if (t == NULL) {
        p->out->oom = true;
        return NULL;
    }
    t->kind = kind;
    t->elem = elem;
    return t;
}

/* 中文：分配一个类型参数引用类型（泛型基础）。 / English: Allocate a type-parameter reference type (generics basics). */
static const li_type *new_type_param(parser *p, const li_token *t)
{
    li_type *ty = (li_type *)li_arena_calloc(p->sig_arena, 1, sizeof(li_type),
                                             _Alignof(li_type));
    if (ty == NULL) {
        p->out->oom = true;
        return NULL;
    }
    ty->kind = LI_TK_TYPE_PARAM;
    ty->param_name = tok_text(p, t);
    ty->param_len = t->len;
    return ty;
}

/* 中文：解析整数类型名；未识别返回 false。 / English: Parse an integer type name; returns false if unrecognized. */
static bool parse_int_type(parser *p, const li_token *t, const li_type **out)
{
    size_t len = t->len;
    const char *s = tok_text(p, t);
    struct { const char *name; li_type_kind kind; } table[] = {
        { "i8", LI_TK_I8 }, { "i16", LI_TK_I16 }, { "i32", LI_TK_I32 },
        { "i64", LI_TK_I64 }, { "isize", LI_TK_ISIZE },
        { "u8", LI_TK_U8 }, { "u16", LI_TK_U16 }, { "u32", LI_TK_U32 },
        { "u64", LI_TK_U64 }, { "usize", LI_TK_USIZE },
        { "f32", LI_TK_F32 }, { "f64", LI_TK_F64 },
        { "char", LI_TK_CHAR }, { "str", LI_TK_STR },
    };
    for (size_t i = 0; i < sizeof(table) / sizeof(table[0]); i++) {
        if (len == strlen(table[i].name) &&
            memcmp(s, table[i].name, len) == 0) {
            advance(p);
            switch (table[i].kind) {
            case LI_TK_I8: *out = li_ty_i8(); break;
            case LI_TK_I16: *out = li_ty_i16(); break;
            case LI_TK_I32: *out = li_ty_i32(); break;
            case LI_TK_I64: *out = li_ty_i64(); break;
            case LI_TK_ISIZE: *out = li_ty_isize(); break;
            case LI_TK_U8: *out = li_ty_u8(); break;
            case LI_TK_U16: *out = li_ty_u16(); break;
            case LI_TK_U32: *out = li_ty_u32(); break;
            case LI_TK_U64: *out = li_ty_u64(); break;
            case LI_TK_USIZE: *out = li_ty_usize(); break;
            case LI_TK_F32: *out = li_ty_f32(); break;
            case LI_TK_F64: *out = li_ty_f64(); break;
            case LI_TK_CHAR: *out = li_ty_char(); break;
            default: *out = li_ty_str(); break;
            }
            return true;
        }
    }
    return false;
}

/* 中文：前向声明：parse_handle_type 需要调用 parse_type。 / English: Forward declaration: parse_handle_type calls parse_type. */
static const li_type *parse_type(parser *p);

/* 中文：解析内存模式句柄类型 Gc<T> / Rc<T> / Arc<T>。 / English: Parse memory-mode handle types Gc<T> / Rc<T> / Arc<T>. */
static bool parse_handle_type(parser *p, const li_token *t,
                              const li_type **out)
{
    li_type_kind kind;
    size_t len = t->len;
    const char *s = tok_text(p, t);
    if (len == 2 && memcmp(s, "Gc", 2) == 0) {
        kind = LI_TK_GC;
    } else if (len == 2 && memcmp(s, "Rc", 2) == 0) {
        kind = LI_TK_RC;
    } else if (len == 3 && memcmp(s, "Arc", 3) == 0) {
        kind = LI_TK_ARC;
    } else {
        return false;
    }
    advance(p);
    const li_token *lt = cur(p);
    if (!is_tt(lt, LI_TT_LT)) {
        p_error(p, lt->line, lt->col, "LI-PARSE-0010",
                "expected '<' after %.*s", (int)len, s);
        return false;
    }
    advance(p);
    const li_type *elem = parse_type(p);
    if (!expect_tt(p, LI_TT_GT, "'>' after handle type parameter")) {
        return false;
    }
    *out = new_type(p, kind, elem);
    return *out != NULL;
}

static const li_type *parse_type(parser *p)
{
    const li_token *t = cur(p);
    if (is_tt(t, LI_TT_LPAREN)) {
        advance(p);
        if (is_tt(cur(p), LI_TT_RPAREN)) {
            advance(p);
            return li_ty_unit();
        }
        /* 中文：元组类型 (T, U, ...)；单元素后跟逗号为一元元组，否则为括号类型。 */
        /* English: Tuple type (T, U, ...); a single element followed by a comma is a one-element tuple, otherwise a parenthesized type. */
        const li_type *first = parse_type(p);
        if (is_tt(cur(p), LI_TT_COMMA)) {
            const li_type **elems = NULL;
            size_t count = 0;
            size_t cap = 0;
            for (;;) {
                if (count == cap) {
                    size_t new_cap = cap == 0 ? 4 : cap * 2;
                    const li_type **grown = (const li_type **)li_arena_calloc(
                        p->sig_arena, new_cap, sizeof(li_type *),
                        _Alignof(li_type *));
                    if (grown == NULL) {
                        p->out->oom = true;
                        return NULL;
                    }
                    for (size_t i = 0; i < cap; i++) {
                        grown[i] = elems[i];
                    }
                    elems = grown;
                    cap = new_cap;
                }
                elems[count++] = first;
                if (!accept_tt(p, LI_TT_COMMA)) {
                    break;
                }
                if (is_tt(cur(p), LI_TT_RPAREN)) {
                    break;
                }
                first = parse_type(p);
            }
            if (!expect_tt(p, LI_TT_RPAREN, "')' after tuple type")) {
                return NULL;
            }
            li_type *tup = (li_type *)li_arena_calloc(
                p->sig_arena, 1, sizeof(li_type), _Alignof(li_type));
            if (tup == NULL) {
                p->out->oom = true;
                return NULL;
            }
            tup->kind = LI_TK_TUPLE;
            tup->elems = elems;
            tup->count = count;
            return tup;
        }
        if (!expect_tt(p, LI_TT_RPAREN, "')'")) {
            return NULL;
        }
        return first;
    }
    if (is_tt(t, LI_TT_BANG)) {
        advance(p);
        return li_ty_never();
    }
    if (is_tt(t, LI_TT_AMP)) {
        const li_token *amp = advance(p);
        bool is_mut = false;
        if (is_kw(cur(p), LI_KW_MUT)) {
            advance(p);
            is_mut = true;
        }
        const li_type *elem = parse_type(p);
        if (elem == NULL) {
            return NULL;
        }
        (void)amp;
        return new_type(p, is_mut ? LI_TK_MUT_REF : LI_TK_REF, elem);
    }
    if (is_tt(t, LI_TT_STAR)) {
        advance(p);
        bool is_const = true;
        /* 中文：const/mut 均为关键字记号，按关键字识别。 */
        /* English: const/mut are keyword tokens, recognized as keywords. */
        if (is_kw(cur(p), LI_KW_CONST)) {
            advance(p);
        } else if (is_kw(cur(p), LI_KW_MUT)) {
            advance(p);
            is_const = false;
        } else if (is_tt(cur(p), LI_TT_IDENT)) {
            const li_token *w = cur(p);
            p_error(p, w->line, w->col, "LI-PARSE-0010",
                    "expected 'const' or 'mut' after '*'");
            return NULL;
        }
        const li_type *elem = parse_type(p);
        if (elem == NULL) {
            return NULL;
        }
        return new_type(p, is_const ? LI_TK_RAW_CONST : LI_TK_RAW_MUT, elem);
    }
    if (is_tt(t, LI_TT_LBRACKET)) {
        advance(p);
        const li_type *elem = parse_type(p);
        if (elem == NULL) {
            return NULL;
        }
        if (!expect_tt(p, LI_TT_SEMI, "';' in array type")) {
            return NULL;
        }
        const li_token *n = cur(p);
        if (!is_tt(n, LI_TT_INTEGER)) {
            p_error(p, n->line, n->col, "LI-PARSE-0010",
                    "array length must be an integer literal");
            return NULL;
        }
        advance(p);
        uint64_t len = 0;
        {
            const unsigned char *s = (const unsigned char *)(p->src + n->offset);
            for (size_t i = 0; i < n->len; i++) {
                unsigned char c = s[i];
                unsigned digit;
                if (c == '_') {
                    continue;
                } else if (c >= '0' && c <= '9') {
                    digit = (unsigned)(c - '0');
                } else {
                    break;
                }
                len = len * 10 + digit;
            }
        }
        if (!expect_tt(p, LI_TT_RBRACKET, "']' after array type")) {
            return NULL;
        }
        li_type *arr = (li_type *)li_arena_calloc(
            p->sig_arena, 1, sizeof(li_type), _Alignof(li_type));
        if (arr == NULL) {
            p->out->oom = true;
            return NULL;
        }
        arr->kind = LI_TK_ARRAY;
        arr->elem = elem;
        arr->array_len = len;
        return arr;
    }
    if (is_tt(t, LI_TT_IDENT)) {
        /* 中文：当前函数声明的类型参数优先于内置类型名（泛型基础）。 */
        /* English: type parameters declared for the current function shadow built-in type names (generics basics). */
        for (size_t i = 0; i < p->type_param_count; i++) {
            if (p->type_param_lens[i] == t->len &&
                memcmp(p->type_params[i], tok_text(p, t), t->len) == 0) {
                advance(p);
                return new_type_param(p, t);
            }
        }
        if (t->len == 4 && memcmp(tok_text(p, t), "bool", 4) == 0) {
            advance(p);
            return li_ty_bool();
        }
        const li_type *out = NULL;
        if (parse_int_type(p, t, &out)) {
            return out;
        }
        if (parse_handle_type(p, t, &out)) {
            return out;
        }
    }
    p_error(p, t->line, t->col, "LI-PARSE-0010",
            "unsupported type (expected a primitive, reference, raw pointer, "
            "tuple, array, or Gc/Rc/Arc handle)");
    advance(p);
    return li_ty_error();
}

static li_expr *new_expr(parser *p, li_expr_kind kind, const li_token *t)
{
    li_expr *e = (li_expr *)li_arena_calloc(p->arena, 1, sizeof(li_expr),
                                            _Alignof(li_expr));
    if (e == NULL) {
        p->out->oom = true;
        return NULL;
    }
    e->kind = kind;
    e->line = t->line;
    e->col = t->col;
    return e;
}

static li_expr *parse_expr(parser *p);

/* 中文：解码字符字面量记号（词法已校验合法），返回标量值；支持 \n \r \t \\ \' \" \0 \xHH \u{HEX}。 */
/* English: Decode a char literal token (already validated by the lexer), returning the scalar value; supports \n \r \t \\ \' \" \0 \xHH \u{HEX}. */
static uint32_t parse_char_literal(parser *p, const li_token *t)
{
    const unsigned char *s = (const unsigned char *)(p->src + t->offset);
    size_t n = t->len;
    size_t i = 0;
    if (n >= 2 && s[0] == '\'') {
        i = 1;
    }
    if (i < n && s[i] == '\\') {
        i++;
        if (i >= n) {
            return 0;
        }
        switch (s[i]) {
        case 'n': return (uint32_t)'\n';
        case 'r': return (uint32_t)'\r';
        case 't': return (uint32_t)'\t';
        case '\\': return (uint32_t)'\\';
        case '\'': return (uint32_t)'\'';
        case '"': return (uint32_t)'"';
        case '0': return 0;
        case 'x': {
            uint32_t v = 0;
            for (size_t k = i + 1; k < n && k < i + 3; k++) {
                unsigned char c = s[k];
                unsigned digit;
                if (c >= '0' && c <= '9') {
                    digit = (unsigned)(c - '0');
                } else if (c >= 'a' && c <= 'f') {
                    digit = (unsigned)(c - 'a' + 10);
                } else if (c >= 'A' && c <= 'F') {
                    digit = (unsigned)(c - 'A' + 10);
                } else {
                    break;
                }
                v = v * 16 + digit;
            }
            return v;
        }
        case 'u': {
            uint32_t v = 0;
            size_t k = i + 1;
            if (k < n && s[k] == '{') {
                k++;
                while (k < n && s[k] != '}') {
                    unsigned char c = s[k];
                    unsigned digit;
                    if (c >= '0' && c <= '9') {
                        digit = (unsigned)(c - '0');
                    } else if (c >= 'a' && c <= 'f') {
                        digit = (unsigned)(c - 'a' + 10);
                    } else if (c >= 'A' && c <= 'F') {
                        digit = (unsigned)(c - 'A' + 10);
                    } else {
                        break;
                    }
                    v = v * 16 + digit;
                    k++;
                }
            }
            return v;
        }
        default:
            return (uint32_t)s[i];
        }
    }
    /* 中文：非转义情形按 UTF-8 解码单个码点（词法已保证合法）。 */
    /* English: For non-escapes, decode one code point as UTF-8 (the lexer guarantees validity). */
    if (i >= n) {
        return 0;
    }
    unsigned char b = s[i];
    if (b < 0x80) {
        return b;
    }
    size_t extra;
    uint32_t cp;
    if ((b & 0xE0) == 0xC0) {
        extra = 1;
        cp = b & 0x1Fu;
    } else if ((b & 0xF0) == 0xE0) {
        extra = 2;
        cp = b & 0x0Fu;
    } else if ((b & 0xF8) == 0xF0) {
        extra = 3;
        cp = b & 0x07u;
    } else {
        return 0xFFFD;
    }
    for (size_t k = 1; k <= extra && i + k < n; k++) {
        cp = (cp << 6) | (s[i + k] & 0x3Fu);
    }
    return cp;
}

static li_expr *parse_primary(parser *p)
{
    const li_token *t = cur(p);
    if (is_tt(t, LI_TT_INTEGER)) {
        advance(p);
        const unsigned char *s = (const unsigned char *)(p->src + t->offset);
        size_t n = t->len;
        int base = 10;
        size_t i = 0;
        if (n >= 2 && s[0] == '0' &&
            (s[1] == 'x' || s[1] == 'X' || s[1] == 'o' || s[1] == 'O' ||
             s[1] == 'b' || s[1] == 'B')) {
            base = (s[1] == 'x' || s[1] == 'X') ? 16
                   : (s[1] == 'o' || s[1] == 'O') ? 8 : 2;
            i = 2;
        }
        uint64_t value = 0;
        bool overflow = false;
        for (; i < n; i++) {
            unsigned char c = s[i];
            unsigned digit;
            if (c == '_') {
                continue;
            }
            if (c >= '0' && c <= '9') {
                digit = (unsigned)(c - '0');
            } else if (c >= 'a' && c <= 'f') {
                digit = (unsigned)(c - 'a' + 10);
            } else if (c >= 'A' && c <= 'F') {
                digit = (unsigned)(c - 'A' + 10);
            } else {
                break; /* 中文：后缀起始。 / English: suffix start. */
            }
            if (digit >= (unsigned)base) {
                break;
            }
            if (value > (UINT64_MAX - digit) / (unsigned)base) {
                overflow = true;
            }
            value = value * (unsigned)base + digit;
        }
        li_expr *e = new_expr(p, LI_EXPR_INT, t);
        if (e != NULL) {
            e->u.int_value = value;
            e->type = li_ty_i32(); /* 中文：默认 i32，语义分析按期望类型收窄。 / English: defaults to i32; sema narrows by expected type. */
        }
        if (overflow) {
            p_error(p, t->line, t->col, "LI-PARSE-0005",
                    "integer literal overflows 64 bits");
        }
        return e;
    }
    if (is_tt(t, LI_TT_FLOAT)) {
        advance(p);
        const char *s = tok_text(p, t);
        char *end = NULL;
        double value = strtod(s, &end);
        const li_type *fty = li_ty_f64();
        /* 中文：显式后缀 f32/f64 决定字面量类型；无后缀默认 f64；f16/f128 暂不支持。 */
        /* English: Explicit f32/f64 suffix fixes the literal type; no suffix defaults to f64; f16/f128 unsupported. */
        size_t slen = t->len;
        if (slen >= 4 && memcmp(s + slen - 4, "f128", 4) == 0) {
            p_error(p, t->line, t->col, "LI-PARSE-0010",
                    "f128 literals are not supported in M2 subset");
        } else if (slen >= 3 && memcmp(s + slen - 3, "f16", 3) == 0) {
            p_error(p, t->line, t->col, "LI-PARSE-0010",
                    "f16 literals are not supported in M2 subset");
        } else if (slen >= 3 && memcmp(s + slen - 3, "f32", 3) == 0) {
            fty = li_ty_f32();
        }
        li_expr *e = new_expr(p, LI_EXPR_FLOAT, t);
        if (e != NULL) {
            e->u.float_value = value;
            e->type = fty;
        }
        return e;
    }
    if (is_tt(t, LI_TT_CHAR)) {
        advance(p);
        li_expr *e = new_expr(p, LI_EXPR_CHAR, t);
        if (e != NULL) {
            e->u.char_value = parse_char_literal(p, t);
            e->type = li_ty_char();
        }
        return e;
    }
    if (is_kw(t, LI_KW_TRUE) || is_kw(t, LI_KW_FALSE)) {
        advance(p);
        li_expr *e = new_expr(p, LI_EXPR_BOOL, t);
        if (e != NULL) {
            e->u.bool_value = t->kw == LI_KW_TRUE;
            e->type = li_ty_bool();
        }
        return e;
    }
    if (is_tt(t, LI_TT_IDENT)) {
        advance(p);
        if (is_tt(cur(p), LI_TT_LPAREN)) {
            advance(p);
            li_expr *call = new_expr(p, LI_EXPR_CALL, t);
            if (call == NULL) {
                return NULL;
            }
            call->u.call.name = tok_text(p, t);
            call->u.call.len = t->len;
            call->u.call.fn_index = -1;
            size_t cap = 0;
            if (!is_tt(cur(p), LI_TT_RPAREN)) {
                for (;;) {
                    li_expr *arg = parse_expr(p);
                    if (arg == NULL) {
                        return call;
                    }
                    if (call->u.call.arg_count == cap) {
                        li_expr **grown = (li_expr **)p_grow(
                            p, p->arena, call->u.call.args, &cap,
                            sizeof(li_expr *));
                        if (grown == NULL) {
                            call->u.call.args = NULL;
                            return call;
                        }
                        call->u.call.args = grown;
                    }
                    if (!p->out->oom) {
                        call->u.call.args[call->u.call.arg_count++] = arg;
                    }
                    if (!accept_tt(p, LI_TT_COMMA)) {
                        break;
                    }
                    if (is_tt(cur(p), LI_TT_RPAREN)) {
                        break;
                    }
                }
            }
            (void)expect_tt(p, LI_TT_RPAREN, "')'");
            return call;
        }
        li_expr *e = new_expr(p, LI_EXPR_IDENT, t);
        if (e != NULL) {
            e->u.ident.name = tok_text(p, t);
            e->u.ident.len = t->len;
            e->u.ident.slot = -1;
        }
        return e;
    }
    if (is_tt(t, LI_TT_LPAREN)) {
        advance(p);
        if (is_tt(cur(p), LI_TT_RPAREN)) {
            advance(p);
            /* 中文：() 为空元组字面量（单元值）。 */
            /* English: () is the empty tuple literal (unit value). */
            li_expr *e = new_expr(p, LI_EXPR_TUPLE, t);
            if (e != NULL) {
                e->u.tuple.items = NULL;
                e->u.tuple.count = 0;
            }
            return e;
        }
        li_expr *first = parse_expr(p);
        if (is_tt(cur(p), LI_TT_COMMA)) {
            /* 中文：含逗号为元组字面量 (a, b, ...)，允许尾逗号。 */
            /* English: With a comma this is a tuple literal (a, b, ...); trailing comma allowed. */
            li_expr *e = new_expr(p, LI_EXPR_TUPLE, t);
            if (e == NULL) {
                return e;
            }
            size_t cap = 0;
            for (;;) {
                if (e->u.tuple.count == cap) {
                    li_expr **grown = (li_expr **)p_grow(
                        p, p->arena, e->u.tuple.items, &cap, sizeof(li_expr *));
                    if (grown == NULL) {
                        e->u.tuple.items = NULL;
                        return e;
                    }
                    e->u.tuple.items = grown;
                }
                if (!p->out->oom && first != NULL) {
                    e->u.tuple.items[e->u.tuple.count++] = first;
                }
                if (!accept_tt(p, LI_TT_COMMA)) {
                    break;
                }
                if (is_tt(cur(p), LI_TT_RPAREN)) {
                    break;
                }
                first = parse_expr(p);
            }
            (void)expect_tt(p, LI_TT_RPAREN, "')' after tuple literal");
            return e;
        }
        (void)expect_tt(p, LI_TT_RPAREN, "')'");
        return first;
    }
    if (is_tt(t, LI_TT_LBRACKET)) {
        advance(p);
        /* 中文：数组字面量 [a, b, ...]，允许尾逗号；空数组 [] 由语义分析报错。 */
        /* English: Array literal [a, b, ...] with optional trailing comma; empty [] is rejected by sema. */
        li_expr *e = new_expr(p, LI_EXPR_ARRAY, t);
        if (e == NULL) {
            return e;
        }
        size_t cap = 0;
        if (!is_tt(cur(p), LI_TT_RBRACKET)) {
            for (;;) {
                if (e->u.array.count == cap) {
                    li_expr **grown = (li_expr **)p_grow(
                        p, p->arena, e->u.array.items, &cap, sizeof(li_expr *));
                    if (grown == NULL) {
                        e->u.array.items = NULL;
                        return e;
                    }
                    e->u.array.items = grown;
                }
                li_expr *item = parse_expr(p);
                if (!p->out->oom && item != NULL) {
                    e->u.array.items[e->u.array.count++] = item;
                }
                if (!accept_tt(p, LI_TT_COMMA)) {
                    break;
                }
                if (is_tt(cur(p), LI_TT_RBRACKET)) {
                    break;
                }
            }
        }
        if (!expect_tt(p, LI_TT_RBRACKET, "']' after array literal")) {
            return e;
        }
        return e;
    }
    p_error(p, t->line, t->col, "LI-PARSE-0002",
            "expected expression");
    if (!is_tt(t, LI_TT_EOF)) {
        advance(p);
    }
    return new_expr(p, LI_EXPR_INT, t);
}

/* 中文：后缀运算：下标 base[i] 与元组字段 base.N。 */
/* English: Postfix operations: indexing base[i] and tuple field access base.N. */
static li_expr *parse_postfix(parser *p)
{
    li_expr *e = parse_primary(p);
    while (e != NULL) {
        if (is_tt(cur(p), LI_TT_LBRACKET)) {
            const li_token *lb = advance(p);
            li_expr *idx = parse_expr(p);
            (void)expect_tt(p, LI_TT_RBRACKET, "']' after index expression");
            li_expr *ix = new_expr(p, LI_EXPR_INDEX, lb);
            if (ix != NULL) {
                ix->u.index.base = e;
                ix->u.index.index = idx;
            }
            e = ix;
            continue;
        }
        if (is_tt(cur(p), LI_TT_DOT)) {
            const li_token *dot = advance(p);
            const li_token *f = cur(p);
            if (!is_tt(f, LI_TT_INTEGER)) {
                p_error(p, f->line, f->col, "LI-PARSE-0010",
                        "expected tuple field index after '.'");
                if (!is_tt(f, LI_TT_EOF)) {
                    advance(p);
                }
                break;
            }
            advance(p);
            uint64_t fi = 0;
            {
                const unsigned char *s =
                    (const unsigned char *)(p->src + f->offset);
                for (size_t i = 0; i < f->len; i++) {
                    unsigned char c = s[i];
                    if (c == '_') {
                        continue;
                    }
                    if (c < '0' || c > '9') {
                        break;
                    }
                    fi = fi * 10 + (uint64_t)(c - '0');
                }
            }
            li_expr *fe = new_expr(p, LI_EXPR_FIELD, dot);
            if (fe != NULL) {
                fe->u.field.base = e;
                fe->u.field.field_index = fi;
            }
            e = fe;
            continue;
        }
        break;
    }
    return e;
}

static li_expr *parse_unary(parser *p)
{
    if (is_tt(cur(p), LI_TT_AMP)) {
        const li_token *op = advance(p);
        bool is_mut = accept_kw(p, LI_KW_MUT);
        li_expr *operand = parse_unary(p);
        li_expr *e = new_expr(p, LI_EXPR_BORROW, op);
        if (e != NULL) {
            e->u.borrow.is_mut = is_mut;
            e->u.borrow.target = operand;
        }
        return e;
    }
    if (is_tt(cur(p), LI_TT_STAR)) {
        const li_token *op = advance(p);
        li_expr *operand = parse_unary(p);
        li_expr *e = new_expr(p, LI_EXPR_DEREF, op);
        if (e != NULL) {
            e->u.deref.operand = operand;
        }
        return e;
    }
    if (is_tt(cur(p), LI_TT_MINUS) || is_tt(cur(p), LI_TT_BANG)) {
        const li_token *op = advance(p);
        li_expr *operand = parse_unary(p);
        li_expr *e = new_expr(p, LI_EXPR_UNARY, op);
        if (e != NULL) {
            e->u.unary.op = (int)op->kind;
            e->u.unary.operand = operand;
        }
        return e;
    }
    return parse_postfix(p);
}

static li_expr *make_binary(parser *p, const li_token *op, li_expr *lhs,
                            li_expr *rhs)
{
    li_expr *e = new_expr(p, LI_EXPR_BINARY, op);
    if (e != NULL) {
        e->u.binary.op = (int)op->kind;
        e->u.binary.lhs = lhs;
        e->u.binary.rhs = rhs;
    }
    return e;
}

static li_expr *parse_mul(parser *p)
{
    li_expr *lhs = parse_unary(p);
    while (is_tt(cur(p), LI_TT_STAR) || is_tt(cur(p), LI_TT_SLASH) ||
           is_tt(cur(p), LI_TT_PERCENT)) {
        const li_token *op = advance(p);
        li_expr *rhs = parse_unary(p);
        lhs = make_binary(p, op, lhs, rhs);
    }
    return lhs;
}

static li_expr *parse_add(parser *p)
{
    li_expr *lhs = parse_mul(p);
    while (is_tt(cur(p), LI_TT_PLUS) || is_tt(cur(p), LI_TT_MINUS)) {
        const li_token *op = advance(p);
        li_expr *rhs = parse_mul(p);
        lhs = make_binary(p, op, lhs, rhs);
    }
    return lhs;
}

static li_expr *parse_cmp(parser *p)
{
    li_expr *lhs = parse_add(p);
    while (is_tt(cur(p), LI_TT_LT) || is_tt(cur(p), LI_TT_LE) ||
           is_tt(cur(p), LI_TT_GT) || is_tt(cur(p), LI_TT_GE)) {
        const li_token *op = advance(p);
        li_expr *rhs = parse_add(p);
        lhs = make_binary(p, op, lhs, rhs);
    }
    return lhs;
}

static li_expr *parse_eq(parser *p)
{
    li_expr *lhs = parse_cmp(p);
    while (is_tt(cur(p), LI_TT_EQEQ) || is_tt(cur(p), LI_TT_NE)) {
        const li_token *op = advance(p);
        li_expr *rhs = parse_cmp(p);
        lhs = make_binary(p, op, lhs, rhs);
    }
    return lhs;
}

static li_expr *parse_and(parser *p)
{
    li_expr *lhs = parse_eq(p);
    while (is_tt(cur(p), LI_TT_AMPAMP)) {
        const li_token *op = advance(p);
        li_expr *rhs = parse_eq(p);
        lhs = make_binary(p, op, lhs, rhs);
    }
    return lhs;
}

static li_expr *parse_or(parser *p)
{
    li_expr *lhs = parse_and(p);
    while (is_tt(cur(p), LI_TT_PIPEPIPE)) {
        const li_token *op = advance(p);
        li_expr *rhs = parse_and(p);
        lhs = make_binary(p, op, lhs, rhs);
    }
    return lhs;
}

static li_expr *parse_assign(parser *p)
{
    li_expr *lhs = parse_or(p);
    if (is_tt(cur(p), LI_TT_EQ)) {
        const li_token *op = advance(p);
        li_expr *rhs = parse_assign(p);
        li_expr *e = new_expr(p, LI_EXPR_ASSIGN, op);
        if (e != NULL) {
            e->u.assign.target = lhs;
            e->u.assign.value = rhs;
        }
        return e;
    }
    return lhs;
}

static li_expr *parse_expr(parser *p)
{
    return parse_assign(p);
}

static li_block parse_block(parser *p);

static li_stmt *new_stmt(parser *p, li_stmt_kind kind, const li_token *t)
{
    li_stmt *s = (li_stmt *)li_arena_calloc(p->arena, 1, sizeof(li_stmt),
                                            _Alignof(li_stmt));
    if (s == NULL) {
        p->out->oom = true;
        return NULL;
    }
    s->kind = kind;
    s->line = t->line;
    s->col = t->col;
    return s;
}

static li_stmt *new_stmt_cfg(parser *p, li_cfg_pred *preds, size_t count,
                             li_stmt_kind kind, const li_token *t)
{
    li_stmt *s = new_stmt(p, kind, t);
    if (s != NULL) {
        s->cfg_preds = preds;
        s->cfg_pred_count = count;
    }
    return s;
}

static li_stmt *parse_stmt(parser *p)
{
    li_cfg_pred *cfg_preds = NULL;
    size_t cfg_pred_count = 0;
    if (is_tt(cur(p), LI_TT_AT)) {
        char entry_dummy[16] = "";
        if (!parse_attrs(p, &cfg_preds, &cfg_pred_count, entry_dummy,
                         sizeof(entry_dummy))) {
            sync_stmt(p);
            return NULL;
        }
    }
    const li_token *t = cur(p);
    if (accept_kw(p, LI_KW_LET)) {
        li_stmt *s = new_stmt_cfg(p, cfg_preds, cfg_pred_count, LI_STMT_LET, t);
        if (s == NULL) {
            return NULL;
        }
        s->u.let.is_mut = accept_kw(p, LI_KW_MUT);
        const li_token *name = cur(p);
        if (!is_tt(name, LI_TT_IDENT)) {
            p_error(p, name->line, name->col, "LI-PARSE-0003",
                    "expected variable name after 'let'");
            sync_stmt(p);
            return s;
        }
        advance(p);
        s->u.let.name = tok_text(p, name);
        s->u.let.len = name->len;
        if (accept_tt(p, LI_TT_COLON)) {
            s->u.let.has_type = true;
            s->u.let.declared_type = parse_type(p);
        }
        if (expect_tt(p, LI_TT_EQ, "'=' in let binding")) {
            s->u.let.init = parse_expr(p);
        }
        if (!accept_tt(p, LI_TT_SEMI)) {
            const li_token *c = cur(p);
            p_error(p, c->line, c->col, "LI-PARSE-0004",
                    "expected ';' after let binding");
            sync_stmt(p);
        }
        return s;
    }
    if (accept_kw(p, LI_KW_RETURN)) {
        li_stmt *s = new_stmt_cfg(p, cfg_preds, cfg_pred_count, LI_STMT_RETURN, t);
        if (s == NULL) {
            return NULL;
        }
        if (!is_tt(cur(p), LI_TT_SEMI)) {
            s->u.ret.value = parse_expr(p);
        }
        if (!accept_tt(p, LI_TT_SEMI)) {
            const li_token *c = cur(p);
            p_error(p, c->line, c->col, "LI-PARSE-0004",
                    "expected ';' after return");
            sync_stmt(p);
        }
        return s;
    }
    if (accept_kw(p, LI_KW_IF)) {
        li_stmt *s = new_stmt_cfg(p, cfg_preds, cfg_pred_count, LI_STMT_IF, t);
        if (s == NULL) {
            return NULL;
        }
        s->u.if_stmt.cond = parse_expr(p);
        s->u.if_stmt.then_block = (li_block *)li_arena_calloc(
            p->arena, 1, sizeof(li_block), _Alignof(li_block));
        if (s->u.if_stmt.then_block == NULL) {
            p->out->oom = true;
            return s;
        }
        *s->u.if_stmt.then_block = parse_block(p);
        if (accept_kw(p, LI_KW_ELSE)) {
            li_block *eb = (li_block *)li_arena_calloc(
                p->arena, 1, sizeof(li_block), _Alignof(li_block));
            if (eb == NULL) {
                p->out->oom = true;
                return s;
            }
            if (is_kw(cur(p), LI_KW_IF)) {
                /* 中文：else if 脱糖为只含一个 if 语句的 else 块。 */
                /* English: Desugar else-if into an else block holding one if statement. */
                li_stmt *nested = parse_stmt(p);
                li_stmt **stmts = (li_stmt **)li_arena_calloc(
                    p->arena, 1, sizeof(li_stmt *), _Alignof(li_stmt *));
                if (stmts == NULL) {
                    p->out->oom = true;
                    return s;
                }
                stmts[0] = nested;
                eb->stmts = stmts;
                eb->stmt_count = nested == NULL ? 0 : 1;
            } else {
                *eb = parse_block(p);
            }
            s->u.if_stmt.else_block = eb;
        }
        return s;
    }
    if (accept_kw(p, LI_KW_WHILE)) {
        li_stmt *s = new_stmt_cfg(p, cfg_preds, cfg_pred_count, LI_STMT_WHILE, t);
        if (s == NULL) {
            return NULL;
        }
        s->u.while_stmt.cond = parse_expr(p);
        li_block *body = (li_block *)li_arena_calloc(
            p->arena, 1, sizeof(li_block), _Alignof(li_block));
        if (body == NULL) {
            p->out->oom = true;
            return s;
        }
        *body = parse_block(p);
        s->u.while_stmt.body = body;
        return s;
    }
    if (accept_kw(p, LI_KW_LOOP)) {
        li_stmt *s = new_stmt_cfg(p, cfg_preds, cfg_pred_count, LI_STMT_LOOP, t);
        if (s == NULL) {
            return NULL;
        }
        li_block *body = (li_block *)li_arena_calloc(
            p->arena, 1, sizeof(li_block), _Alignof(li_block));
        if (body == NULL) {
            p->out->oom = true;
            return s;
        }
        *body = parse_block(p);
        s->u.loop_stmt.body = body;
        return s;
    }
    if (accept_kw(p, LI_KW_BREAK)) {
        li_stmt *s = new_stmt_cfg(p, cfg_preds, cfg_pred_count, LI_STMT_BREAK, t);
        if (s == NULL) {
            return NULL;
        }
        if (!accept_tt(p, LI_TT_SEMI)) {
            const li_token *c = cur(p);
            p_error(p, c->line, c->col, "LI-PARSE-0004",
                    "expected ';' after break");
            sync_stmt(p);
        }
        return s;
    }
    if (accept_kw(p, LI_KW_CONTINUE)) {
        li_stmt *s = new_stmt_cfg(p, cfg_preds, cfg_pred_count, LI_STMT_CONTINUE, t);
        if (s == NULL) {
            return NULL;
        }
        if (!accept_tt(p, LI_TT_SEMI)) {
            const li_token *c = cur(p);
            p_error(p, c->line, c->col, "LI-PARSE-0004",
                    "expected ';' after continue");
            sync_stmt(p);
        }
        return s;
    }
    if (accept_kw(p, LI_KW_UNSAFE)) {
        li_stmt *s = new_stmt_cfg(p, cfg_preds, cfg_pred_count, LI_STMT_UNSAFE, t);
        if (s == NULL) {
            return NULL;
        }
        li_block *body = (li_block *)li_arena_calloc(
            p->arena, 1, sizeof(li_block), _Alignof(li_block));
        if (body == NULL) {
            p->out->oom = true;
            return s;
        }
        *body = parse_block(p);
        s->u.unsafe_stmt.body = body;
        return s;
    }
    li_stmt *s = new_stmt_cfg(p, cfg_preds, cfg_pred_count, LI_STMT_EXPR, t);
    if (s == NULL) {
        return NULL;
    }
    s->u.expr.value = parse_expr(p);
    if (!accept_tt(p, LI_TT_SEMI)) {
        const li_token *c = cur(p);
        p_error(p, c->line, c->col, "LI-PARSE-0004",
                "expected ';' after expression");
        sync_stmt(p);
    }
    return s;
}

static li_block parse_block(parser *p)
{
    li_block block;
    block.stmts = NULL;
    block.stmt_count = 0;
    if (!expect_tt(p, LI_TT_LBRACE, "'{'")) {
        return block;
    }
    size_t cap = 0;
    while (!is_tt(cur(p), LI_TT_RBRACE) && !is_tt(cur(p), LI_TT_EOF)) {
        size_t before = p->pos;
        li_stmt *s = parse_stmt(p);
        if (s != NULL) {
            if (block.stmt_count == cap) {
                li_stmt **grown = (li_stmt **)p_grow(p, p->arena, block.stmts, &cap,
                                                     sizeof(li_stmt *));
                if (grown == NULL) {
                    return block;
                }
                block.stmts = grown;
            }
            if (!p->out->oom) {
                block.stmts[block.stmt_count++] = s;
            }
        }
        if (p->pos == before && !is_tt(cur(p), LI_TT_EOF)) {
            advance(p);
        }
        if (p->out->oom) {
            return block;
        }
    }
    (void)expect_tt(p, LI_TT_RBRACE, "'}'");
    return block;
}

/* 中文：解析函数级类型参数列表 <T, U>（泛型基础：仅类型参数名，不支持约束）。 */
/* English: parse a function-level type parameter list <T, U> (generics basics: names only, no bounds). */
static void parse_type_params(parser *p)
{
    if (!is_tt(cur(p), LI_TT_LT)) {
        return;
    }
    advance(p);
    for (;;) {
        const li_token *t = cur(p);
        if (!is_tt(t, LI_TT_IDENT)) {
            p_error(p, t->line, t->col, "LI-PARSE-0003",
                    "expected type parameter name");
            return;
        }
        if (p->type_param_count == p->type_param_cap) {
            const char **grown = (const char **)p_grow(
                p, p->sig_arena, p->type_params, &p->type_param_cap,
                sizeof(const char *));
            if (grown == NULL) {
                return;
            }
            p->type_params = grown;
            size_t *glens = (size_t *)p_grow(
                p, p->sig_arena, p->type_param_lens, &p->type_param_cap,
                sizeof(size_t));
            if (glens == NULL) {
                return;
            }
            p->type_param_lens = glens;
        }
        if (!p->out->oom) {
            p->type_params[p->type_param_count] = tok_text(p, t);
            p->type_param_lens[p->type_param_count] = t->len;
            p->type_param_count++;
        }
        advance(p);
        if (is_tt(cur(p), LI_TT_COLON)) {
            p_error(p, cur(p)->line, cur(p)->col, "LI-PARSE-0012",
                    "type parameter bounds are not supported in M2 generics basics");
            return;
        }
        if (accept_tt(p, LI_TT_COMMA)) {
            if (is_tt(cur(p), LI_TT_GT)) {
                break;
            }
            continue;
        }
        break;
    }
    if (!expect_tt(p, LI_TT_GT, "'>' after type parameters")) {
        return;
    }
}

static void parse_item(parser *p)
{
    /* 中文：每个新条目开始时重置类型参数状态（泛型基础）。 */
    /* English: reset type-parameter state at the start of each item (generics basics). */
    p->type_params = NULL;
    p->type_param_lens = NULL;
    p->type_param_count = 0;
    p->type_param_cap = 0;
    char entry_kind[16] = "";
    li_cfg_pred *cfg_preds = NULL;
    size_t cfg_pred_count = 0;
    if (!parse_attrs(p, &cfg_preds, &cfg_pred_count, entry_kind,
                     sizeof(entry_kind))) {
        sync_item(p);
        return;
    }

    bool is_public = false;
    if (accept_kw(p, LI_KW_PUB)) {
        is_public = true;
        if (accept_tt(p, LI_TT_LPAREN)) {
            if (is_kw(cur(p), LI_KW_PKG) || is_kw(cur(p), LI_KW_SUPER)) {
                advance(p);
            } else {
                p_error(p, cur(p)->line, cur(p)->col, "LI-PARSE-0008",
                        "expected 'pkg' or 'super'");
            }
            (void)expect_tt(p, LI_TT_RPAREN, "')'");
        }
    } else if (!accept_kw(p, LI_KW_PRIV)) {
        const li_token *t = cur(p);
        p_error(p, t->line, t->col, "LI-PARSE-0003",
                "items require explicit visibility: 'pub' or 'priv'");
        sync_item(p);
        return;
    }

    bool is_async = false;
    bool is_unsafe = false;
    bool is_const = false;
    for (;;) {
        if (accept_kw(p, LI_KW_ASYNC)) {
            is_async = true;
        } else if (accept_kw(p, LI_KW_UNSAFE)) {
            is_unsafe = true;
        } else if (accept_kw(p, LI_KW_CONST)) {
            is_const = true;
        } else {
            break;
        }
    }
    if (!accept_kw(p, LI_KW_FN)) {
        const li_token *t = cur(p);
        p_error(p, t->line, t->col, "LI-PARSE-0009",
                "only function items are supported in M1 subset");
        sync_item(p);
        return;
    }
    if (is_async) {
        p_error(p, cur(p)->line, cur(p)->col, "LI-PARSE-0013",
                "async functions are not supported in M1 subset");
    }
    const li_token *name = cur(p);
    if (!is_tt(name, LI_TT_IDENT)) {
        p_error(p, name->line, name->col, "LI-PARSE-0003",
                "expected function name");
        sync_item(p);
        return;
    }
    advance(p);
    parse_type_params(p);

    li_fn fn;
    memset(&fn, 0, sizeof(fn));
    fn.name = tok_text(p, name);
    fn.len = name->len;
    fn.is_public = is_public;
    fn.is_unsafe = is_unsafe;
    fn.is_async = is_async;
    fn.is_const = is_const;
    snprintf(fn.entry_kind, sizeof(fn.entry_kind), "%s", entry_kind);
    fn.line = name->line;
    fn.col = name->col;
    fn.return_type = li_ty_unit();
    fn.cfg_preds = cfg_preds;
    fn.cfg_pred_count = cfg_pred_count;

    if (!expect_tt(p, LI_TT_LPAREN, "'(' after function name")) {
        sync_item(p);
        return;
    }
    size_t pcap = 0;
    if (!is_tt(cur(p), LI_TT_RPAREN)) {
        for (;;) {
            const li_token *pname = cur(p);
            if (!is_tt(pname, LI_TT_IDENT)) {
                p_error(p, pname->line, pname->col, "LI-PARSE-0003",
                        "expected parameter name");
                sync_item(p);
                return;
            }
            advance(p);
            if (!expect_tt(p, LI_TT_COLON, "':' after parameter name")) {
                sync_item(p);
                return;
            }
            const li_type *ptype = parse_type(p);
            if (fn.param_count == pcap) {
                li_param *grown = (li_param *)p_grow(
                    p, p->sig_arena, fn.params, &pcap, sizeof(li_param));
                if (grown == NULL) {
                    return;
                }
                fn.params = grown;
            }
            if (!p->out->oom) {
                li_param *pr = &fn.params[fn.param_count++];
                pr->name = tok_text(p, pname);
                pr->len = pname->len;
                pr->type = ptype;
                pr->slot = -1;
            }
            if (!accept_tt(p, LI_TT_COMMA)) {
                break;
            }
            if (is_tt(cur(p), LI_TT_RPAREN)) {
                break;
            }
        }
    }
    if (!expect_tt(p, LI_TT_RPAREN, "')' after parameters")) {
        sync_item(p);
        return;
    }
    if (is_kw(cur(p), LI_KW_THROWS)) {
        p_error(p, cur(p)->line, cur(p)->col, "LI-PARSE-0013",
                "'throws' is not supported in M1 subset");
        sync_item(p);
        return;
    }
    if (accept_tt(p, LI_TT_ARROW)) {
        fn.return_type = parse_type(p);
    }
    if (is_kw(cur(p), LI_KW_WHERE)) {
        p_error(p, cur(p)->line, cur(p)->col, "LI-PARSE-0012",
                "'where' clauses are not supported in M1 subset");
        sync_item(p);
        return;
    }
    if (is_tt(cur(p), LI_TT_SEMI)) {
        p_error(p, cur(p)->line, cur(p)->col, "LI-PARSE-0013",
                "function body is required in M1 subset");
        advance(p);
        return;
    }
    fn.body = parse_block(p);
    if (p->out->oom) {
        return;
    }

    if (p->out->program.fn_count == p->fn_cap) {
        li_fn *grown = (li_fn *)p_grow(p, p->sig_arena,
                                       p->out->program.fns, &p->fn_cap,
                                       sizeof(li_fn));
        if (grown == NULL) {
            return;
        }
        p->out->program.fns = grown;
    }
    if (!p->out->oom) {
        fn.type_params = p->type_params;
        fn.type_param_count = p->type_param_count;
        p->out->program.fns[p->out->program.fn_count++] = fn;
    }
}

void li_parse_result_free(li_parse_result *result)
{
    if (result == NULL) {
        return;
    }
    free(result->diags);
    memset(result, 0, sizeof(*result));
}

static void cfg_diag(li_parse_result *out, const li_cfg_diag *err)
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
    snprintf(d->code, sizeof(d->code), "%s", err->code);
    d->line = err->line;
    d->col = err->col;
    snprintf(d->message, sizeof(d->message), "%s", err->message);
}

/* 中文：对节点上所有 @cfg 谓词求逻辑与（全部求值以报告诊断错误）。 */
/* English: AND all @cfg predicates on a node (evaluate every predicate so diagnostic errors are reported). */
static bool cfg_preds_enabled(const li_cfg_pred *preds, size_t count,
                              const li_cfg_config *cfg, li_parse_result *out)
{
    bool enabled = true;
    for (size_t i = 0; i < count; i++) {
        li_cfg_diag err;
        int r = li_cfg_eval(preds[i].text, preds[i].len, cfg, &err);
        if (r < 0) {
            err.line = preds[i].line;
            err.col = preds[i].col;
            cfg_diag(out, &err);
            enabled = false;
        } else if (r == 0) {
            enabled = false;
        }
    }
    return enabled;
}

static void cfg_filter_block(li_block *block, const li_cfg_config *cfg,
                             li_parse_result *out)
{
    if (block == NULL || block->stmts == NULL) {
        return;
    }
    size_t keep = 0;
    for (size_t i = 0; i < block->stmt_count; i++) {
        li_stmt *s = block->stmts[i];
        if (s == NULL || !cfg_preds_enabled(s->cfg_preds, s->cfg_pred_count,
                                            cfg, out)) {
            continue;
        }
        switch (s->kind) {
        case LI_STMT_IF:
            cfg_filter_block(s->u.if_stmt.then_block, cfg, out);
            cfg_filter_block(s->u.if_stmt.else_block, cfg, out);
            break;
        case LI_STMT_WHILE:
            cfg_filter_block(s->u.while_stmt.body, cfg, out);
            break;
        case LI_STMT_LOOP:
            cfg_filter_block(s->u.loop_stmt.body, cfg, out);
            break;
        case LI_STMT_UNSAFE:
            cfg_filter_block(s->u.unsafe_stmt.body, cfg, out);
            break;
        default:
            break;
        }
        block->stmts[keep++] = s;
    }
    block->stmt_count = keep;
}

/* 中文：删除 @cfg 为假的项与语句；被删除节点此前已完整通过词法与语法分析。 */
/* English: Delete items and statements whose @cfg is false; deleted nodes have already passed lexing and parsing. */
static void cfg_filter_program(li_program *prog, const li_cfg_config *cfg,
                               li_parse_result *out)
{
    size_t keep = 0;
    for (size_t i = 0; i < prog->fn_count; i++) {
        li_fn *fn = &prog->fns[i];
        if (!cfg_preds_enabled(fn->cfg_preds, fn->cfg_pred_count, cfg, out)) {
            continue;
        }
        cfg_filter_block(&fn->body, cfg, out);
        prog->fns[keep++] = *fn;
    }
    prog->fn_count = keep;
}

bool li_parse(const char *src, const li_token *tokens, size_t token_count,
              li_arena *arena, li_parse_result *out)
{
    return li_parse_ex(src, tokens, token_count, arena, arena, out);
}

bool li_parse_ex(const char *src, const li_token *tokens, size_t token_count,
                 li_arena *arena, li_arena *sig_arena, li_parse_result *out)
{
    return li_parse_with_cfg(src, tokens, token_count, arena, sig_arena,
                             NULL, out);
}

bool li_parse_with_cfg(const char *src, const li_token *tokens,
                       size_t token_count, li_arena *arena,
                       li_arena *sig_arena, const li_cfg_config *cfg,
                       li_parse_result *out)
{
    if (src == NULL || tokens == NULL || token_count == 0 || arena == NULL ||
        out == NULL) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    parser p;
    p.src = src;
    p.tokens = tokens;
    p.count = token_count;
    p.pos = 0;
    p.arena = arena;
    p.sig_arena = sig_arena == NULL ? arena : sig_arena;
    p.cfg = cfg;
    p.out = out;
    p.fn_cap = 0;

    while (!is_tt(cur(&p), LI_TT_EOF) && !out->oom) {
        size_t before = p.pos;
        parse_item(&p);
        if (p.pos == before) {
            advance(&p);
        }
    }
    if (cfg != NULL && !out->oom) {
        cfg_filter_program(&out->program, cfg, out);
    }
    return !out->oom;
}
