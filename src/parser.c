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
    li_arena *arena;
    li_parse_result *out;
    size_t fn_cap;
} parser;

/* 中文：在区域内把数组容量翻倍并复制旧元素。 */
/* English: Double an array capacity in the arena and copy old elements. */
static void *p_grow(parser *p, void *old, size_t *cap, size_t elem_size)
{
    size_t new_cap = *cap == 0 ? 4 : *cap * 2;
    void *fresh = li_arena_calloc(p->arena, new_cap, elem_size,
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

static li_type parse_type(parser *p)
{
    const li_token *t = cur(p);
    if (is_tt(t, LI_TT_LPAREN)) {
        advance(p);
        if (!expect_tt(p, LI_TT_RPAREN, "')'")) {
            return LI_TYPE_ERROR;
        }
        return LI_TYPE_UNIT;
    }
    if (is_tt(t, LI_TT_IDENT)) {
        if (t->len == 3 && memcmp(tok_text(p, t), "i32", 3) == 0) {
            advance(p);
            return LI_TYPE_I32;
        }
        if (t->len == 4 && memcmp(tok_text(p, t), "bool", 4) == 0) {
            advance(p);
            return LI_TYPE_BOOL;
        }
    }
    p_error(p, t->line, t->col, "LI-PARSE-0010",
            "unsupported type in M1 subset (expected i32, bool, or ())");
    advance(p);
    return LI_TYPE_ERROR;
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
            e->type = LI_TYPE_I32;
        }
        if (overflow) {
            p_error(p, t->line, t->col, "LI-PARSE-0005",
                    "integer literal overflows 64 bits");
        }
        return e;
    }
    if (is_kw(t, LI_KW_TRUE) || is_kw(t, LI_KW_FALSE)) {
        advance(p);
        li_expr *e = new_expr(p, LI_EXPR_BOOL, t);
        if (e != NULL) {
            e->u.bool_value = t->kw == LI_KW_TRUE;
            e->type = LI_TYPE_BOOL;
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
                            p, call->u.call.args, &cap, sizeof(li_expr *));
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
        li_expr *inner = parse_expr(p);
        (void)expect_tt(p, LI_TT_RPAREN, "')'");
        return inner;
    }
    p_error(p, t->line, t->col, "LI-PARSE-0002",
            "expected expression");
    if (!is_tt(t, LI_TT_EOF)) {
        advance(p);
    }
    return new_expr(p, LI_EXPR_INT, t);
}

static li_expr *parse_unary(parser *p)
{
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
    return parse_primary(p);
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

static li_stmt *parse_stmt(parser *p)
{
    const li_token *t = cur(p);
    if (accept_kw(p, LI_KW_LET)) {
        li_stmt *s = new_stmt(p, LI_STMT_LET, t);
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
        li_stmt *s = new_stmt(p, LI_STMT_RETURN, t);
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
        li_stmt *s = new_stmt(p, LI_STMT_IF, t);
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
        li_stmt *s = new_stmt(p, LI_STMT_WHILE, t);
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
        li_stmt *s = new_stmt(p, LI_STMT_LOOP, t);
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
        li_stmt *s = new_stmt(p, LI_STMT_BREAK, t);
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
        li_stmt *s = new_stmt(p, LI_STMT_CONTINUE, t);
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
    li_stmt *s = new_stmt(p, LI_STMT_EXPR, t);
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
                li_stmt **grown = (li_stmt **)p_grow(p, block.stmts, &cap,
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

static void skip_generics_if_any(parser *p)
{
    if (!is_tt(cur(p), LI_TT_LT)) {
        return;
    }
    p_error(p, cur(p)->line, cur(p)->col, "LI-PARSE-0012",
            "generics are not supported in M1 subset");
    int depth = 0;
    while (!is_tt(cur(p), LI_TT_EOF)) {
        if (is_tt(cur(p), LI_TT_LT)) {
            depth++;
        } else if (is_tt(cur(p), LI_TT_GT)) {
            depth--;
            if (depth == 0) {
                advance(p);
                return;
            }
        }
        advance(p);
    }
}

static void parse_item(parser *p)
{
    char entry_kind[16] = "";
    while (is_tt(cur(p), LI_TT_AT)) {
        const li_token *at = advance(p);
        const li_token *name = cur(p);
        if (!is_tt(name, LI_TT_IDENT)) {
            p_error(p, at->line, at->col, "LI-PARSE-0006",
                    "expected attribute name after '@'");
            sync_item(p);
            return;
        }
        advance(p);
        if (name->len == 5 && memcmp(tok_text(p, name), "entry", 5) == 0) {
            if (!expect_tt(p, LI_TT_LPAREN, "'(' after @entry")) {
                sync_item(p);
                return;
            }
            const li_token *kind = cur(p);
            if (!is_tt(kind, LI_TT_IDENT)) {
                p_error(p, kind->line, kind->col, "LI-PARSE-0006",
                        "expected entry kind");
                sync_item(p);
                return;
            }
            advance(p);
            size_t n = kind->len < sizeof(entry_kind) - 1 ? kind->len
                                                          : sizeof(entry_kind) - 1;
            memcpy(entry_kind, tok_text(p, kind), n);
            entry_kind[n] = '\0';
            if (!expect_tt(p, LI_TT_RPAREN, "')' after @entry kind")) {
                sync_item(p);
                return;
            }
        } else {
            p_error(p, name->line, name->col, "LI-PARSE-0007",
                    "unsupported attribute in M1 subset");
            sync_item(p);
            return;
        }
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
    skip_generics_if_any(p);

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
    fn.return_type = LI_TYPE_UNIT;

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
            li_type ptype = parse_type(p);
            if (fn.param_count == pcap) {
                li_param *grown = (li_param *)p_grow(p, fn.params, &pcap,
                                                     sizeof(li_param));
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
        li_fn *grown = (li_fn *)p_grow(p, p->out->program.fns, &p->fn_cap,
                                       sizeof(li_fn));
        if (grown == NULL) {
            return;
        }
        p->out->program.fns = grown;
    }
    if (!p->out->oom) {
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

bool li_parse(const char *src, const li_token *tokens, size_t token_count,
              li_arena *arena, li_parse_result *out)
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
    p.out = out;
    p.fn_cap = 0;

    while (!is_tt(cur(&p), LI_TT_EOF) && !out->oom) {
        size_t before = p.pos;
        parse_item(&p);
        if (p.pos == before) {
            advance(&p);
        }
    }
    return !out->oom;
}
