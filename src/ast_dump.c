/* 中文：与位置无关的结构化 AST 文本导出（用于中英文拼写等价性检查）。 */
/* English: Position-independent structured AST textual dump (for Chinese/English spelling equivalence checks). */
#include "li/ast.h"
#include "li/lexer.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static const char *type_name(li_type t)
{
    switch (t) {
    case LI_TYPE_UNIT: return "()";
    case LI_TYPE_I32: return "i32";
    case LI_TYPE_BOOL: return "bool";
    default: return "error";
    }
}

static bool append_fmt(li_buf *out, const char *fmt, ...)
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

static bool dump_expr(const li_expr *e, li_buf *out);
static bool dump_block(const li_block *b, li_buf *out, int indent);

static bool dump_indent(li_buf *out, int indent)
{
    for (int i = 0; i < indent; i++) {
        if (!li_buf_append(out, "  ", 2)) {
            return false;
        }
    }
    return true;
}

static const char *unary_op(int op)
{
    return op == LI_TT_MINUS ? "neg" : op == LI_TT_BANG ? "not" : "?";
}

static const char *binary_op(int op)
{
    switch (op) {
    case LI_TT_PLUS: return "add";
    case LI_TT_MINUS: return "sub";
    case LI_TT_STAR: return "mul";
    case LI_TT_SLASH: return "div";
    case LI_TT_PERCENT: return "rem";
    case LI_TT_EQEQ: return "eq";
    case LI_TT_NE: return "ne";
    case LI_TT_LT: return "lt";
    case LI_TT_LE: return "le";
    case LI_TT_GT: return "gt";
    case LI_TT_GE: return "ge";
    case LI_TT_AMPAMP: return "and";
    case LI_TT_PIPEPIPE: return "or";
    default: return "?";
    }
}

static bool dump_expr(const li_expr *e, li_buf *out)
{
    if (e == NULL) {
        return li_buf_append(out, "<null>", 6);
    }
    bool ok = true;
    switch (e->kind) {
    case LI_EXPR_INT:
        return append_fmt(out, "int(%llu)", (unsigned long long)e->u.int_value);
    case LI_EXPR_BOOL:
        return append_fmt(out, "bool(%s)", e->u.bool_value ? "true" : "false");
    case LI_EXPR_IDENT:
        return append_fmt(out, "ident(%.*s)", (int)e->u.ident.len,
                          e->u.ident.name);
    case LI_EXPR_UNARY:
        ok = append_fmt(out, "unary(%s, ", unary_op(e->u.unary.op));
        ok = ok && dump_expr(e->u.unary.operand, out);
        return ok && li_buf_append(out, ")", 1);
    case LI_EXPR_BINARY:
        ok = append_fmt(out, "binary(%s, ", binary_op(e->u.binary.op));
        ok = ok && dump_expr(e->u.binary.lhs, out);
        ok = ok && li_buf_append(out, ", ", 2);
        ok = ok && dump_expr(e->u.binary.rhs, out);
        return ok && li_buf_append(out, ")", 1);
    case LI_EXPR_CALL:
        ok = append_fmt(out, "call(%.*s, [", (int)e->u.call.len,
                        e->u.call.name);
        for (size_t i = 0; ok && i < e->u.call.arg_count; i++) {
            ok = append_fmt(out, "%s", i == 0 ? "" : ", ");
            ok = ok && dump_expr(e->u.call.args[i], out);
        }
        return ok && li_buf_append(out, "])", 2);
    case LI_EXPR_ASSIGN:
        ok = append_fmt(out, "assign(");
        ok = ok && dump_expr(e->u.assign.target, out);
        ok = ok && li_buf_append(out, ", ", 2);
        ok = ok && dump_expr(e->u.assign.value, out);
        return ok && li_buf_append(out, ")", 1);
    }
    return false;
}

static bool dump_stmt(const li_stmt *s, li_buf *out, int indent)
{
    if (!dump_indent(out, indent)) {
        return false;
    }
    bool ok = true;
    switch (s->kind) {
    case LI_STMT_LET:
        ok = append_fmt(out, "let %s %.*s%s%s = ",
                        s->u.let.is_mut ? "mut" : "immut",
                        (int)s->u.let.len, s->u.let.name,
                        s->u.let.has_type ? ": " : "",
                        s->u.let.has_type ? type_name(s->u.let.declared_type) : "");
        ok = ok && dump_expr(s->u.let.init, out);
        return ok && li_buf_append(out, ";\n", 2);
    case LI_STMT_RETURN:
        ok = li_buf_append(out, "return", 6);
        if (s->u.ret.value != NULL) {
            ok = ok && li_buf_append(out, " ", 1);
            ok = ok && dump_expr(s->u.ret.value, out);
        }
        return ok && li_buf_append(out, ";\n", 2);
    case LI_STMT_EXPR:
        ok = dump_expr(s->u.expr.value, out);
        return ok && li_buf_append(out, ";\n", 2);
    case LI_STMT_IF:
        ok = li_buf_append(out, "if ", 3);
        ok = ok && dump_expr(s->u.if_stmt.cond, out);
        ok = ok && li_buf_append(out, " {\n", 3);
        ok = ok && dump_block(s->u.if_stmt.then_block, out, indent + 1);
        if (s->u.if_stmt.else_block != NULL) {
            ok = ok && dump_indent(out, indent);
            ok = ok && li_buf_append(out, "} else {\n", 9);
            ok = ok && dump_block(s->u.if_stmt.else_block, out, indent + 1);
        }
        ok = ok && dump_indent(out, indent);
        return ok && li_buf_append(out, "}\n", 2);
    case LI_STMT_WHILE:
        ok = li_buf_append(out, "while ", 6);
        ok = ok && dump_expr(s->u.while_stmt.cond, out);
        ok = ok && li_buf_append(out, " {\n", 3);
        ok = ok && dump_block(s->u.while_stmt.body, out, indent + 1);
        ok = ok && dump_indent(out, indent);
        return ok && li_buf_append(out, "}\n", 2);
    case LI_STMT_LOOP:
        ok = li_buf_append(out, "loop {\n", 7);
        ok = ok && dump_block(s->u.loop_stmt.body, out, indent + 1);
        ok = ok && dump_indent(out, indent);
        return ok && li_buf_append(out, "}\n", 2);
    case LI_STMT_BREAK:
        return li_buf_append(out, "break;\n", 7);
    case LI_STMT_CONTINUE:
        return li_buf_append(out, "continue;\n", 10);
    }
    return false;
}

static bool dump_block(const li_block *b, li_buf *out, int indent)
{
    if (b == NULL) {
        return true;
    }
    for (size_t i = 0; i < b->stmt_count; i++) {
        if (!dump_stmt(b->stmts[i], out, indent)) {
            return false;
        }
    }
    return true;
}

bool li_ast_dump(const li_program *program, li_buf *out)
{
    if (program == NULL || out == NULL) {
        return false;
    }
    for (size_t i = 0; i < program->fn_count; i++) {
        const li_fn *fn = &program->fns[i];
        bool ok = append_fmt(out, "%s%s%s%s fn %.*s(",
                             fn->entry_kind[0] != '\0' ? "@entry(" : "",
                             fn->entry_kind[0] != '\0' ? fn->entry_kind : "",
                             fn->entry_kind[0] != '\0' ? ") " : "",
                             fn->is_public ? "pub" : "priv",
                             (int)fn->len, fn->name);
        for (size_t j = 0; ok && j < fn->param_count; j++) {
            ok = append_fmt(out, "%s%.*s: %s", j == 0 ? "" : ", ",
                            (int)fn->params[j].len, fn->params[j].name,
                            type_name(fn->params[j].type));
        }
        ok = ok && append_fmt(out, ") -> %s {\n", type_name(fn->return_type));
        ok = ok && dump_block(&fn->body, out, 1);
        ok = ok && li_buf_append(out, "}\n", 2);
        if (!ok) {
            return false;
        }
    }
    return true;
}
