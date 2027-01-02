/* 中文：与位置无关的结构化 AST 文本导出（用于中英文拼写等价性检查）。 */
/* English: Position-independent structured AST textual dump (for Chinese/English spelling equivalence checks). */
#include "li/ast.h"
#include "li/lexer.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* 中文：前向声明，供 dump_type 输出数组长度。 / English: forward declaration used by dump_type to print array lengths. */
static bool append_fmt(li_buf *out, const char *fmt, ...);

/* 中文：类型文本导出（递归支持参数化类型；仅用于 AST/IR 文本导出）。 */
/* English: Type text dump (recursive over parameterized types; used only for AST/IR textual dumps). */
static bool dump_type(const li_type *t, li_buf *out)
{
    if (t == NULL) {
        return li_buf_append(out, "error", 5);
    }
    switch (t->kind) {
    case LI_TK_UNIT: return li_buf_append(out, "()", 2);
    case LI_TK_NEVER: return li_buf_append(out, "!", 1);
    case LI_TK_BOOL: return li_buf_append(out, "bool", 4);
    case LI_TK_I8: return li_buf_append(out, "i8", 2);
    case LI_TK_I16: return li_buf_append(out, "i16", 3);
    case LI_TK_I32: return li_buf_append(out, "i32", 3);
    case LI_TK_I64: return li_buf_append(out, "i64", 3);
    case LI_TK_ISIZE: return li_buf_append(out, "isize", 5);
    case LI_TK_U8: return li_buf_append(out, "u8", 2);
    case LI_TK_U16: return li_buf_append(out, "u16", 3);
    case LI_TK_U32: return li_buf_append(out, "u32", 3);
    case LI_TK_U64: return li_buf_append(out, "u64", 3);
    case LI_TK_USIZE: return li_buf_append(out, "usize", 5);
    case LI_TK_F32: return li_buf_append(out, "f32", 3);
    case LI_TK_F64: return li_buf_append(out, "f64", 3);
    case LI_TK_STRUCT:
        return t->param_name != NULL
                   ? li_buf_append(out, t->param_name, t->param_len)
                   : li_buf_append(out, "struct", 6);
    case LI_TK_CHAR: return li_buf_append(out, "char", 4);
    case LI_TK_STR: return li_buf_append(out, "str", 3);
    case LI_TK_REF:
        if (!li_buf_append(out, "&", 1)) {
            return false;
        }
        return dump_type(t->elem, out);
    case LI_TK_MUT_REF:
        if (!li_buf_append(out, "&mut ", 5)) {
            return false;
        }
        return dump_type(t->elem, out);
    case LI_TK_RAW_CONST:
        if (!li_buf_append(out, "*const ", 7)) {
            return false;
        }
        return dump_type(t->elem, out);
    case LI_TK_RAW_MUT:
        if (!li_buf_append(out, "*mut ", 5)) {
            return false;
        }
        return dump_type(t->elem, out);
    case LI_TK_TUPLE:
        if (!li_buf_append(out, "(", 1)) {
            return false;
        }
        for (size_t i = 0; i < t->count; i++) {
            if (i > 0 && !li_buf_append(out, ", ", 2)) {
                return false;
            }
            if (!dump_type(t->elems[i], out)) {
                return false;
            }
        }
        return li_buf_append(out, t->count == 1 ? ",)" : ")", t->count == 1 ? 2 : 1);
    case LI_TK_ARRAY:
        if (!li_buf_append(out, "[", 1)) {
            return false;
        }
        if (!dump_type(t->elem, out)) {
            return false;
        }
        if (!li_buf_append(out, "; ", 2)) {
            return false;
        }
        if (!append_fmt(out, "%llu", (unsigned long long)t->array_len)) {
            return false;
        }
        return li_buf_append(out, "]", 1);
    case LI_TK_GC:
    case LI_TK_RC:
    case LI_TK_ARC: {
        const char *name = t->kind == LI_TK_GC ? "Gc"
                          : t->kind == LI_TK_RC ? "Rc" : "Arc";
        if (!li_buf_append(out, name, 2)) {
            return false;
        }
        if (!li_buf_append(out, "<", 1)) {
            return false;
        }
        if (!dump_type(t->elem, out)) {
            return false;
        }
        return li_buf_append(out, ">", 1);
    }
    default:
        return li_buf_append(out, "error", 5);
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

/* 中文：向缓冲区追加类型文本的辅助函数。 / English: Helper appending a type's text to the buffer. */
static bool append_type(li_buf *out, const li_type *t)
{
    return dump_type(t, out);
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
    case LI_EXPR_FLOAT:
        return append_fmt(out, "float(%g)", e->u.float_value);
    case LI_EXPR_CHAR:
        return append_fmt(out, "char(%u)", (unsigned)e->u.char_value);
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
    case LI_EXPR_BORROW:
        ok = append_fmt(out, "borrow(%s, ", e->u.borrow.is_mut ? "mut" : "shared");
        ok = ok && dump_expr(e->u.borrow.target, out);
        return ok && li_buf_append(out, ")", 1);
    case LI_EXPR_DEREF:
        ok = li_buf_append(out, "deref(", 6);
        ok = ok && dump_expr(e->u.deref.operand, out);
        return ok && li_buf_append(out, ")", 1);
    case LI_EXPR_TUPLE:
        ok = li_buf_append(out, "tuple([", 7);
        for (size_t i = 0; ok && i < e->u.tuple.count; i++) {
            ok = append_fmt(out, "%s", i == 0 ? "" : ", ");
            ok = ok && dump_expr(e->u.tuple.items[i], out);
        }
        return ok && li_buf_append(out, "])", 2);
    case LI_EXPR_ARRAY:
        ok = li_buf_append(out, "array([", 7);
        for (size_t i = 0; ok && i < e->u.array.count; i++) {
            ok = append_fmt(out, "%s", i == 0 ? "" : ", ");
            ok = ok && dump_expr(e->u.array.items[i], out);
        }
        return ok && li_buf_append(out, "])", 2);
    case LI_EXPR_INDEX:
        ok = li_buf_append(out, "index(", 6);
        ok = ok && dump_expr(e->u.index.base, out);
        ok = ok && li_buf_append(out, ", ", 2);
        ok = ok && dump_expr(e->u.index.index, out);
        return ok && li_buf_append(out, ")", 1);
    case LI_EXPR_FIELD:
        ok = append_fmt(out, "field(");
        ok = ok && dump_expr(e->u.field.base, out);
        ok = ok && li_buf_append(out, ", ", 2);
        ok = ok && append_fmt(out, "%llu",
                              (unsigned long long)e->u.field.field_index);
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
        ok = append_fmt(out, "let %s %.*s%s",
                        s->u.let.is_mut ? "mut" : "immut",
                        (int)s->u.let.len, s->u.let.name,
                        s->u.let.has_type ? ": " : "");
        if (ok && s->u.let.has_type) {
            ok = append_type(out, s->u.let.declared_type);
        }
        ok = ok && li_buf_append(out, " = ", 3);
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
    case LI_STMT_UNSAFE:
        ok = li_buf_append(out, "unsafe {\n", 9);
        ok = ok && dump_block(s->u.unsafe_stmt.body, out, indent + 1);
        ok = ok && dump_indent(out, indent);
        return ok && li_buf_append(out, "}\n", 2);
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
            ok = append_fmt(out, "%s%.*s: ", j == 0 ? "" : ", ",
                            (int)fn->params[j].len, fn->params[j].name);
            ok = ok && append_type(out, fn->params[j].type);
        }
        ok = ok && li_buf_append(out, ") -> ", 4);
        ok = ok && append_type(out, fn->return_type);
        ok = ok && li_buf_append(out, " {\n", 3);
        ok = ok && dump_block(&fn->body, out, 1);
        ok = ok && li_buf_append(out, "}\n", 2);
        if (!ok) {
            return false;
        }
    }
    return true;
}
