/* 中文：li 调试适配器（DAP over stdio）：AST 级断点、单步、调用栈与变量查看。 */
/* English: li debug adapter (DAP over stdio): AST-level breakpoints, stepping, call stack, and variables. */
#include "li/tools.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "li/base.h"
#include "li/lexer.h"
#include "li/parser.h"
#include "li/protocol.h"
#include "li/sema.h"

#define DBG_MAX_FRAMES 128
#define DBG_MAX_SLOTS 64
#define DBG_MAX_BPS 64
#define DBG_STEP_LIMIT 2000000

typedef struct {
    int fn_index;
    int line;
    int col;
    int64_t slots[DBG_MAX_SLOTS];
    uint64_t defined;
} dbg_frame;

typedef enum {
    DBG_OK = 0,
    DBG_RETURN,
    DBG_BREAK,
    DBG_CONTINUE,
    DBG_STOPPED,
    DBG_ERROR
} dbg_status;

typedef struct {
    const li_program *program;
    dbg_frame frames[DBG_MAX_FRAMES];
    int depth;
    int seq;              /* 当前执行的语句序号 */
    int last_seq;         /* 上次暂停时的序号 */
    int last_depth;       /* 上次暂停时的栈深 */
    int mode;             /* 0 continue, 1 next, 2 stepIn, 3 stepOut */
    int bps[DBG_MAX_BPS];
    int bp_count;
    char stop_reason[32];
    int stop_line;
    int stop_col;
    int64_t result;
    bool failed;
    char error[160];
    int steps;
} dbg_state;

static bool dbg_tick(dbg_state *d, int line, int col)
{
    if (++d->steps > DBG_STEP_LIMIT) {
        d->failed = true;
        snprintf(d->error, sizeof(d->error), "step limit exceeded");
        return false;
    }
    d->seq++;
    if (d->seq <= d->last_seq) {
        return true;
    }
    bool hit = false;
    const char *reason = NULL;
    if (d->mode == 0) {
        for (int i = 0; i < d->bp_count; i++) {
            if (d->bps[i] == line) {
                hit = true;
                reason = "breakpoint";
                break;
            }
        }
    } else if (d->mode == 1) {
        if (d->depth <= d->last_depth) {
            hit = true;
            reason = "step";
        }
    } else if (d->mode == 2) {
        hit = true;
        reason = "step";
    } else if (d->mode == 3) {
        if (d->depth < d->last_depth) {
            hit = true;
            reason = "step";
        }
    }
    if (hit) {
        d->stop_line = line;
        d->stop_col = col;
        snprintf(d->stop_reason, sizeof(d->stop_reason), "%s", reason);
        return false;
    }
    return true;
}

static dbg_status dbg_block(dbg_state *d, const li_block *b);
static dbg_status dbg_stmt(dbg_state *d, const li_stmt *s);

static void dbg_set_slot(dbg_state *d, int slot, int64_t v)
{
    if (slot >= 0 && slot < DBG_MAX_SLOTS && d->depth > 0) {
        d->frames[d->depth - 1].slots[slot] = v;
        d->frames[d->depth - 1].defined |= (uint64_t)1 << slot;
    }
}

typedef struct {
    int slot;
    const char *name;
    size_t len;
    int line;
} dbg_local;

static void dbg_collect_lets(const li_block *b, dbg_local *out, int *count,
                             int cap)
{
    if (b == NULL) {
        return;
    }
    for (size_t i = 0; i < b->stmt_count; i++) {
        const li_stmt *st = b->stmts[i];
        if (st == NULL) {
            continue;
        }
        if (st->kind == LI_STMT_LET && st->u.let.slot >= 0 &&
            *count < cap) {
            dbg_local *l = &out[*count];
            l->slot = st->u.let.slot;
            l->name = st->u.let.name;
            l->len = st->u.let.len;
            l->line = (int)st->line;
            (*count)++;
        } else if (st->kind == LI_STMT_IF) {
            dbg_collect_lets(st->u.if_stmt.then_block, out, count, cap);
            dbg_collect_lets(st->u.if_stmt.else_block, out, count, cap);
        } else if (st->kind == LI_STMT_WHILE) {
            dbg_collect_lets(st->u.while_stmt.body, out, count, cap);
        } else if (st->kind == LI_STMT_LOOP) {
            dbg_collect_lets(st->u.loop_stmt.body, out, count, cap);
        } else if (st->kind == LI_STMT_UNSAFE) {
            dbg_collect_lets(st->u.unsafe_stmt.body, out, count, cap);
        }
    }
}

static bool dbg_get_slot(dbg_state *d, int slot, int64_t *v)
{
    if (slot >= 0 && slot < DBG_MAX_SLOTS && d->depth > 0) {
        *v = d->frames[d->depth - 1].slots[slot];
        return true;
    }
    return false;
}

static dbg_status dbg_call(dbg_state *d, const li_expr *e, int64_t *out);

static dbg_status dbg_expr(dbg_state *d, const li_expr *e, int64_t *out)
{
    if (e == NULL) {
        *out = 0;
        return DBG_OK;
    }
    switch (e->kind) {
    case LI_EXPR_INT:
        *out = (int64_t)e->u.int_value;
        return DBG_OK;
    case LI_EXPR_BOOL:
        *out = e->u.bool_value ? 1 : 0;
        return DBG_OK;
    case LI_EXPR_IDENT:
        if (!dbg_get_slot(d, e->u.ident.slot, out)) {
            d->failed = true;
            snprintf(d->error, sizeof(d->error), "invalid slot");
            return DBG_ERROR;
        }
        return DBG_OK;
    case LI_EXPR_UNARY: {
        int64_t v = 0;
        dbg_status st = dbg_expr(d, e->u.unary.operand, &v);
        if (st != DBG_OK) {
            return st;
        }
        if (e->u.unary.op == LI_TT_MINUS) {
            *out = -v;
        } else {
            *out = v == 0 ? 1 : 0;
        }
        return DBG_OK;
    }
    case LI_EXPR_BINARY: {
        int64_t a = 0;
        int64_t b = 0;
        dbg_status st = dbg_expr(d, e->u.binary.lhs, &a);
        if (st != DBG_OK) {
            return st;
        }
        /* 中文：短路求值 && / ||。 */
        if (e->u.binary.op == LI_TT_AMPAMP) {
            if (a == 0) {
                *out = 0;
                return DBG_OK;
            }
            st = dbg_expr(d, e->u.binary.rhs, &b);
            if (st != DBG_OK) {
                return st;
            }
            *out = b != 0 ? 1 : 0;
            return DBG_OK;
        }
        if (e->u.binary.op == LI_TT_PIPEPIPE) {
            if (a != 0) {
                *out = 1;
                return DBG_OK;
            }
            st = dbg_expr(d, e->u.binary.rhs, &b);
            if (st != DBG_OK) {
                return st;
            }
            *out = b != 0 ? 1 : 0;
            return DBG_OK;
        }
        st = dbg_expr(d, e->u.binary.rhs, &b);
        if (st != DBG_OK) {
            return st;
        }
        switch (e->u.binary.op) {
        case LI_TT_PLUS: *out = a + b; break;
        case LI_TT_MINUS: *out = a - b; break;
        case LI_TT_STAR: *out = a * b; break;
        case LI_TT_SLASH:
            if (b == 0) {
                d->failed = true;
                snprintf(d->error, sizeof(d->error), "division by zero");
                return DBG_ERROR;
            }
            *out = a / b;
            break;
        case LI_TT_PERCENT:
            if (b == 0) {
                d->failed = true;
                snprintf(d->error, sizeof(d->error), "division by zero");
                return DBG_ERROR;
            }
            *out = a % b;
            break;
        case LI_TT_EQEQ: *out = a == b ? 1 : 0; break;
        case LI_TT_NE: *out = a != b ? 1 : 0; break;
        case LI_TT_LT: *out = a < b ? 1 : 0; break;
        case LI_TT_LE: *out = a <= b ? 1 : 0; break;
        case LI_TT_GT: *out = a > b ? 1 : 0; break;
        case LI_TT_GE: *out = a >= b ? 1 : 0; break;
        case LI_TT_AMP: *out = a & b; break;
        case LI_TT_PIPE: *out = a | b; break;
        case LI_TT_CARET: *out = a ^ b; break;
        case LI_TT_SHL: *out = a << b; break;
        case LI_TT_SHR: *out = (int64_t)((uint64_t)a >> b); break;
        default:
            d->failed = true;
            snprintf(d->error, sizeof(d->error), "unsupported binary op");
            return DBG_ERROR;
        }
        return DBG_OK;
    }
    case LI_EXPR_CALL:
        return dbg_call(d, e, out);
    case LI_EXPR_ASSIGN: {
        int64_t v = 0;
        dbg_status st = dbg_expr(d, e->u.assign.value, &v);
        if (st != DBG_OK) {
            return st;
        }
        if (e->u.assign.target != NULL &&
            e->u.assign.target->kind == LI_EXPR_IDENT) {
            dbg_set_slot(d, e->u.assign.target->u.ident.slot, v);
            *out = v;
            return DBG_OK;
        }
        d->failed = true;
        snprintf(d->error, sizeof(d->error), "unsupported assignment target");
        return DBG_ERROR;
    }
    default:
        d->failed = true;
        snprintf(d->error, sizeof(d->error), "unsupported expression");
        return DBG_ERROR;
    }
}

static dbg_status dbg_call(dbg_state *d, const li_expr *e, int64_t *out)
{
    if (e->u.call.fn_index < 0 ||
        (size_t)e->u.call.fn_index >= d->program->fn_count) {
        d->failed = true;
        snprintf(d->error, sizeof(d->error), "unknown callee");
        return DBG_ERROR;
    }
    const li_fn *fn = &d->program->fns[e->u.call.fn_index];
    if (e->u.call.arg_count != fn->param_count) {
        d->failed = true;
        snprintf(d->error, sizeof(d->error), "arity mismatch");
        return DBG_ERROR;
    }
    int64_t args[16];
    if (e->u.call.arg_count > 16) {
        d->failed = true;
        return DBG_ERROR;
    }
    for (size_t i = 0; i < e->u.call.arg_count; i++) {
        dbg_status st = dbg_expr(d, e->u.call.args[i], &args[i]);
        if (st != DBG_OK) {
            return st;
        }
    }
    if (d->depth >= DBG_MAX_FRAMES) {
        d->failed = true;
        snprintf(d->error, sizeof(d->error), "stack overflow");
        return DBG_ERROR;
    }
    dbg_frame *fr = &d->frames[d->depth++];
    memset(fr, 0, sizeof(*fr));
    fr->fn_index = e->u.call.fn_index;
    fr->line = (int)fn->line;
    fr->col = (int)fn->col;
    for (size_t i = 0; i < fn->param_count; i++) {
        int slot = fn->params[i].slot;
        if (slot >= 0 && slot < DBG_MAX_SLOTS) {
            fr->slots[slot] = args[i];
            fr->defined |= (uint64_t)1 << slot;
        }
    }
    dbg_status st = dbg_block(d, &fn->body);
    if (st == DBG_STOPPED) {
        return st;
    }
    d->depth--;
    if (st == DBG_ERROR) {
        return st;
    }
    if (st == DBG_RETURN) {
        *out = d->result;
    } else {
        *out = 0;
    }
    return DBG_OK;
}

static dbg_status dbg_stmt(dbg_state *d, const li_stmt *s)
{
    if (s == NULL) {
        return DBG_OK;
    }
    if (d->depth > 0) {
        d->frames[d->depth - 1].line = (int)s->line;
        d->frames[d->depth - 1].col = (int)s->col;
    }
    if (!dbg_tick(d, (int)s->line, (int)s->col)) {
        return d->failed ? DBG_ERROR : DBG_STOPPED;
    }
    switch (s->kind) {
    case LI_STMT_LET: {
        int64_t v = 0;
        dbg_status st = dbg_expr(d, s->u.let.init, &v);
        if (st != DBG_OK) {
            return st;
        }
        dbg_set_slot(d, s->u.let.slot, v);
        return DBG_OK;
    }
    case LI_STMT_RETURN: {
        int64_t v = 0;
        if (s->u.ret.value != NULL) {
            dbg_status st = dbg_expr(d, s->u.ret.value, &v);
            if (st != DBG_OK) {
                return st;
            }
        }
        d->result = v;
        return DBG_RETURN;
    }
    case LI_STMT_EXPR: {
        int64_t v = 0;
        return dbg_expr(d, s->u.expr.value, &v);
    }
    case LI_STMT_IF: {
        int64_t c = 0;
        dbg_status st = dbg_expr(d, s->u.if_stmt.cond, &c);
        if (st != DBG_OK) {
            return st;
        }
        if (c != 0) {
            return dbg_block(d, s->u.if_stmt.then_block);
        }
        return dbg_block(d, s->u.if_stmt.else_block);
    }
    case LI_STMT_WHILE: {
        for (;;) {
            int64_t c = 0;
            dbg_status st = dbg_expr(d, s->u.while_stmt.cond, &c);
            if (st != DBG_OK) {
                return st;
            }
            if (c == 0) {
                return DBG_OK;
            }
            st = dbg_block(d, s->u.while_stmt.body);
            if (st == DBG_BREAK) {
                return DBG_OK;
            }
            if (st == DBG_CONTINUE) {
                continue;
            }
            if (st != DBG_OK) {
                return st;
            }
        }
    }
    case LI_STMT_LOOP: {
        for (;;) {
            dbg_status st = dbg_block(d, s->u.loop_stmt.body);
            if (st == DBG_BREAK) {
                return DBG_OK;
            }
            if (st == DBG_CONTINUE || st == DBG_OK) {
                continue;
            }
            return st;
        }
    }
    case LI_STMT_BREAK:
        return DBG_BREAK;
    case LI_STMT_CONTINUE:
        return DBG_CONTINUE;
    case LI_STMT_UNSAFE:
        return dbg_block(d, s->u.unsafe_stmt.body);
    default:
        return DBG_OK;
    }
}

static dbg_status dbg_block(dbg_state *d, const li_block *b)
{
    if (b == NULL) {
        return DBG_OK;
    }
    for (size_t i = 0; i < b->stmt_count; i++) {
        dbg_status st = dbg_stmt(d, b->stmts[i]);
        if (st != DBG_OK) {
            return st;
        }
    }
    return DBG_OK;
}

/* 中文：从入口开始确定性重放，直到下一次暂停点或结束；返回是否暂停。 */
/* English: Deterministically replay from entry until the next stop or completion; returns whether stopped. */
static bool dbg_replay(dbg_state *d, int entry_fn)
{
    d->depth = 0;
    d->seq = 0;
    d->steps = 0;
    d->failed = false;
    d->error[0] = '\0';
    d->result = 0;
    if (entry_fn < 0 || (size_t)entry_fn >= d->program->fn_count) {
        d->failed = true;
        snprintf(d->error, sizeof(d->error), "no entry function");
        return false;
    }
    const li_fn *fn = &d->program->fns[entry_fn];
    dbg_frame *fr = &d->frames[d->depth++];
    memset(fr, 0, sizeof(*fr));
    fr->fn_index = entry_fn;
    fr->line = (int)fn->line;
    fr->col = (int)fn->col;
    dbg_status st = dbg_block(d, &fn->body);
    if (st == DBG_STOPPED) {
        d->last_seq = d->seq;
        d->last_depth = d->depth;
        return true;
    }
    return false;
}

typedef struct {
    int entry_fn;
    char path[512];
    dbg_state state;
    bool launched;
} dap_ctx;

static int g_out_seq = 1;

static void dap_send(const char *fmt, ...)
{
    char body[8192];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(body, sizeof(body), fmt, ap);
    va_end(ap);
    if (n < 0) {
        return;
    }
    if ((size_t)n >= sizeof(body)) {
        n = (int)sizeof(body) - 1;
    }
    (void)li_proto_write_message(stdout, body, (size_t)n);
}

static void dap_send_response(int req_seq, const char *command, bool ok,
                              const char *body_json)
{
    if (body_json != NULL) {
        dap_send("{\"seq\":%d,\"type\":\"response\",\"request_seq\":%d,"
                 "\"success\":%s,\"command\":\"%s\",\"body\":%s}",
                 g_out_seq++, req_seq, ok ? "true" : "false", command,
                 body_json);
    } else {
        dap_send("{\"seq\":%d,\"type\":\"response\",\"request_seq\":%d,"
                 "\"success\":%s,\"command\":\"%s\"}",
                 g_out_seq++, req_seq, ok ? "true" : "false", command);
    }
}

static void dap_send_stopped(dap_ctx *c)
{
    dap_send("{\"seq\":%d,\"type\":\"event\",\"event\":\"stopped\",\"body\":{"
             "\"reason\":\"%s\",\"threadId\":1,\"allThreadsStopped\":true,"
             "\"line\":%d,\"column\":%d}}",
             g_out_seq++, c->state.stop_reason, c->state.stop_line,
             c->state.stop_col);
}

static void dap_send_exit(dap_ctx *c, int code)
{
    (void)c;
    dap_send("{\"seq\":%d,\"type\":\"event\",\"event\":\"exited\",\"body\":{"
             "\"exitCode\":%d}}", g_out_seq++, code);
    dap_send("{\"seq\":%d,\"type\":\"event\",\"event\":\"terminated\","
             "\"body\":{}}", g_out_seq++);
}

static void dap_after_run(dap_ctx *c, bool stopped, int64_t value)
{
    if (c->state.failed) {
        dap_send("{\"seq\":%d,\"type\":\"event\",\"event\":\"output\",\"body\":{"
                 "\"category\":\"stderr\",\"output\":\"%s\\n\"}}",
                 g_out_seq++, c->state.error);
        dap_send_exit(c, 1);
    } else if (stopped) {
        dap_send_stopped(c);
    } else {
        int code = (int)(value & 0xFF);
        dap_send_exit(c, code);
    }
}

static int parse_int_field(const char *json, const char *key, int def)
{
    long v = def;
    if (li_json_get_int(json, key, &v)) {
        return (int)v;
    }
    return def;
}

int li_cmd_dap(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    dap_ctx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.entry_fn = -1;
    li_arena arena;
    li_arena sig_arena;
    li_parse_result parse;
    li_sema_result sema;
    memset(&arena, 0, sizeof(arena));
    memset(&sig_arena, 0, sizeof(sig_arena));
    memset(&parse, 0, sizeof(parse));
    memset(&sema, 0, sizeof(sema));
    char *src = NULL;
    bool have_program = false;

    for (;;) {
        size_t mlen = 0;
        char *msg = li_proto_read_message(stdin, &mlen);
        if (msg == NULL) {
            break;
        }
        char command[64] = "";
        li_json_get_string(msg, "command", command, sizeof(command));
        int req_seq = parse_int_field(msg, "seq", 0);
        if (strcmp(command, "initialize") == 0) {
            dap_send_response(req_seq, "initialize", true,
                              "{\"supportsConfigurationDoneRequest\":true,"
                              "\"supportsTerminateRequest\":true,"
                              "\"supportsStepBack\":false}");
            dap_send("{\"seq\":%d,\"type\":\"event\",\"event\":\"initialized\","
                     "\"body\":{}}", g_out_seq++);
        } else if (strcmp(command, "launch") == 0) {
            char path[512] = "";
            li_json_get_string(msg, "program", path, sizeof(path));
            if (path[0] == '\0') {
                dap_send_response(req_seq, "launch", false, NULL);
                free(msg);
                continue;
            }
            free(src);
            src = NULL;
            size_t slen = 0;
            if (!li_tool_read_file(path, &src, &slen)) {
                dap_send_response(req_seq, "launch", false, NULL);
                free(msg);
                continue;
            }
            if (!li_arena_init(&arena, 0) || !li_arena_init(&sig_arena, 0)) {
                dap_send_response(req_seq, "launch", false, NULL);
                free(msg);
                continue;
            }
            memset(&parse, 0, sizeof(parse));
            memset(&sema, 0, sizeof(sema));
            bool ok = false;
            li_lex_result lex;
            if (li_lex(src, slen, &lex)) {
                if (lex.diag_count == 0 &&
                    li_parse(src, lex.tokens, lex.token_count, &arena,
                             &parse) &&
                    parse.diag_count == 0) {
                    if (li_sema(&parse.program, &sema) &&
                        sema.diag_count == 0 && sema.entry_fn >= 0) {
                        ok = true;
                    }
                }
                li_lex_result_free(&lex);
            }
            if (!ok) {
                dap_send_response(req_seq, "launch", false, NULL);
                free(msg);
                continue;
            }
            ctx.entry_fn = sema.entry_fn;
            snprintf(ctx.path, sizeof(ctx.path), "%s", path);
            ctx.state.program = &parse.program;
            ctx.state.bp_count = 0;
            ctx.state.last_seq = 0;
            ctx.state.mode = 0;
            ctx.launched = true;
            have_program = true;
            dap_send_response(req_seq, "launch", true, NULL);
        } else if (strcmp(command, "setBreakpoints") == 0) {
            int count = 0;
            int lines[DBG_MAX_BPS];
            const char *p = msg;
            while ((p = strstr(p, "\"line\"")) != NULL && count < DBG_MAX_BPS) {
                const char *q = p + 6;
                while (*q == ' ' || *q == ':') {
                    q++;
                }
                int v = 0;
                while (*q >= '0' && *q <= '9') {
                    v = v * 10 + (*q - '0');
                    q++;
                }
                lines[count++] = v;
                p = q;
            }
            ctx.state.bp_count = count;
            for (int i = 0; i < count; i++) {
                ctx.state.bps[i] = lines[i];
            }
            char body[4096];
            size_t used = (size_t)snprintf(body, sizeof(body),
                                           "{\"breakpoints\":[");
            for (int i = 0; i < count && used + 64 < sizeof(body); i++) {
                used += (size_t)snprintf(body + used, sizeof(body) - used,
                                         "%s{\"verified\":true,\"line\":%d}",
                                         i == 0 ? "" : ",", lines[i]);
            }
            snprintf(body + used, sizeof(body) - used, "]}");
            dap_send_response(req_seq, "setBreakpoints", true, body);
        } else if (strcmp(command, "configurationDone") == 0) {
            dap_send_response(req_seq, "configurationDone", true,
                              "{}");
            if (have_program) {
                ctx.state.mode = 0;
                ctx.state.last_seq = 0;
                bool stopped = dbg_replay(&ctx.state, ctx.entry_fn);
                dap_after_run(&ctx, stopped, ctx.state.result);
            }
        } else if (strcmp(command, "threads") == 0) {
            dap_send_response(req_seq, "threads", true,
                              "{\"threads\":[{\"id\":1,\"name\":\"main\"}]}");
        } else if (strcmp(command, "stackTrace") == 0) {
            if (!have_program || ctx.state.depth <= 0) {
                dap_send_response(req_seq, "stackTrace", true,
                                  "{\"stackFrames\":[],\"totalFrames\":0}");
            } else {
                char body[8192];
                size_t used = (size_t)snprintf(body, sizeof(body),
                                               "{\"stackFrames\":[");
                int total = ctx.state.depth;
                for (int i = total - 1; i >= 0; i--) {
                    dbg_frame *fr = &ctx.state.frames[i];
                    const li_fn *fn = &parse.program.fns[fr->fn_index];
                    char nm[128];
                    size_t nlen = fn->len < 120 ? fn->len : 120;
                    memcpy(nm, fn->name, nlen);
                    nm[nlen] = '\0';
                    used += (size_t)snprintf(
                        body + used, sizeof(body) - used,
                        "%s{\"id\":%d,\"name\":\"%s\",\"line\":%d,"
                        "\"column\":%d,\"source\":{\"name\":\"%s\","
                        "\"path\":\"%s\"}}",
                        i == total - 1 ? "" : ",", i + 1, nm, fr->line,
                        fr->col, ctx.path, ctx.path);
                }
                snprintf(body + used, sizeof(body) - used,
                         "],\"totalFrames\":%d}", total);
                dap_send_response(req_seq, "stackTrace", true, body);
            }
        } else if (strcmp(command, "scopes") == 0) {
            int frame_id = parse_int_field(msg, "frameId", 1);
            char body[256];
            snprintf(body, sizeof(body),
                     "{\"scopes\":[{\"name\":\"Locals\",\"variablesReference\":"
                     "%d,\"expensive\":false}]}",
                     frame_id);
            dap_send_response(req_seq, "scopes", true, body);
        } else if (strcmp(command, "variables") == 0) {
            int ref = parse_int_field(msg, "variablesReference", 0);
            char body[4096];
            size_t used = (size_t)snprintf(body, sizeof(body),
                                           "{\"variables\":[");
            bool first = true;
            if (ref >= 1 && ref <= ctx.state.depth) {
                dbg_frame *fr = &ctx.state.frames[ref - 1];
                const li_fn *fn =
                    fr->fn_index >= 0 &&
                            (size_t)fr->fn_index < parse.program.fn_count
                        ? &parse.program.fns[fr->fn_index]
                        : NULL;
                int max_slot = fn != NULL ? fn->local_count : 0;
                dbg_local locals[128];
                int local_count = 0;
                if (fn != NULL) {
                    dbg_collect_lets(&fn->body, locals, &local_count, 128);
                }
                for (int s = 0; s < max_slot && s < DBG_MAX_SLOTS; s++) {
                    if ((fr->defined & ((uint64_t)1 << s)) == 0) {
                        continue;
                    }
                    const char *vname = NULL;
                    size_t vlen = 0;
                    if (fn != NULL) {
                        for (size_t j = 0; j < fn->param_count; j++) {
                            if (fn->params[j].slot == s) {
                                vname = fn->params[j].name;
                                vlen = fn->params[j].len;
                            }
                        }
                        if (vname == NULL) {
                            int best = -1;
                            for (int k = 0; k < local_count; k++) {
                                if (locals[k].slot == s &&
                                    locals[k].line <= fr->line) {
                                    best = k;
                                }
                            }
                            if (best >= 0) {
                                vname = locals[best].name;
                                vlen = locals[best].len;
                            } else {
                                for (int k = 0; k < local_count; k++) {
                                    if (locals[k].slot == s) {
                                        vname = locals[k].name;
                                        vlen = locals[k].len;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                    if (vname == NULL) {
                        continue;
                    }
                    used += (size_t)snprintf(
                        body + used, sizeof(body) - used,
                        "%s{\"name\":\"%.*s\",\"value\":\"%lld\","
                        "\"type\":\"i64\",\"variablesReference\":0}",
                        first ? "" : ",", (int)vlen, vname,
                        (long long)fr->slots[s]);
                    first = false;
                }
            }
            snprintf(body + used, sizeof(body) - used, "]}");
            dap_send_response(req_seq, "variables", true, body);
        } else if (strcmp(command, "continue") == 0 ||
                   strcmp(command, "next") == 0 ||
                   strcmp(command, "stepIn") == 0 ||
                   strcmp(command, "stepOut") == 0) {
            char body[128] = "{}";
            if (strcmp(command, "continue") == 0) {
                ctx.state.mode = 0;
                snprintf(body, sizeof(body),
                         "{\"allThreadsContinued\":true}");
            } else if (strcmp(command, "next") == 0) {
                ctx.state.mode = 1;
            } else if (strcmp(command, "stepIn") == 0) {
                ctx.state.mode = 2;
            } else {
                ctx.state.mode = 3;
            }
            dap_send_response(req_seq, command, true, body);
            if (have_program && ctx.state.depth > 0) {
                bool stopped = dbg_replay(&ctx.state, ctx.entry_fn);
                dap_after_run(&ctx, stopped, ctx.state.result);
            } else {
                dap_send_exit(&ctx, 0);
            }
        } else if (strcmp(command, "disconnect") == 0 ||
                   strcmp(command, "terminate") == 0) {
            dap_send_response(req_seq, command, true, "{}");
            free(msg);
            break;
        } else {
            dap_send_response(req_seq, command, true, "{}");
        }
        free(msg);
    }
    if (have_program) {
        li_arena_destroy(&arena);
        li_arena_destroy(&sig_arena);
        li_parse_result_free(&parse);
        li_sema_result_free(&sema);
    }
    free(src);
    return 0;
}
