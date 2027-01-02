/* 中文：li-language-server（LSP over stdio）：诊断、悬停与格式化。 */
/* English: li language server (LSP over stdio): diagnostics, hover, and formatting. */
#include "li/tools.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "li/base.h"
#include "li/cfg.h"
#include "li/ffi.h"
#include "li/lexer.h"
#include "li/parser.h"
#include "li/protocol.h"
#include "li/sema.h"
#include "li/targets.h"

typedef struct {
    char code[24];
    int line; /* 0-based */
    int col;
    int severity; /* 1 error, 2 warning */
    char message[200];
} lsp_diag;

typedef struct {
    lsp_diag *items;
    size_t count;
    size_t cap;
} diag_list;

static void dl_add(diag_list *d, const char *code, uint32_t line, uint32_t col,
                   int severity, const char *msg)
{
    if (d->count == d->cap) {
        size_t ncap = d->cap == 0 ? 8 : d->cap * 2;
        lsp_diag *grown = (lsp_diag *)realloc(d->items, ncap * sizeof(*grown));
        if (grown == NULL) {
            return;
        }
        d->items = grown;
        d->cap = ncap;
    }
    lsp_diag *it = &d->items[d->count++];
    memset(it, 0, sizeof(*it));
    snprintf(it->code, sizeof(it->code), "%s", code);
    it->line = line > 0 ? (int)(line - 1) : 0;
    it->col = col > 0 ? (int)(col - 1) : 0;
    it->severity = severity;
    snprintf(it->message, sizeof(it->message), "%s", msg);
}

/* 中文：对文档源码运行词法/语法/语义/FFI 校验并收集诊断。 */
/* English: Run lex/parse/sema/FFI validation on document text and collect diagnostics. */
static void compute_diags(const char *text, size_t len, diag_list *out)
{
    li_lex_result lex;
    if (!li_lex(text, len, &lex)) {
        return;
    }
    for (size_t i = 0; i < lex.diag_count; i++) {
        dl_add(out, lex.diags[i].code, lex.diags[i].line, lex.diags[i].col, 1,
               lex.diags[i].message);
    }
    li_arena arena;
    li_arena sig_arena;
    memset(&arena, 0, sizeof(arena));
    memset(&sig_arena, 0, sizeof(sig_arena));
    li_parse_result parse;
    memset(&parse, 0, sizeof(parse));
    bool have_parse = false;
    bool arena_ok = false;
    bool sig_ok = false;
    if (lex.diag_count == 0) {
        arena_ok = li_arena_init(&arena, 0);
        sig_ok = arena_ok && li_arena_init(&sig_arena, 0);
    }
    if (arena_ok && sig_ok) {
        if (li_parse(text, lex.tokens, lex.token_count, &arena, &parse)) {
            for (size_t i = 0; i < parse.diag_count; i++) {
                dl_add(out, parse.diags[i].code, parse.diags[i].line,
                       parse.diags[i].col, 1, parse.diags[i].message);
            }
            if (parse.diag_count == 0) {
                have_parse = true;
            }
        }
    }
    if (have_parse) {
        li_sema_result sema;
        memset(&sema, 0, sizeof(sema));
        if (li_sema(&parse.program, &sema)) {
            for (size_t i = 0; i < sema.diag_count; i++) {
                dl_add(out, sema.diags[i].code, sema.diags[i].line,
                       sema.diags[i].col, 1, sema.diags[i].message);
            }
            if (sema.diag_count == 0) {
                li_ffi_result fres;
                if (li_ffi_validate(&parse.program, li_target_default(),
                                    &fres)) {
                    for (size_t i = 0; i < fres.diag_count; i++) {
                        dl_add(out, fres.diags[i].code, fres.diags[i].line,
                               fres.diags[i].col, 1, fres.diags[i].message);
                    }
                    li_ffi_result_free(&fres);
                }
            }
        }
        li_sema_result_free(&sema);
    }
    if (arena_ok) {
        li_arena_destroy(&arena);
    }
    if (sig_ok) {
        li_arena_destroy(&sig_arena);
    }
    li_parse_result_free(&parse);
    li_lex_result_free(&lex);
}

static void type_name(const li_type *t, char *buf, size_t cap)
{
    if (t == NULL) {
        snprintf(buf, cap, "()");
        return;
    }
    switch (t->kind) {
    case LI_TK_UNIT: snprintf(buf, cap, "()"); break;
    case LI_TK_BOOL: snprintf(buf, cap, "bool"); break;
    case LI_TK_I32: snprintf(buf, cap, "i32"); break;
    case LI_TK_I64: snprintf(buf, cap, "i64"); break;
    case LI_TK_U32: snprintf(buf, cap, "u32"); break;
    case LI_TK_U64: snprintf(buf, cap, "u64"); break;
    case LI_TK_F32: snprintf(buf, cap, "f32"); break;
    case LI_TK_F64: snprintf(buf, cap, "f64"); break;
    case LI_TK_CHAR: snprintf(buf, cap, "char"); break;
    case LI_TK_STR: snprintf(buf, cap, "str"); break;
    default: snprintf(buf, cap, "?"); break;
    }
}

static void send_json(const char *json, size_t len)
{
    (void)li_proto_write_message(stdout, json, len);
}

static void buf_cat(li_buf *b, const char *s)
{
    (void)li_buf_append(b, s, strlen(s));
}

static void publish_diags(const char *uri, const diag_list *d)
{
    li_buf buf;
    li_buf_init(&buf);
    buf_cat(&buf, "{\"jsonrpc\":\"2.0\",\"method\":"
                  "\"textDocument/publishDiagnostics\",\"params\":{"
                  "\"uri\":\"");
    char esc[1024];
    li_json_escape(uri, strlen(uri), esc, sizeof(esc));
    buf_cat(&buf, esc);
    buf_cat(&buf, "\",\"diagnostics\":[");
    for (size_t i = 0; i < d->count; i++) {
        const lsp_diag *it = &d->items[i];
        char item[1024];
        char escmsg[768];
        li_json_escape(it->message, strlen(it->message), escmsg,
                       sizeof(escmsg));
        int n = snprintf(item, sizeof(item),
                         "%s{\"range\":{\"start\":{\"line\":%d,\"character\":%d},"
                         "\"end\":{\"line\":%d,\"character\":%d}},"
                         "\"severity\":%d,\"code\":\"%s\",\"source\":\"li\","
                         "\"message\":\"%s\"}",
                         i == 0 ? "" : ",", it->line, it->col, it->line,
                         it->col + 1, it->severity, it->code, escmsg);
        if (n > 0) {
            li_buf_append(&buf, item, (size_t)n);
        }
    }
    buf_cat(&buf, "]}}");
    send_json((const char *)buf.data, buf.len);
    li_buf_free(&buf);
}

int li_cmd_lsp(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    char *doc_text = NULL;
    size_t doc_len = 0;
    char doc_uri[512] = "";
    bool shutdown_seen = false;
    for (;;) {
        size_t mlen = 0;
        char *msg = li_proto_read_message(stdin, &mlen);
        if (msg == NULL) {
            break;
        }
        char method[128] = "";
        char id[64] = "";
        li_json_get_string(msg, "method", method, sizeof(method));
        bool has_id = li_json_get_id(msg, id, sizeof(id));
        if (strcmp(method, "initialize") == 0) {
            char resp[1024];
            snprintf(resp, sizeof(resp),
                     "{\"jsonrpc\":\"2.0\",\"id\":%s,\"result\":{\"capabilities\":{"
                     "\"textDocumentSync\":1,\"hoverProvider\":true,"
                     "\"documentFormattingProvider\":true},\"serverInfo\":{"
                     "\"name\":\"li-lsp\",\"version\":\"0.8.0\"}}}",
                     has_id ? id : "null");
            send_json(resp, strlen(resp));
        } else if (strcmp(method, "initialized") == 0) {
            /* 通知，无响应。 */
        } else if (strcmp(method, "shutdown") == 0) {
            shutdown_seen = true;
            char resp[128];
            snprintf(resp, sizeof(resp),
                     "{\"jsonrpc\":\"2.0\",\"id\":%s,\"result\":null}",
                     has_id ? id : "null");
            send_json(resp, strlen(resp));
        } else if (strcmp(method, "exit") == 0) {
            free(msg);
            free(doc_text);
            return shutdown_seen ? 0 : 1;
        } else if (strcmp(method, "textDocument/didOpen") == 0) {
            char uri[512];
            uri[0] = '\0';
            if (li_json_get_string(msg, "uri", uri, sizeof(uri))) {
                snprintf(doc_uri, sizeof(doc_uri), "%s", uri);
            }
            char *text = (char *)calloc(1, mlen + 1);
            if (text != NULL &&
                li_json_get_string(msg, "text", text, mlen + 1)) {
                free(doc_text);
                doc_text = text;
                doc_len = strlen(doc_text);
            } else {
                free(text);
            }
            diag_list dl;
            memset(&dl, 0, sizeof(dl));
            if (doc_text != NULL) {
                compute_diags(doc_text, doc_len, &dl);
            }
            publish_diags(doc_uri, &dl);
            free(dl.items);
        } else if (strcmp(method, "textDocument/didChange") == 0) {
            char *text = (char *)calloc(1, mlen + 1);
            if (text != NULL &&
                li_json_get_string(msg, "text", text, mlen + 1)) {
                free(doc_text);
                doc_text = text;
                doc_len = strlen(doc_text);
            } else {
                free(text);
            }
            diag_list dl;
            memset(&dl, 0, sizeof(dl));
            if (doc_text != NULL) {
                compute_diags(doc_text, doc_len, &dl);
            }
            publish_diags(doc_uri, &dl);
            free(dl.items);
        } else if (strcmp(method, "textDocument/hover") == 0) {
            long line = 0;
            (void)li_json_get_int(msg, "line", &line);
            char result[2048];
            result[0] = '\0';
            bool found = false;
            if (doc_text != NULL && doc_len > 0) {
                li_lex_result lex;
                if (li_lex(doc_text, doc_len, &lex)) {
                    li_arena arena;
                    li_arena sig_arena;
                    li_parse_result parse;
                    memset(&parse, 0, sizeof(parse));
                    if (lex.diag_count == 0 && li_arena_init(&arena, 0) &&
                        li_arena_init(&sig_arena, 0)) {
                        if (li_parse(doc_text, lex.tokens, lex.token_count,
                                     &arena, &parse) &&
                            parse.diag_count == 0) {
                            int best = -1;
                            for (size_t i = 0; i < parse.program.fn_count;
                                 i++) {
                                const li_fn *fn = &parse.program.fns[i];
                                if ((long)fn->line <= line + 1) {
                                    best = (int)i;
                                }
                            }
                            if (best >= 0) {
                                const li_fn *fn = &parse.program.fns[best];
                                char sig[1024];
                                size_t used = (size_t)snprintf(
                                    sig, sizeof(sig), "```li\n%s fn %.*s(",
                                    fn->is_public ? "pub" : "priv",
                                    (int)fn->len, fn->name);
                                for (size_t j = 0; j < fn->param_count &&
                                                   used + 32 < sizeof(sig);
                                     j++) {
                                    char pt[32];
                                    type_name(fn->params[j].type, pt,
                                              sizeof(pt));
                                    used += (size_t)snprintf(
                                        sig + used, sizeof(sig) - used,
                                        "%s%.*s: %s", j == 0 ? "" : ", ",
                                        (int)fn->params[j].len,
                                        fn->params[j].name, pt);
                                }
                                char rt[32];
                                type_name(fn->return_type, rt, sizeof(rt));
                                snprintf(sig + used, sizeof(sig) - used,
                                         ") -> %s\n```", rt);
                                char esc[1500];
                                li_json_escape(sig, strlen(sig), esc,
                                               sizeof(esc));
                                snprintf(result, sizeof(result),
                                         "{\"jsonrpc\":\"2.0\",\"id\":%s,"
                                         "\"result\":{\"contents\":{\"kind\":"
                                         "\"markdown\",\"value\":\"%s\"}}}",
                                         has_id ? id : "null", esc);
                                found = true;
                            }
                        }
                        li_arena_destroy(&arena);
                        li_arena_destroy(&sig_arena);
                        li_parse_result_free(&parse);
                    }
                    li_lex_result_free(&lex);
                }
            }
            if (!found) {
                snprintf(result, sizeof(result),
                         "{\"jsonrpc\":\"2.0\",\"id\":%s,\"result\":null}",
                         has_id ? id : "null");
            }
            send_json(result, strlen(result));
        } else if (strcmp(method, "textDocument/formatting") == 0) {
            char result[4096];
            if (doc_text == NULL) {
                snprintf(result, sizeof(result),
                         "{\"jsonrpc\":\"2.0\",\"id\":%s,\"result\":[]}",
                         has_id ? id : "null");
                send_json(result, strlen(result));
            } else {
                char *fmt_out = NULL;
                size_t fmt_len = 0;
                char err[192];
                if (li_fmt_source(doc_text, doc_len, &fmt_out, &fmt_len, err,
                                  sizeof(err))) {
                    int lines = 1;
                    for (size_t i = 0; i < doc_len; i++) {
                        if (doc_text[i] == '\n') {
                            lines++;
                        }
                    }
                    char *esc = (char *)malloc(fmt_len * 2 + 16);
                    if (esc != NULL) {
                        li_json_escape(fmt_out, fmt_len, esc, fmt_len * 2 + 8);
                        size_t need = strlen(esc) + 512;
                        char *full = (char *)malloc(need);
                        if (full != NULL) {
                            snprintf(full, need,
                                     "{\"jsonrpc\":\"2.0\",\"id\":%s,"
                                     "\"result\":[{\"range\":{\"start\":{"
                                     "\"line\":0,\"character\":0},\"end\":{"
                                     "\"line\":%d,\"character\":0}},"
                                     "\"newText\":\"%s\"}]}",
                                     has_id ? id : "null", lines, esc);
                            send_json(full, strlen(full));
                            free(full);
                        }
                        free(esc);
                    }
                    free(fmt_out);
                } else {
                    snprintf(result, sizeof(result),
                             "{\"jsonrpc\":\"2.0\",\"id\":%s,\"result\":[]}",
                             has_id ? id : "null");
                    send_json(result, strlen(result));
                }
            }
        } else if (has_id) {
            char resp[512];
            snprintf(resp, sizeof(resp),
                     "{\"jsonrpc\":\"2.0\",\"id\":%s,\"error\":{\"code\":-32601,"
                     "\"message\":\"method not found: %s\"}}",
                     id, method);
            send_json(resp, strlen(resp));
        }
        free(msg);
    }
    free(doc_text);
    return 0;
}
