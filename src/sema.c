/* 中文：li 语义分析与类型检查实现（M1 试点子集）。 */
/* English: li semantic analysis and type checking (M1 pilot subset). */
#include "li/sema.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LI_MAX_LOCALS 60

typedef struct {
    const char *name;
    size_t len;
    li_type type;
    int slot;
    bool is_mut;
} local_var;

typedef struct {
    li_program *program;
    li_sema_result *out;
    local_var locals[LI_MAX_LOCALS];
    size_t local_count;
    int slot_high;
    int loop_depth;
    li_fn *fn;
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

static int find_local(sema *s, const char *name, size_t len)
{
    for (size_t i = s->local_count; i > 0; i--) {
        if (name_eq(s->locals[i - 1].name, s->locals[i - 1].len, name, len)) {
            return (int)(i - 1);
        }
    }
    return -1;
}

static li_type check_expr(sema *s, li_expr *e);

static li_type check_expr_inner(sema *s, li_expr *e)
{
    switch (e->kind) {
    case LI_EXPR_INT:
        return LI_TYPE_I32;
    case LI_EXPR_BOOL:
        return LI_TYPE_BOOL;
    case LI_EXPR_IDENT: {
        int idx = find_local(s, e->u.ident.name, e->u.ident.len);
        if (idx < 0) {
            sema_error(s, e->line, e->col, "LI-NAME-0001",
                       "undeclared variable '%.*s'",
                       (int)e->u.ident.len, e->u.ident.name);
            return LI_TYPE_ERROR;
        }
        e->u.ident.slot = s->locals[idx].slot;
        return s->locals[idx].type;
    }
    case LI_EXPR_UNARY: {
        li_type t = check_expr(s, e->u.unary.operand);
        if (t == LI_TYPE_ERROR) {
            return LI_TYPE_ERROR;
        }
        int op = e->u.unary.op;
        if (op == LI_TT_MINUS) {
            if (t != LI_TYPE_I32) {
                sema_error(s, e->line, e->col, "LI-TYPE-0001",
                           "unary '-' requires i32");
                return LI_TYPE_ERROR;
            }
            return LI_TYPE_I32;
        }
        if (op == LI_TT_BANG) {
            if (t != LI_TYPE_BOOL) {
                sema_error(s, e->line, e->col, "LI-TYPE-0001",
                           "unary '!' requires bool");
                return LI_TYPE_ERROR;
            }
            return LI_TYPE_BOOL;
        }
        return LI_TYPE_ERROR;
    }
    case LI_EXPR_BINARY: {
        li_type lt = check_expr(s, e->u.binary.lhs);
        li_type rt = check_expr(s, e->u.binary.rhs);
        if (lt == LI_TYPE_ERROR || rt == LI_TYPE_ERROR) {
            return LI_TYPE_ERROR;
        }
        int op = e->u.binary.op;
        if (op == LI_TT_PLUS || op == LI_TT_MINUS || op == LI_TT_STAR ||
            op == LI_TT_SLASH || op == LI_TT_PERCENT) {
            if (lt != LI_TYPE_I32 || rt != LI_TYPE_I32) {
                sema_error(s, e->line, e->col, "LI-TYPE-0001",
                           "arithmetic operators require i32 operands");
                return LI_TYPE_ERROR;
            }
            return LI_TYPE_I32;
        }
        if (op == LI_TT_LT || op == LI_TT_LE || op == LI_TT_GT ||
            op == LI_TT_GE) {
            if (lt != LI_TYPE_I32 || rt != LI_TYPE_I32) {
                sema_error(s, e->line, e->col, "LI-TYPE-0001",
                           "ordering comparisons require i32 operands");
                return LI_TYPE_ERROR;
            }
            return LI_TYPE_BOOL;
        }
        if (op == LI_TT_EQEQ || op == LI_TT_NE) {
            if (lt != rt) {
                sema_error(s, e->line, e->col, "LI-TYPE-0001",
                           "equality operands must have the same type");
                return LI_TYPE_ERROR;
            }
            return LI_TYPE_BOOL;
        }
        if (op == LI_TT_AMPAMP || op == LI_TT_PIPEPIPE) {
            if (lt != LI_TYPE_BOOL || rt != LI_TYPE_BOOL) {
                sema_error(s, e->line, e->col, "LI-TYPE-0001",
                           "logical operators require bool operands");
                return LI_TYPE_ERROR;
            }
            return LI_TYPE_BOOL;
        }
        sema_error(s, e->line, e->col, "LI-TYPE-0001",
                   "unsupported binary operator in M1 subset");
        return LI_TYPE_ERROR;
    }
    case LI_EXPR_ASSIGN: {
        li_expr *target = e->u.assign.target;
        if (target->kind != LI_EXPR_IDENT) {
            sema_error(s, target->line, target->col, "LI-TYPE-0004",
                       "assignment target must be a variable");
            return LI_TYPE_ERROR;
        }
        int idx = find_local(s, target->u.ident.name, target->u.ident.len);
        if (idx < 0) {
            sema_error(s, target->line, target->col, "LI-NAME-0001",
                       "undeclared variable '%.*s'",
                       (int)target->u.ident.len, target->u.ident.name);
            return LI_TYPE_ERROR;
        }
        if (!s->locals[idx].is_mut) {
            sema_error(s, target->line, target->col, "LI-OWN-0001",
                       "cannot assign to immutable variable '%.*s'",
                       (int)target->u.ident.len, target->u.ident.name);
        }
        target->u.ident.slot = s->locals[idx].slot;
        target->type = s->locals[idx].type;
        li_type vt = check_expr(s, e->u.assign.value);
        if (vt == LI_TYPE_ERROR) {
            return LI_TYPE_ERROR;
        }
        if (vt != s->locals[idx].type) {
            sema_error(s, e->line, e->col, "LI-TYPE-0001",
                       "assignment type mismatch");
            return LI_TYPE_ERROR;
        }
        return vt;
    }
    case LI_EXPR_CALL: {
        int fn_index = -1;
        for (size_t i = 0; i < s->program->fn_count; i++) {
            li_fn *f = &s->program->fns[i];
            if (name_eq(f->name, f->len, e->u.call.name, e->u.call.len)) {
                fn_index = (int)i;
                break;
            }
        }
        if (fn_index < 0) {
            sema_error(s, e->line, e->col, "LI-NAME-0001",
                       "undeclared function '%.*s'",
                       (int)e->u.call.len, e->u.call.name);
            return LI_TYPE_ERROR;
        }
        li_fn *callee = &s->program->fns[fn_index];
        e->u.call.fn_index = fn_index;
        for (size_t i = 0; i < e->u.call.arg_count; i++) {
            e->u.call.args[i]->type = check_expr(s, e->u.call.args[i]);
        }
        if (e->u.call.arg_count > 8) {
            sema_error(s, e->line, e->col, "LI-TYPE-0002",
                       "at most 8 arguments are supported in M1 subset");
        }
        if (e->u.call.arg_count != callee->param_count) {
            sema_error(s, e->line, e->col, "LI-TYPE-0002",
                       "function '%.*s' expects %zu arguments, got %zu",
                       (int)callee->len, callee->name, callee->param_count,
                       e->u.call.arg_count);
            return callee->return_type;
        }
        for (size_t i = 0; i < e->u.call.arg_count; i++) {
            if (e->u.call.args[i]->type != callee->params[i].type &&
                e->u.call.args[i]->type != LI_TYPE_ERROR) {
                sema_error(s, e->u.call.args[i]->line,
                           e->u.call.args[i]->col, "LI-TYPE-0001",
                           "argument %zu type mismatch", i + 1);
            }
        }
        return callee->return_type;
    }
    }
    return LI_TYPE_ERROR;
}

static li_type check_expr(sema *s, li_expr *e)
{
    if (e == NULL) {
        return LI_TYPE_ERROR;
    }
    e->type = check_expr_inner(s, e);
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
    const li_stmt *last = b->stmts[b->stmt_count - 1];
    if (last->kind == LI_STMT_RETURN) {
        return true;
    }
    if (last->kind == LI_STMT_IF && last->u.if_stmt.else_block != NULL) {
        return block_always_returns(last->u.if_stmt.then_block) &&
               block_always_returns(last->u.if_stmt.else_block);
    }
    if (last->kind == LI_STMT_LOOP) {
        return !block_contains_break(last->u.loop_stmt.body);
    }
    return false;
}

static void check_block(sema *s, const li_block *block, li_type expected_ret);

static void check_stmt(sema *s, const li_stmt *stmt, li_type expected_ret)
{
    switch (stmt->kind) {
    case LI_STMT_LET: {
        li_type init_type = LI_TYPE_ERROR;
        if (stmt->u.let.init != NULL) {
            check_expr(s, stmt->u.let.init);
            init_type = stmt->u.let.init->type;
        }
        li_type final_type = init_type;
        if (stmt->u.let.has_type) {
            final_type = stmt->u.let.declared_type;
            if (init_type != LI_TYPE_ERROR &&
                init_type != stmt->u.let.declared_type) {
                sema_error(s, stmt->line, stmt->col, "LI-TYPE-0001",
                           "let initializer type does not match annotation");
            }
        }
        if (final_type == LI_TYPE_ERROR) {
            final_type = LI_TYPE_I32;
        }
        if (s->local_count >= LI_MAX_LOCALS ||
            s->slot_high >= LI_MAX_LOCALS) {
            sema_error(s, stmt->line, stmt->col, "LI-TYPE-0005",
                       "too many local variables in one function (limit %d)",
                       LI_MAX_LOCALS);
            return;
        }
        int slot = s->slot_high++;
        local_var *v = &s->locals[s->local_count++];
        v->name = stmt->u.let.name;
        v->len = stmt->u.let.len;
        v->type = final_type;
        v->slot = slot;
        v->is_mut = stmt->u.let.is_mut;
        /* 中文：把槽位写回语句节点。 / English: Write the slot back into the statement node. */
        ((li_stmt *)stmt)->u.let.slot = slot;
        break;
    }
    case LI_STMT_RETURN: {
        li_type actual = LI_TYPE_UNIT;
        if (stmt->u.ret.value != NULL) {
            check_expr(s, stmt->u.ret.value);
            actual = stmt->u.ret.value->type;
        }
        if (actual != LI_TYPE_ERROR && actual != expected_ret) {
            sema_error(s, stmt->line, stmt->col, "LI-TYPE-0001",
                       "return type mismatch");
        }
        break;
    }
    case LI_STMT_EXPR:
        check_expr(s, stmt->u.expr.value);
        break;
    case LI_STMT_IF: {
        check_expr(s, stmt->u.if_stmt.cond);
        if (stmt->u.if_stmt.cond != NULL &&
            stmt->u.if_stmt.cond->type != LI_TYPE_BOOL &&
            stmt->u.if_stmt.cond->type != LI_TYPE_ERROR) {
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
        check_expr(s, stmt->u.while_stmt.cond);
        if (stmt->u.while_stmt.cond != NULL &&
            stmt->u.while_stmt.cond->type != LI_TYPE_BOOL &&
            stmt->u.while_stmt.cond->type != LI_TYPE_ERROR) {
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
    case LI_STMT_BREAK:
    case LI_STMT_CONTINUE:
        if (s->loop_depth == 0) {
            sema_error(s, stmt->line, stmt->col, "LI-TYPE-0006",
                       "break/continue outside a loop");
        }
        break;
    }
}

static void check_block(sema *s, const li_block *block, li_type expected_ret)
{
    if (block == NULL) {
        return;
    }
    size_t saved = s->local_count;
    for (size_t i = 0; i < block->stmt_count; i++) {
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

    for (size_t i = 0; i < program->fn_count; i++) {
        li_fn *f = &program->fns[i];
        f->fn_index = (int)i;
        for (size_t j = 0; j < i; j++) {
            li_fn *g = &program->fns[j];
            if (name_eq(f->name, f->len, g->name, g->len)) {
                sema_error(&s, f->line, f->col, "LI-NAME-0004",
                           "duplicate function '%.*s'",
                           (int)f->len, f->name);
                break;
            }
        }
        if (f->entry_kind[0] != '\0') {
            if (strcmp(f->entry_kind, "main") != 0) {
                sema_error(&s, f->line, f->col, "LI-MOD-0007",
                           "entry kind '%s' is not supported in M1 subset",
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
            if (f->return_type != LI_TYPE_I32 &&
                f->return_type != LI_TYPE_UNIT) {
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
        s.fn = f;
        s.local_count = 0;
        s.slot_high = 0;
        s.loop_depth = 0;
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
            f->params[j].slot = v->slot;
        }
        check_block(&s, &f->body, f->return_type);
        if (f->return_type != LI_TYPE_UNIT &&
            !block_always_returns(&f->body) && !out->oom) {
            sema_error(&s, f->line, f->col, "LI-TYPE-0003",
                       "function '%.*s' may fall off the end without returning",
                       (int)f->len, f->name);
        }
        f->local_count = s.slot_high;
    }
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
