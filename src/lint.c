/* 中文：li 静态 lint 工具（同形异义、未使用局部变量、不可达语句）。 */
/* English: li static lint tool (homoglyph identifiers, unused locals, unreachable statements). */
#include "li/tools.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "li/base.h"
#include "li/lexer.h"
#include "li/parser.h"
#include "li/sema.h"

typedef struct {
    char code[24];
    uint32_t line;
    uint32_t col;
    char message[160];
} lint_diag;

typedef struct {
    lint_diag *items;
    size_t count;
    size_t cap;
    const char *path;
    bool deny;
} lint_ctx;

static void lint_warn(lint_ctx *c, const char *code, uint32_t line,
                      uint32_t col, const char *fmt, ...)
{
    if (c->count == c->cap) {
        size_t ncap = c->cap == 0 ? 8 : c->cap * 2;
        lint_diag *grown =
            (lint_diag *)realloc(c->items, ncap * sizeof(lint_diag));
        if (grown == NULL) {
            return;
        }
        c->items = grown;
        c->cap = ncap;
    }
    lint_diag *d = &c->items[c->count++];
    memset(d, 0, sizeof(*d));
    snprintf(d->code, sizeof(d->code), "%s", code);
    d->line = line;
    d->col = col;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(d->message, sizeof(d->message), fmt, ap);
    va_end(ap);
}

/* 中文：极简混淆骨架表（拉丁 → 西里尔/希腊相似字母），用于同形异义 lint。 */
/* English: Minimal confusable skeleton table (Latin -> Cyrillic/Greek lookalikes) for homoglyph lint. */
typedef struct {
    uint32_t cp;
    char ascii;
} confusable_map;

static const confusable_map CONFUSABLES[] = {
    {0x0430, 'a'}, {0x0435, 'e'}, {0x043E, 'o'}, {0x0440, 'p'},
    {0x0441, 'c'}, {0x0443, 'y'}, {0x0445, 'x'}, {0x0456, 'i'},
    {0x0458, 'j'}, {0x04CF, 'l'}, {0x03B1, 'a'}, {0x03B5, 'e'},
    {0x03BF, 'o'}, {0x03C1, 'p'}, {0x03C7, 'x'}, {0x03B9, 'i'},
    {0x03BA, 'k'}, {0x03BD, 'v'}, {0x03C5, 'u'},
};

static size_t utf8_decode(const char *s, size_t len, uint32_t *cp)
{
    unsigned char c = (unsigned char)s[0];
    if (c < 0x80) {
        *cp = c;
        return 1;
    }
    if ((c & 0xE0) == 0xC0 && len >= 2) {
        *cp = (uint32_t)(((c & 0x1F) << 6) | ((unsigned char)s[1] & 0x3F));
        return 2;
    }
    if ((c & 0xF0) == 0xE0 && len >= 3) {
        *cp = (uint32_t)(((c & 0x0F) << 12) |
                         (((unsigned char)s[1] & 0x3F) << 6) |
                         ((unsigned char)s[2] & 0x3F));
        return 3;
    }
    if ((c & 0xF8) == 0xF0 && len >= 4) {
        *cp = (uint32_t)(((c & 0x07) << 18) |
                         (((unsigned char)s[1] & 0x3F) << 12) |
                         (((unsigned char)s[2] & 0x3F) << 6) |
                         ((unsigned char)s[3] & 0x3F));
        return 4;
    }
    *cp = c;
    return 1;
}

static bool confusable_skeleton(const char *s, size_t len, char *out,
                                size_t cap)
{
    size_t i = 0;
    size_t j = 0;
    bool changed = false;
    while (i < len && j + 1 < cap) {
        uint32_t cp = 0;
        size_t n = utf8_decode(s + i, len - i, &cp);
        char mapped = 0;
        if (cp < 0x80) {
            mapped = (char)cp;
        } else {
            for (size_t k = 0; k < sizeof(CONFUSABLES) / sizeof(CONFUSABLES[0]);
                 k++) {
                if (CONFUSABLES[k].cp == cp) {
                    mapped = CONFUSABLES[k].ascii;
                    changed = true;
                    break;
                }
            }
        }
        if (mapped == 0) {
            if (j + n >= cap) {
                break;
            }
            memcpy(out + j, s + i, n);
            j += n;
        } else {
            out[j++] = mapped;
        }
        i += n;
    }
    out[j] = '\0';
    return changed;
}

typedef struct {
    const char *name;
    size_t len;
    uint32_t line;
    uint32_t col;
    bool used;
    bool is_param;
    bool reported;
} local_info;

#define LINT_MAX_LOCALS 128

typedef struct {
    lint_ctx *ctx;
    local_info locals[LINT_MAX_LOCALS];
    size_t local_count;
} local_scope;

static bool name_eq(const char *a, size_t alen, const char *b, size_t blen)
{
    return alen == blen && memcmp(a, b, alen) == 0;
}

static bool expr_has_side_effect(const li_expr *e);

static void scan_expr(local_scope *sc, const li_expr *e)
{
    if (e == NULL) {
        return;
    }
    switch (e->kind) {
    case LI_EXPR_IDENT:
        for (size_t i = 0; i < sc->local_count; i++) {
            if (name_eq(sc->locals[i].name, sc->locals[i].len,
                        e->u.ident.name, e->u.ident.len)) {
                sc->locals[i].used = true;
            }
        }
        break;
    case LI_EXPR_UNARY:
        scan_expr(sc, e->u.unary.operand);
        break;
    case LI_EXPR_BINARY:
        scan_expr(sc, e->u.binary.lhs);
        scan_expr(sc, e->u.binary.rhs);
        break;
    case LI_EXPR_CALL:
        for (size_t i = 0; i < e->u.call.arg_count; i++) {
            scan_expr(sc, e->u.call.args[i]);
        }
        break;
    case LI_EXPR_ASSIGN:
        scan_expr(sc, e->u.assign.target);
        scan_expr(sc, e->u.assign.value);
        break;
    case LI_EXPR_BORROW:
        scan_expr(sc, e->u.borrow.target);
        break;
    case LI_EXPR_DEREF:
        scan_expr(sc, e->u.deref.operand);
        break;
    case LI_EXPR_TUPLE:
    case LI_EXPR_ARRAY:
        for (size_t i = 0; i < e->u.tuple.count; i++) {
            scan_expr(sc, e->u.tuple.items[i]);
        }
        break;
    case LI_EXPR_INDEX:
        scan_expr(sc, e->u.index.base);
        scan_expr(sc, e->u.index.index);
        break;
    case LI_EXPR_FIELD:
        scan_expr(sc, e->u.field.base);
        break;
    default:
        break;
    }
    (void)expr_has_side_effect;
}

static bool expr_has_side_effect(const li_expr *e)
{
    (void)e;
    return true;
}

static bool stmt_terminates(const li_stmt *s)
{
    if (s == NULL) {
        return false;
    }
    if (s->kind == LI_STMT_RETURN || s->kind == LI_STMT_BREAK ||
        s->kind == LI_STMT_CONTINUE) {
        return true;
    }
    if (s->kind == LI_STMT_EXPR) {
        return false;
    }
    return false;
}

static void scan_block(local_scope *sc, const li_block *block);

static void scan_stmt(local_scope *sc, const li_stmt *s)
{
    if (s == NULL) {
        return;
    }
    switch (s->kind) {
    case LI_STMT_LET: {
        scan_expr(sc, s->u.let.init);
        if (sc->local_count < LINT_MAX_LOCALS && s->u.let.name != NULL) {
            local_info *li = &sc->locals[sc->local_count++];
            memset(li, 0, sizeof(*li));
            li->name = s->u.let.name;
            li->len = s->u.let.len;
            li->line = s->line;
            li->col = s->col;
        }
        break;
    }
    case LI_STMT_RETURN:
        scan_expr(sc, s->u.ret.value);
        break;
    case LI_STMT_EXPR:
        scan_expr(sc, s->u.expr.value);
        break;
    case LI_STMT_IF:
        scan_expr(sc, s->u.if_stmt.cond);
        scan_block(sc, s->u.if_stmt.then_block);
        scan_block(sc, s->u.if_stmt.else_block);
        break;
    case LI_STMT_WHILE:
        scan_expr(sc, s->u.while_stmt.cond);
        scan_block(sc, s->u.while_stmt.body);
        break;
    case LI_STMT_LOOP:
        scan_block(sc, s->u.loop_stmt.body);
        break;
    case LI_STMT_UNSAFE:
        scan_block(sc, s->u.unsafe_stmt.body);
        break;
    default:
        break;
    }
}

static void scan_block(local_scope *sc, const li_block *block)
{
    if (block == NULL) {
        return;
    }
    bool terminated = false;
    bool reported = false;
    for (size_t i = 0; i < block->stmt_count; i++) {
        const li_stmt *s = block->stmts[i];
        if (terminated && !reported) {
            lint_warn(sc->ctx, "LI-LINT-0005", s->line, s->col,
                      "unreachable statement");
            reported = true;
        }
        scan_stmt(sc, s);
        if (stmt_terminates(s)) {
            terminated = true;
        }
    }
}

static void check_locals(lint_ctx *ctx, const li_fn *fn)
{
    local_scope sc;
    memset(&sc, 0, sizeof(sc));
    sc.ctx = ctx;
    /* 形参与局部变量统一收集后检查未使用与同形异义。 */
    for (size_t i = 0; i < fn->param_count && sc.local_count < LINT_MAX_LOCALS;
         i++) {
        local_info *li = &sc.locals[sc.local_count++];
        memset(li, 0, sizeof(*li));
        li->name = fn->params[i].name;
        li->len = fn->params[i].len;
        li->line = fn->line;
        li->col = fn->col;
        li->is_param = true;
        li->used = true; /* 形参由调用方供给，不报未使用（保持接口稳定）。 */
    }
    scan_block(&sc, &fn->body);

    for (size_t i = 0; i < sc.local_count; i++) {
        local_info *a = &sc.locals[i];
        if (!a->is_param && !a->used) {
            lint_warn(ctx, "LI-LINT-0004", a->line, a->col,
                      "unused local variable '%.*s'", (int)a->len, a->name);
        }
    }
    /* 同形异义：同骨架但字节不同的标识符对。 */
    for (size_t i = 0; i < sc.local_count; i++) {
        for (size_t j = i + 1; j < sc.local_count; j++) {
            local_info *a = &sc.locals[i];
            local_info *b = &sc.locals[j];
            if (name_eq(a->name, a->len, b->name, b->len)) {
                continue;
            }
            char sa[128];
            char sb[128];
            confusable_skeleton(a->name, a->len, sa, sizeof(sa));
            confusable_skeleton(b->name, b->len, sb, sizeof(sb));
            if (strcmp(sa, sb) == 0) {
                lint_warn(ctx, "LI-LINT-0001", b->line, b->col,
                          "identifier '%.*s' is confusable with '%.*s'",
                          (int)b->len, b->name, (int)a->len, a->name);
            }
        }
    }
}

int li_cmd_lint(int argc, char **argv)
{
    bool deny = false;
    const char *path = NULL;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--deny") == 0) {
            deny = true;
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "li-lint: unknown option %s\n", argv[i]);
            return 2;
        } else {
            path = argv[i];
        }
    }
    if (path == NULL) {
        fprintf(stderr, "用法 / Usage: li lint [--deny] <file.li>\n");
        return 2;
    }
    char *src = NULL;
    size_t len = 0;
    if (!li_tool_read_file(path, &src, &len)) {
        fprintf(stderr, "%s: cannot read file\n", path);
        return 2;
    }
    li_lex_result lex;
    if (!li_lex(src, len, &lex)) {
        free(src);
        fprintf(stderr, "%s: out of memory\n", path);
        return 2;
    }
    int status = 0;
    size_t errs = 0;
    for (size_t i = 0; i < lex.diag_count; i++) {
        fprintf(stderr, "%s:%u:%u: error %s: %s\n", path,
                lex.diags[i].line, lex.diags[i].col, lex.diags[i].code,
                lex.diags[i].message);
        errs++;
    }
    li_arena arena;
    li_arena sig_arena;
    li_parse_result parse;
    memset(&parse, 0, sizeof(parse));
    bool have_ast = false;
    if (lex.diag_count == 0 && li_arena_init(&arena, 0) &&
        li_arena_init(&sig_arena, 0)) {
        if (li_parse(src, lex.tokens, lex.token_count, &arena, &parse)) {
            for (size_t i = 0; i < parse.diag_count; i++) {
                fprintf(stderr, "%s:%u:%u: error %s: %s\n", path,
                        parse.diags[i].line, parse.diags[i].col,
                        parse.diags[i].code, parse.diags[i].message);
                errs++;
            }
            if (parse.diag_count == 0) {
                li_sema_result sema;
                memset(&sema, 0, sizeof(sema));
                if (li_sema(&parse.program, &sema)) {
                    for (size_t i = 0; i < sema.diag_count; i++) {
                        fprintf(stderr, "%s:%u:%u: error %s: %s\n", path,
                                sema.diags[i].line, sema.diags[i].col,
                                sema.diags[i].code, sema.diags[i].message);
                        errs++;
                    }
                    if (sema.diag_count == 0) {
                        have_ast = true;
                    }
                }
                li_sema_result_free(&sema);
            }
        }
    }
    if (have_ast) {
        lint_ctx ctx;
        memset(&ctx, 0, sizeof(ctx));
        ctx.path = path;
        ctx.deny = deny;
        for (size_t i = 0; i < parse.program.fn_count; i++) {
            if (!li_fn_is_extern(&parse.program.fns[i])) {
                check_locals(&ctx, &parse.program.fns[i]);
            }
        }
        for (size_t i = 0; i < ctx.count; i++) {
            fprintf(stderr, "%s:%u:%u: warning %s: %s\n", path,
                    ctx.items[i].line, ctx.items[i].col, ctx.items[i].code,
                    ctx.items[i].message);
        }
        if (deny && ctx.count > 0) {
            status = 1;
        }
        if (ctx.count > 0) {
            fprintf(stderr, "lint: %zu warning(s)\n", ctx.count);
        }
        free(ctx.items);
    }
    if (errs > 0) {
        status = 1;
    }
    li_arena_destroy(&arena);
    li_arena_destroy(&sig_arena);
    li_parse_result_free(&parse);
    li_lex_result_free(&lex);
    free(src);
    return status;
}
