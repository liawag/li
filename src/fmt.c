/* 中文：li 源码格式化器（词法驱动的确定性排版，保留注释，幂等）。 */
/* English: li source formatter (token-driven deterministic layout, comment-preserving, idempotent). */
#include "li/tools.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "li/base.h"
#include "li/lexer.h"

static bool is_word_kind(uint8_t kind)
{
    return kind == LI_TT_IDENT || kind == LI_TT_KEYWORD ||
           kind == LI_TT_INTEGER || kind == LI_TT_FLOAT ||
           kind == LI_TT_CHAR || kind == LI_TT_STRING ||
           kind == LI_TT_BYTE_CHAR || kind == LI_TT_BYTE_STRING ||
           kind == LI_TT_C_STRING;
}

static bool is_control_kw(uint8_t kw)
{
    return kw == LI_KW_IF || kw == LI_KW_WHILE || kw == LI_KW_MATCH ||
           kw == LI_KW_FOR || kw == LI_KW_RETURN;
}

static void emit_indent(li_buf *out, int indent)
{
    for (int i = 0; i < indent; i++) {
        (void)li_buf_append(out, "    ", 4);
    }
}

static void emit_comment(li_buf *out, const char *text, size_t len, int indent,
                         bool *at_line_start)
{
    /* 去掉注释尾部空白，保留内部文本。 */
    while (len > 0 && (text[len - 1] == ' ' || text[len - 1] == '\t' ||
                       text[len - 1] == '\r')) {
        len--;
    }
    if (len == 0) {
        return;
    }
    if (!*at_line_start) {
        (void)li_buf_append_byte(out, '\n');
    }
    emit_indent(out, indent);
    (void)li_buf_append(out, text, len);
    (void)li_buf_append_byte(out, '\n');
    *at_line_start = true;
}

/* 中文：扫描 token 间隙中的注释并按当前缩进输出。 */
/* English: Scan comments in the gap between tokens and emit them at the current indentation. */
static void emit_gap_comments(li_buf *out, const char *src, size_t start,
                              size_t end, int indent, bool *at_line_start)
{
    size_t i = start;
    while (i < end) {
        if (src[i] == '/' && i + 1 < end && src[i + 1] == '/') {
            size_t j = i;
            while (j < end && src[j] != '\n') {
                j++;
            }
            emit_comment(out, src + i, j - i, indent, at_line_start);
            i = j;
        } else if (src[i] == '/' && i + 1 < end && src[i + 1] == '*') {
            size_t j = i + 2;
            while (j + 1 < end && !(src[j] == '*' && src[j + 1] == '/')) {
                j++;
            }
            size_t stop = (j + 1 < end) ? j + 2 : end;
            emit_comment(out, src + i, stop - i, indent, at_line_start);
            i = stop;
        } else {
            i++;
        }
    }
}

bool li_fmt_source(const char *src, size_t len, char **out, size_t *out_len,
                   char *err, size_t err_cap)
{
    li_lex_result lex;
    if (!li_lex(src, len, &lex)) {
        snprintf(err, err_cap, "out of memory");
        return false;
    }
    if (lex.diag_count > 0) {
        snprintf(err, err_cap, "%s: %s", lex.diags[0].code,
                 lex.diags[0].message);
        li_lex_result_free(&lex);
        return false;
    }
    li_buf buf;
    li_buf_init(&buf);
    int indent = 0;
    int paren = 0;
    int bracket = 0;
    bool at_line_start = true;
    bool pending_space = false;
    size_t prev_end = 0;
    uint8_t prev_kind = LI_TT_EOF;
    uint8_t prev_kw = 0;
    /* 中文：判断前一个记号是否处于操作数位置（用于一元运算符）。 */
    /* English: Whether the previous token ends an operand (for unary operator detection). */
    bool prev_operand = false;
    bool in_attr = false;
    int attr_paren = 0;

    for (size_t i = 0; i < lex.token_count; i++) {
        const li_token *t = &lex.tokens[i];
        if (t->kind == LI_TT_EOF) {
            break;
        }
        if (t->offset > prev_end) {
            emit_gap_comments(&buf, src, prev_end, t->offset, indent,
                              &at_line_start);
        }
        const char *text = src + t->offset;
        size_t tlen = t->len;
        const li_token *next =
            (i + 1 < lex.token_count) ? &lex.tokens[i + 1] : NULL;
        bool newline_before = false;
        bool newline_after = false;
        bool space_before = pending_space;
        bool space_after = false;
        int tok_w = 1;

        if (t->kind == LI_TT_RBRACE) {
            newline_before = !at_line_start;
            if (indent > 0) {
                indent--;
            }
            space_before = false;
        } else if (t->kind == LI_TT_LBRACE) {
            space_before = !at_line_start && prev_kind != LI_TT_LPAREN &&
                           prev_kind != LI_TT_LBRACKET &&
                           prev_kind != LI_TT_LBRACE;
            indent++;
            newline_after = true;
        } else if (t->kind == LI_TT_SEMI) {
            space_before = false;
            if (paren == 0 && bracket == 0) {
                newline_after = true;
            } else {
                space_after = true;
            }
        } else if (t->kind == LI_TT_COMMA) {
            space_before = false;
            space_after = true;
        } else if (t->kind == LI_TT_COLON) {
            space_before = false;
            space_after = true;
        } else if (t->kind == LI_TT_COLONCOLON || t->kind == LI_TT_DOT) {
            space_before = false;
        } else if (t->kind == LI_TT_LPAREN) {
            if (prev_kind == LI_TT_KEYWORD && is_control_kw(prev_kw)) {
                space_before = true;
            } else {
                space_before = false;
            }
            paren++;
            if (in_attr) {
                attr_paren++;
            }
            prev_operand = true;
        } else if (t->kind == LI_TT_RPAREN) {
            space_before = false;
            if (paren > 0) {
                paren--;
            }
            if (in_attr && attr_paren > 0) {
                attr_paren--;
                if (attr_paren == 0) {
                    in_attr = false;
                    newline_after = true;
                }
            }
            prev_operand = true;
        } else if (t->kind == LI_TT_LBRACKET) {
            space_before = false;
            bracket++;
            prev_operand = true;
        } else if (t->kind == LI_TT_RBRACKET) {
            space_before = false;
            if (bracket > 0) {
                bracket--;
            }
            prev_operand = true;
        } else if (t->kind == LI_TT_AT) {
            space_before = !at_line_start && prev_kind != LI_TT_SEMI &&
                           prev_kind != LI_TT_LBRACE;
            space_after = false;
            tok_w = 1;
            in_attr = true;
            attr_paren = 0;
        } else if (t->kind == LI_TT_IDENT && prev_kind == LI_TT_AT) {
            space_before = false;
            space_after = false;
            tok_w = 2;
        } else if (t->kind == LI_TT_IDENT &&
                   (prev_kind == LI_TT_IDENT || prev_kind == LI_TT_KEYWORD ||
                    prev_kind == LI_TT_INTEGER || prev_kind == LI_TT_FLOAT)) {
            space_before = true;
        } else if (is_word_kind(t->kind)) {
            if (prev_kind == LI_TT_AT || prev_kind == LI_TT_DOT ||
                prev_kind == LI_TT_COLONCOLON) {
                space_before = false;
            } else if (prev_kind == LI_TT_IDENT ||
                       prev_kind == LI_TT_KEYWORD ||
                       prev_kind == LI_TT_INTEGER ||
                       prev_kind == LI_TT_FLOAT ||
                       prev_kind == LI_TT_CHAR ||
                       prev_kind == LI_TT_STRING ||
                       prev_kind == LI_TT_RPAREN ||
                       prev_kind == LI_TT_RBRACKET) {
                space_before = true;
            } else {
                space_before = pending_space;
            }
            prev_operand = true;
        } else if (t->kind == LI_TT_ARROW || t->kind == LI_TT_FATARROW ||
                   t->kind == LI_TT_EQ || t->kind == LI_TT_EQEQ ||
                   t->kind == LI_TT_NE || t->kind == LI_TT_LE ||
                   t->kind == LI_TT_GE || t->kind == LI_TT_LT ||
                   t->kind == LI_TT_GT || t->kind == LI_TT_AMPAMP ||
                   t->kind == LI_TT_PIPEPIPE || t->kind == LI_TT_SHL ||
                   t->kind == LI_TT_SHR || t->kind == LI_TT_PLUS ||
                   t->kind == LI_TT_STAR || t->kind == LI_TT_SLASH ||
                   t->kind == LI_TT_PERCENT || t->kind == LI_TT_CARET ||
                   t->kind == LI_TT_PIPEEQ || t->kind == LI_TT_AMPEQ ||
                   t->kind == LI_TT_PLUSEQ || t->kind == LI_TT_MINUSEQ ||
                   t->kind == LI_TT_STAREQ || t->kind == LI_TT_SLASHEQ ||
                   t->kind == LI_TT_PERCENTEQ) {
            bool unary = !prev_operand &&
                         (t->kind == LI_TT_PLUS || t->kind == LI_TT_STAR ||
                          t->kind == LI_TT_AMP || t->kind == LI_TT_MINUS);
            if (unary) {
                space_before = prev_kind == LI_TT_KEYWORD;
                space_after = false;
                prev_operand = false;
            } else {
                space_before = true;
                space_after = true;
                prev_operand = false;
            }
        } else if (t->kind == LI_TT_MINUS) {
            bool unary = !prev_operand;
            space_before = unary ? (prev_kind == LI_TT_KEYWORD)
                                 : true;
            space_after = !unary;
            prev_operand = unary ? false : false;
        } else if (t->kind == LI_TT_BANG) {
            space_before = prev_kind == LI_TT_KEYWORD ||
                           prev_kind == LI_TT_RPAREN;
            space_after = false;
            prev_operand = false;
        } else if (t->kind == LI_TT_AMP) {
            bool unary = !prev_operand;
            space_before = unary ? false : true;
            space_after = !unary;
            prev_operand = false;
        } else {
            if (is_word_kind(prev_kind)) {
                space_before = true;
            }
            space_after = true;
            prev_operand = false;
        }

        if (newline_before) {
            if (!at_line_start) {
                (void)li_buf_append_byte(&buf, '\n');
            }
            at_line_start = true;
            pending_space = false;
            space_before = false;
        }
        if (at_line_start) {
            emit_indent(&buf, indent);
            at_line_start = false;
        } else if (space_before) {
            (void)li_buf_append_byte(&buf, ' ');
        }
        (void)li_buf_append(&buf, text, tlen);
        prev_end = t->offset + t->len;
        (void)tok_w;

        if (t->kind == LI_TT_RBRACE) {
            if (next != NULL && next->kind == LI_TT_KEYWORD &&
                next->kw == LI_KW_ELSE) {
                (void)li_buf_append_byte(&buf, ' ');
                pending_space = false;
                at_line_start = false;
            } else {
                newline_after = true;
            }
        }
        if (t->kind == LI_TT_KEYWORD && t->kw == LI_KW_ELSE) {
            space_after = true;
        }
        if (in_attr && attr_paren == 0 && t->kind == LI_TT_IDENT &&
            next != NULL && next->kind != LI_TT_LPAREN) {
            /* 无括号属性（如 @abort_on_unwind）结束后换行。 */
            in_attr = false;
            newline_after = true;
        }
        if (t->kind == LI_TT_LPAREN) {
            space_after = false;
        }
        if (newline_after) {
            (void)li_buf_append_byte(&buf, '\n');
            at_line_start = true;
            pending_space = false;
        } else {
            pending_space = space_after;
        }
        prev_kind = t->kind;
        prev_kw = (t->kind == LI_TT_KEYWORD) ? t->kw : 0;
    }
    if (prev_end < len) {
        emit_gap_comments(&buf, src, prev_end, len, indent, &at_line_start);
    }
    if (!at_line_start && buf.len > 0) {
        (void)li_buf_append_byte(&buf, '\n');
    }
    if (buf.oom) {
        li_buf_free(&buf);
        snprintf(err, err_cap, "out of memory");
        li_lex_result_free(&lex);
        return false;
    }
    *out = (char *)buf.data;
    if (*out == NULL) {
        *out = (char *)malloc(1);
        if (*out == NULL) {
            li_lex_result_free(&lex);
            snprintf(err, err_cap, "out of memory");
            return false;
        }
        (*out)[0] = '\0';
    }
    *out_len = buf.len;
    li_lex_result_free(&lex);
    return true;
}

int li_cmd_fmt(int argc, char **argv)
{
    bool check = false;
    bool write = false;
    const char *path = NULL;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--check") == 0) {
            check = true;
        } else if (strcmp(argv[i], "--write") == 0 || strcmp(argv[i], "-w") == 0) {
            write = true;
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "li-fmt: unknown option %s\n", argv[i]);
            return 2;
        } else {
            path = argv[i];
        }
    }
    if (path == NULL) {
        fprintf(stderr, "用法 / Usage: li fmt [--check] [--write] <file.li>\n");
        return 2;
    }
    char *src = NULL;
    size_t len = 0;
    if (!li_tool_read_file(path, &src, &len)) {
        fprintf(stderr, "%s: cannot read file\n", path);
        return 2;
    }
    char *out = NULL;
    size_t out_len = 0;
    char err[192];
    if (!li_fmt_source(src, len, &out, &out_len, err, sizeof(err))) {
        fprintf(stderr, "%s: format failed: %s\n", path, err);
        free(src);
        return 1;
    }
    bool same = out_len == len && memcmp(out, src, len) == 0;
    int status = 0;
    if (check) {
        if (!same) {
            fprintf(stderr, "%s: would be reformatted\n", path);
            status = 1;
        }
    } else if (write) {
        if (!li_tool_write_file(path, out, out_len)) {
            fprintf(stderr, "%s: cannot write file\n", path);
            status = 2;
        }
    } else if (!same) {
        (void)fwrite(out, 1, out_len, stdout);
    } else {
        (void)fwrite(out, 1, out_len, stdout);
    }
    free(out);
    free(src);
    return status;
}
