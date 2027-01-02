/* 中文：li 词法分析器实现。 */
/* English: Implementation of the li lexer. */
#include "li/lexer.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const unsigned char *src;
    size_t len;
    size_t pos;
    uint32_t line;
    uint32_t col;
    bool script_mode;
    bool macro_mode;
    li_lex_result *out;
} lexer;

typedef enum {
    STR_KIND_STR = 0,
    STR_KIND_BYTE,
    STR_KIND_C
} str_kind;

typedef struct {
    str_kind kind;
    bool raw;
    size_t hashes;
    size_t prefix_len;
} str_prefix;

#define KW_ENTRY(text, id) { text, sizeof(text) - 1, id }

typedef struct {
    const char *text;
    size_t len;
    li_kw kw;
} kw_entry;

/* 中文：英文与中文关键字拼写表；两个拼写映射到同一关键字 ID。 */
/* English: English and Chinese keyword spelling table; both spellings map to one keyword ID. */
static const kw_entry KEYWORDS[] = {
    KW_ENTRY("as", LI_KW_AS), KW_ENTRY("为", LI_KW_AS),
    KW_ENTRY("async", LI_KW_ASYNC), KW_ENTRY("异步", LI_KW_ASYNC),
    KW_ENTRY("await", LI_KW_AWAIT), KW_ENTRY("等待", LI_KW_AWAIT),
    KW_ENTRY("break", LI_KW_BREAK), KW_ENTRY("跳出", LI_KW_BREAK),
    KW_ENTRY("catch", LI_KW_CATCH), KW_ENTRY("捕获", LI_KW_CATCH),
    KW_ENTRY("const", LI_KW_CONST), KW_ENTRY("常量", LI_KW_CONST),
    KW_ENTRY("continue", LI_KW_CONTINUE), KW_ENTRY("继续", LI_KW_CONTINUE),
    KW_ENTRY("crate", LI_KW_CRATE), KW_ENTRY("本包", LI_KW_CRATE),
    KW_ENTRY("dyn", LI_KW_DYN), KW_ENTRY("动态", LI_KW_DYN),
    KW_ENTRY("else", LI_KW_ELSE), KW_ENTRY("否则", LI_KW_ELSE),
    KW_ENTRY("enum", LI_KW_ENUM), KW_ENTRY("枚举", LI_KW_ENUM),
    KW_ENTRY("exception", LI_KW_EXCEPTION), KW_ENTRY("异常", LI_KW_EXCEPTION),
    KW_ENTRY("extern", LI_KW_EXTERN), KW_ENTRY("外部", LI_KW_EXTERN),
    KW_ENTRY("false", LI_KW_FALSE), KW_ENTRY("假", LI_KW_FALSE),
    KW_ENTRY("fn", LI_KW_FN), KW_ENTRY("函", LI_KW_FN),
    KW_ENTRY("for", LI_KW_FOR), KW_ENTRY("对", LI_KW_FOR),
    KW_ENTRY("if", LI_KW_IF), KW_ENTRY("若", LI_KW_IF),
    KW_ENTRY("impl", LI_KW_IMPL), KW_ENTRY("实现", LI_KW_IMPL),
    KW_ENTRY("in", LI_KW_IN), KW_ENTRY("于", LI_KW_IN),
    KW_ENTRY("let", LI_KW_LET), KW_ENTRY("令", LI_KW_LET),
    KW_ENTRY("loop", LI_KW_LOOP), KW_ENTRY("循环", LI_KW_LOOP),
    KW_ENTRY("macro", LI_KW_MACRO), KW_ENTRY("宏", LI_KW_MACRO),
    KW_ENTRY("match", LI_KW_MATCH), KW_ENTRY("匹配", LI_KW_MATCH),
    KW_ENTRY("mod", LI_KW_MOD), KW_ENTRY("模块", LI_KW_MOD),
    KW_ENTRY("move", LI_KW_MOVE), KW_ENTRY("移动", LI_KW_MOVE),
    KW_ENTRY("mut", LI_KW_MUT), KW_ENTRY("可变", LI_KW_MUT),
    KW_ENTRY("null", LI_KW_NULL), KW_ENTRY("空", LI_KW_NULL),
    KW_ENTRY("pkg", LI_KW_PKG), KW_ENTRY("包内", LI_KW_PKG),
    KW_ENTRY("priv", LI_KW_PRIV), KW_ENTRY("私有", LI_KW_PRIV),
    KW_ENTRY("pub", LI_KW_PUB), KW_ENTRY("公开", LI_KW_PUB),
    KW_ENTRY("ref", LI_KW_REF), KW_ENTRY("引用", LI_KW_REF),
    KW_ENTRY("return", LI_KW_RETURN), KW_ENTRY("返回", LI_KW_RETURN),
    KW_ENTRY("self", LI_KW_SELF), KW_ENTRY("自身", LI_KW_SELF),
    KW_ENTRY("Self", LI_KW_SELF_TYPE), KW_ENTRY("本类型", LI_KW_SELF_TYPE),
    KW_ENTRY("static", LI_KW_STATIC), KW_ENTRY("静态", LI_KW_STATIC),
    KW_ENTRY("struct", LI_KW_STRUCT), KW_ENTRY("结构", LI_KW_STRUCT),
    KW_ENTRY("super", LI_KW_SUPER), KW_ENTRY("父模块", LI_KW_SUPER),
    KW_ENTRY("throw", LI_KW_THROW), KW_ENTRY("抛出", LI_KW_THROW),
    KW_ENTRY("throws", LI_KW_THROWS), KW_ENTRY("可抛", LI_KW_THROWS),
    KW_ENTRY("trait", LI_KW_TRAIT), KW_ENTRY("特征", LI_KW_TRAIT),
    KW_ENTRY("true", LI_KW_TRUE), KW_ENTRY("真", LI_KW_TRUE),
    KW_ENTRY("try", LI_KW_TRY), KW_ENTRY("尝试", LI_KW_TRY),
    KW_ENTRY("type", LI_KW_TYPE), KW_ENTRY("类型", LI_KW_TYPE),
    KW_ENTRY("union", LI_KW_UNION), KW_ENTRY("联合", LI_KW_UNION),
    KW_ENTRY("unsafe", LI_KW_UNSAFE), KW_ENTRY("不安全", LI_KW_UNSAFE),
    KW_ENTRY("use", LI_KW_USE), KW_ENTRY("导入", LI_KW_USE),
    KW_ENTRY("where", LI_KW_WHERE), KW_ENTRY("其中", LI_KW_WHERE),
    KW_ENTRY("while", LI_KW_WHILE), KW_ENTRY("当", LI_KW_WHILE),
};

static const char *const KEYWORD_NAMES[] = {
    "as", "async", "await", "break", "catch", "const", "continue", "crate",
    "dyn", "else", "enum", "exception", "extern", "false", "fn", "for",
    "if", "impl", "in", "let", "loop", "macro", "match", "mod", "move",
    "mut", "null", "pkg", "priv", "pub", "ref", "return", "self", "Self",
    "static", "struct", "super", "throw", "throws", "trait", "true", "try",
    "type", "union", "unsafe", "use", "where", "while"
};

typedef struct {
    const char *text;
    size_t len;
    li_tok_kind kind;
} punct_entry;

/* 中文：按最长匹配排序的标点/运算符表。 */
/* English: Punctuation/operator table ordered for maximal munch. */
static const punct_entry PUNCT[] = {
    { "<<%", 3, LI_TT_SHLPCT }, { ">>%", 3, LI_TT_SHRPCT },
    { "<<=", 3, LI_TT_SHLEQ }, { ">>=", 3, LI_TT_SHREQ },
    { "..=", 3, LI_TT_DOTDOTEQ }, { "...", 3, LI_TT_DOTDOTDOT },
    { "::", 2, LI_TT_COLONCOLON }, { "->", 2, LI_TT_ARROW },
    { "=>", 2, LI_TT_FATARROW }, { "..", 2, LI_TT_DOTDOT },
    { "&&", 2, LI_TT_AMPAMP }, { "||", 2, LI_TT_PIPEPIPE },
    { "==", 2, LI_TT_EQEQ }, { "!=", 2, LI_TT_NE },
    { "<=", 2, LI_TT_LE }, { ">=", 2, LI_TT_GE },
    { "<<", 2, LI_TT_SHL }, { ">>", 2, LI_TT_SHR },
    { "+=", 2, LI_TT_PLUSEQ }, { "-=", 2, LI_TT_MINUSEQ },
    { "*=", 2, LI_TT_STAREQ }, { "/=", 2, LI_TT_SLASHEQ },
    { "%=", 2, LI_TT_PERCENTEQ }, { "&=", 2, LI_TT_AMPEQ },
    { "|=", 2, LI_TT_PIPEEQ }, { "^=", 2, LI_TT_CARETEQ },
    { "+?", 2, LI_TT_PLUSQ }, { "-?", 2, LI_TT_MINUSQ },
    { "*?", 2, LI_TT_STARQ }, { "+%", 2, LI_TT_PLUSPCT },
    { "-%", 2, LI_TT_MINUSPCT }, { "*%", 2, LI_TT_STARPCT },
    { "+|", 2, LI_TT_PLUSPIPE }, { "-|", 2, LI_TT_MINUSPIPE },
    { "*|", 2, LI_TT_STARPIPE },
    { "(", 1, LI_TT_LPAREN }, { ")", 1, LI_TT_RPAREN },
    { "[", 1, LI_TT_LBRACKET }, { "]", 1, LI_TT_RBRACKET },
    { "{", 1, LI_TT_LBRACE }, { "}", 1, LI_TT_RBRACE },
    { ",", 1, LI_TT_COMMA }, { ";", 1, LI_TT_SEMI },
    { ":", 1, LI_TT_COLON }, { ".", 1, LI_TT_DOT },
    { "@", 1, LI_TT_AT }, { "?", 1, LI_TT_QUESTION },
    { "$", 1, LI_TT_DOLLAR }, { "+", 1, LI_TT_PLUS },
    { "-", 1, LI_TT_MINUS }, { "*", 1, LI_TT_STAR },
    { "/", 1, LI_TT_SLASH }, { "%", 1, LI_TT_PERCENT },
    { "&", 1, LI_TT_AMP }, { "|", 1, LI_TT_PIPE },
    { "^", 1, LI_TT_CARET }, { "!", 1, LI_TT_BANG },
    { "<", 1, LI_TT_LT }, { ">", 1, LI_TT_GT },
    { "=", 1, LI_TT_EQ },
};

static const char *const TOKEN_KIND_NAMES[LI_TT_COUNT] = {
    [LI_TT_EOF] = "EOF",
    [LI_TT_IDENT] = "IDENT",
    [LI_TT_KEYWORD] = "KEYWORD",
    [LI_TT_INTEGER] = "INTEGER",
    [LI_TT_FLOAT] = "FLOAT",
    [LI_TT_CHAR] = "CHAR",
    [LI_TT_BYTE_CHAR] = "BYTE_CHAR",
    [LI_TT_STRING] = "STRING",
    [LI_TT_BYTE_STRING] = "BYTE_STRING",
    [LI_TT_C_STRING] = "C_STRING",
    [LI_TT_LIFETIME] = "LIFETIME",
    [LI_TT_LPAREN] = "(", [LI_TT_RPAREN] = ")",
    [LI_TT_LBRACKET] = "[", [LI_TT_RBRACKET] = "]",
    [LI_TT_LBRACE] = "{", [LI_TT_RBRACE] = "}",
    [LI_TT_COMMA] = ",", [LI_TT_SEMI] = ";",
    [LI_TT_COLON] = ":", [LI_TT_COLONCOLON] = "::",
    [LI_TT_ARROW] = "->", [LI_TT_FATARROW] = "=>",
    [LI_TT_DOT] = ".", [LI_TT_DOTDOT] = "..",
    [LI_TT_DOTDOTEQ] = "..=", [LI_TT_DOTDOTDOT] = "...",
    [LI_TT_AT] = "@", [LI_TT_QUESTION] = "?", [LI_TT_DOLLAR] = "$",
    [LI_TT_PLUS] = "+", [LI_TT_MINUS] = "-", [LI_TT_STAR] = "*",
    [LI_TT_SLASH] = "/", [LI_TT_PERCENT] = "%",
    [LI_TT_AMP] = "&", [LI_TT_AMPAMP] = "&&",
    [LI_TT_PIPE] = "|", [LI_TT_PIPEPIPE] = "||",
    [LI_TT_CARET] = "^", [LI_TT_BANG] = "!",
    [LI_TT_SHL] = "<<", [LI_TT_SHR] = ">>",
    [LI_TT_EQEQ] = "==", [LI_TT_NE] = "!=",
    [LI_TT_LT] = "<", [LI_TT_LE] = "<=",
    [LI_TT_GT] = ">", [LI_TT_GE] = ">=", [LI_TT_EQ] = "=",
    [LI_TT_PLUSEQ] = "+=", [LI_TT_MINUSEQ] = "-=",
    [LI_TT_STAREQ] = "*=", [LI_TT_SLASHEQ] = "/=",
    [LI_TT_PERCENTEQ] = "%=", [LI_TT_AMPEQ] = "&=",
    [LI_TT_PIPEEQ] = "|=", [LI_TT_CARETEQ] = "^=",
    [LI_TT_SHLEQ] = "<<=", [LI_TT_SHREQ] = ">>=",
    [LI_TT_PLUSQ] = "+?", [LI_TT_MINUSQ] = "-?",
    [LI_TT_STARQ] = "*?", [LI_TT_PLUSPCT] = "+%",
    [LI_TT_MINUSPCT] = "-%", [LI_TT_STARPCT] = "*%",
    [LI_TT_PLUSPIPE] = "+|", [LI_TT_MINUSPIPE] = "-|",
    [LI_TT_STARPIPE] = "*|", [LI_TT_SHLPCT] = "<<%",
    [LI_TT_SHRPCT] = ">>%",
};

/* 中文：向结果集追加诊断；格式化失败时截断消息。 */
/* English: Append a diagnostic to the result; truncate the message if formatting fails. */
static void lex_diag(lexer *lx, const char *code, size_t offset, uint32_t line,
                     uint32_t col, const char *fmt, ...)
{
    li_lex_result *out = lx->out;
    if (out->diag_count == out->diag_cap) {
        size_t new_cap = out->diag_cap == 0 ? 8 : out->diag_cap * 2;
        if (new_cap < out->diag_cap ||
            new_cap > SIZE_MAX / sizeof(li_lex_diag)) {
            out->oom = true;
            return;
        }
        li_lex_diag *grown = (li_lex_diag *)realloc(
            out->diags, new_cap * sizeof(li_lex_diag));
        if (grown == NULL) {
            out->oom = true;
            return;
        }
        out->diags = grown;
        out->diag_cap = new_cap;
    }
    li_lex_diag *diag = &out->diags[out->diag_count++];
    memset(diag, 0, sizeof(*diag));
    snprintf(diag->code, sizeof(diag->code), "%s", code);
    diag->offset = offset;
    diag->line = line;
    diag->col = col;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(diag->message, sizeof(diag->message), fmt, ap);
    va_end(ap);
}

static bool lex_push_token(lexer *lx, li_tok_kind kind, li_kw kw,
                           size_t offset, size_t len, uint32_t line,
                           uint32_t col)
{
    li_lex_result *out = lx->out;
    if (out->token_count == out->token_cap) {
        size_t new_cap = out->token_cap == 0 ? 32 : out->token_cap * 2;
        if (new_cap < out->token_cap ||
            new_cap > SIZE_MAX / sizeof(li_token)) {
            out->oom = true;
            return false;
        }
        li_token *grown = (li_token *)realloc(
            out->tokens, new_cap * sizeof(li_token));
        if (grown == NULL) {
            out->oom = true;
            return false;
        }
        out->tokens = grown;
        out->token_cap = new_cap;
    }
    li_token *tok = &out->tokens[out->token_count++];
    tok->kind = (uint8_t)kind;
    tok->kw = (uint8_t)kw;
    tok->offset = (uint32_t)offset;
    tok->len = (uint32_t)len;
    tok->line = line;
    tok->col = col > 0xFFFFu ? 0xFFFFu : (uint16_t)col;
    return true;
}

/* 中文：解码 pos 处的 UTF-8 标量；非法序列返回 0。 */
/* English: Decode the UTF-8 scalar at pos; return 0 on an invalid sequence. */
static size_t decode_utf8(const unsigned char *src, size_t len, size_t pos,
                          uint32_t *cp_out)
{
    if (pos >= len) {
        return 0;
    }
    unsigned char b0 = src[pos];
    if (b0 < 0x80) {
        *cp_out = b0;
        return 1;
    }
    if (b0 >= 0xC2 && b0 <= 0xDF) {
        if (pos + 1 >= len || (src[pos + 1] & 0xC0) != 0x80) {
            return 0;
        }
        *cp_out = ((uint32_t)(b0 & 0x1F) << 6) | (uint32_t)(src[pos + 1] & 0x3F);
        return 2;
    }
    if (b0 >= 0xE0 && b0 <= 0xEF) {
        if (pos + 2 >= len) {
            return 0;
        }
        unsigned char b1 = src[pos + 1];
        unsigned char b2 = src[pos + 2];
        if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80) {
            return 0;
        }
        if (b0 == 0xE0 && b1 < 0xA0) {
            return 0;
        }
        if (b0 == 0xED && b1 > 0x9F) {
            return 0;
        }
        *cp_out = ((uint32_t)(b0 & 0x0F) << 12) |
                  ((uint32_t)(b1 & 0x3F) << 6) | (uint32_t)(b2 & 0x3F);
        return 3;
    }
    if (b0 >= 0xF0 && b0 <= 0xF4) {
        if (pos + 3 >= len) {
            return 0;
        }
        unsigned char b1 = src[pos + 1];
        unsigned char b2 = src[pos + 2];
        unsigned char b3 = src[pos + 3];
        if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80 ||
            (b3 & 0xC0) != 0x80) {
            return 0;
        }
        if (b0 == 0xF0 && b1 < 0x90) {
            return 0;
        }
        if (b0 == 0xF4 && b1 > 0x8F) {
            return 0;
        }
        *cp_out = ((uint32_t)(b0 & 0x07) << 18) |
                  ((uint32_t)(b1 & 0x3F) << 12) |
                  ((uint32_t)(b2 & 0x3F) << 6) | (uint32_t)(b3 & 0x3F);
        return 4;
    }
    return 0;
}

static bool is_ascii_digit(unsigned char c)
{
    return c >= '0' && c <= '9';
}

static bool is_ascii_alpha(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static bool is_ascii_ident_start(unsigned char c)
{
    return is_ascii_alpha(c) || c == '_';
}

static bool is_ascii_ident_continue(unsigned char c)
{
    return is_ascii_ident_start(c) || is_ascii_digit(c);
}

#include "unicode_xid.inc"

/* 中文：在升序 Unicode 区间表中查找码点。 */
/* English: Look up a code point in a sorted Unicode range table. */
static bool in_range_table(const uint32_t table[][2], size_t count,
                           uint32_t cp)
{
    size_t lo = 0;
    size_t hi = count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (cp < table[mid][0]) {
            hi = mid;
        } else if (cp > table[mid][1]) {
            lo = mid + 1;
        } else {
            return true;
        }
    }
    return false;
}

static bool is_nonascii_xid_start(uint32_t cp)
{
    return in_range_table(XID_START_RANGES,
                          sizeof(XID_START_RANGES) / sizeof(XID_START_RANGES[0]),
                          cp);
}

static bool is_nonascii_xid_continue(uint32_t cp)
{
    return in_range_table(XID_CONTINUE_RANGES,
                          sizeof(XID_CONTINUE_RANGES) /
                              sizeof(XID_CONTINUE_RANGES[0]),
                          cp);
}

static bool is_ident_start_at(const lexer *lx, size_t pos, size_t *width,
                              uint32_t *cp_out)
{
    if (pos >= lx->len) {
        return false;
    }
    unsigned char c = lx->src[pos];
    if (is_ascii_ident_start(c)) {
        if (width != NULL) {
            *width = 1;
        }
        if (cp_out != NULL) {
            *cp_out = c;
        }
        return true;
    }
    if (c >= 0x80) {
        uint32_t cp = 0;
        size_t n = decode_utf8(lx->src, lx->len, pos, &cp);
        if (n != 0 && is_nonascii_xid_start(cp)) {
            if (width != NULL) {
                *width = n;
            }
            if (cp_out != NULL) {
                *cp_out = cp;
            }
            return true;
        }
    }
    return false;
}

static bool is_ident_continue_at(const lexer *lx, size_t pos, size_t *width)
{
    if (pos >= lx->len) {
        return false;
    }
    unsigned char c = lx->src[pos];
    if (is_ascii_ident_continue(c)) {
        if (width != NULL) {
            *width = 1;
        }
        return true;
    }
    if (c >= 0x80) {
        uint32_t cp = 0;
        size_t n = decode_utf8(lx->src, lx->len, pos, &cp);
        if (n != 0 && is_nonascii_xid_continue(cp)) {
            if (width != NULL) {
                *width = n;
            }
            return true;
        }
    }
    return false;
}

/* 中文：推进一个换行（LF、CRLF 或单独 CR），更新行号与列号。 */
/* English: Advance over one newline (LF, CRLF, or lone CR), updating line and column. */
static void advance_newline(lexer *lx)
{
    if (lx->src[lx->pos] == '\r') {
        lx->pos++;
        if (lx->pos < lx->len && lx->src[lx->pos] == '\n') {
            lx->pos++;
        }
    } else {
        lx->pos++;
    }
    lx->line++;
    lx->col = 1;
}

/* 中文：推进一个 Unicode 标量；非法 UTF-8 报告错误并前进一个字节。 */
/* English: Advance one Unicode scalar; invalid UTF-8 reports an error and advances one byte. */
static void advance_cp(lexer *lx)
{
    uint32_t cp = 0;
    size_t n = decode_utf8(lx->src, lx->len, lx->pos, &cp);
    if (n == 0) {
        lex_diag(lx, "LI-LEX-0001", lx->pos, lx->line, lx->col,
                 "invalid UTF-8 sequence");
        lx->pos++;
        lx->col++;
        return;
    }
    lx->pos += n;
    lx->col++;
}

static size_t skip_line_comment(lexer *lx)
{
    /* 中文：跳过注释正文直到换行之前。 / English: Skip comment body up to, not including, newline. */
    while (lx->pos < lx->len && lx->src[lx->pos] != '\n' &&
           lx->src[lx->pos] != '\r') {
        if (lx->src[lx->pos] < 0x80) {
            lx->pos++;
            lx->col++;
        } else {
            advance_cp(lx);
        }
    }
    return lx->pos;
}

static void skip_block_comment(lexer *lx)
{
    size_t start = lx->pos;
    uint32_t start_line = lx->line;
    uint32_t start_col = lx->col;
    lx->pos += 2;
    lx->col += 2;
    int depth = 1;
    while (lx->pos < lx->len) {
        if (lx->pos + 1 < lx->len && lx->src[lx->pos] == '/' &&
            lx->src[lx->pos + 1] == '*') {
            depth++;
            lx->pos += 2;
            lx->col += 2;
        } else if (lx->pos + 1 < lx->len && lx->src[lx->pos] == '*' &&
                   lx->src[lx->pos + 1] == '/') {
            depth--;
            lx->pos += 2;
            lx->col += 2;
            if (depth == 0) {
                return;
            }
        } else if (lx->src[lx->pos] == '\n' || lx->src[lx->pos] == '\r') {
            advance_newline(lx);
        } else {
            advance_cp(lx);
        }
    }
    lex_diag(lx, "LI-LEX-0003", start, start_line, start_col,
             "unterminated block comment");
}

static void skip_trivia(lexer *lx)
{
    for (;;) {
        if (lx->pos >= lx->len) {
            return;
        }
        unsigned char c = lx->src[lx->pos];
        if (c == ' ' || c == '\t') {
            lx->pos++;
            lx->col++;
            continue;
        }
        if (c == '\n' || c == '\r') {
            advance_newline(lx);
            continue;
        }
        if (c == '/' && lx->pos + 1 < lx->len &&
            lx->src[lx->pos + 1] == '/') {
            skip_line_comment(lx);
            continue;
        }
        if (c == '/' && lx->pos + 1 < lx->len &&
            lx->src[lx->pos + 1] == '*') {
            skip_block_comment(lx);
            continue;
        }
        if (c == '#' && lx->pos + 1 < lx->len &&
            lx->src[lx->pos + 1] == '!' && lx->out->token_count == 0 &&
            lx->line == 1 && lx->script_mode) {
            lx->pos += 2;
            lx->col += 2;
            skip_line_comment(lx);
            continue;
        }
        return;
    }
}

/* 中文：匹配字符串前缀；不是字符串字面量时返回 false。 */
/* English: Match a string prefix; returns false when this is not a string literal. */
static bool detect_string_prefix(const lexer *lx, str_prefix *pref)
{
    size_t p = lx->pos;
    if (p >= lx->len) {
        return false;
    }
    unsigned char c = lx->src[p];
    pref->raw = false;
    pref->hashes = 0;
    pref->prefix_len = 0;

    if (c == '"') {
        pref->kind = STR_KIND_STR;
        pref->prefix_len = 1;
        return true;
    }
    if (c == 'r') {
        size_t q = p + 1;
        size_t hashes = 0;
        while (q < lx->len && lx->src[q] == '#') {
            hashes++;
            q++;
        }
        if (q < lx->len && lx->src[q] == '"') {
            pref->kind = STR_KIND_STR;
            pref->raw = true;
            pref->hashes = hashes;
            pref->prefix_len = q - p + 1;
            return true;
        }
        return false;
    }
    if (c == 'b' || c == 'c') {
        str_kind kind = c == 'b' ? STR_KIND_BYTE : STR_KIND_C;
        if (p + 1 < lx->len && lx->src[p + 1] == '"') {
            pref->kind = kind;
            pref->prefix_len = 2;
            return true;
        }
        if (p + 1 < lx->len && lx->src[p + 1] == 'r') {
            size_t q = p + 2;
            size_t hashes = 0;
            while (q < lx->len && lx->src[q] == '#') {
                hashes++;
                q++;
            }
            if (q < lx->len && lx->src[q] == '"') {
                pref->kind = kind;
                pref->raw = true;
                pref->hashes = hashes;
                pref->prefix_len = q - p + 1;
                return true;
            }
        }
        return false;
    }
    return false;
}

static bool is_hex_digit(unsigned char c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
           (c >= 'A' && c <= 'F');
}

static unsigned hex_value(unsigned char c)
{
    if (c >= '0' && c <= '9') {
        return (unsigned)(c - '0');
    }
    if (c >= 'a' && c <= 'f') {
        return (unsigned)(c - 'a' + 10);
    }
    return (unsigned)(c - 'A' + 10);
}

/* 中文：扫描普通字符串或原始字符串，并在成功后压入记号。 */
/* English: Scan an ordinary or raw string and push a token on success. */
static void scan_string(lexer *lx, const str_prefix *pref)
{
    size_t start = lx->pos;
    uint32_t start_line = lx->line;
    uint32_t start_col = lx->col;
    lx->pos += pref->prefix_len;
    lx->col += pref->prefix_len;
    if (pref->raw && pref->hashes > 255) {
        lex_diag(lx, "LI-LEX-0004", start, start_line, start_col,
                 "raw string delimiter exceeds 255 '#' characters");
    }

    li_tok_kind kind = pref->kind == STR_KIND_STR ? LI_TT_STRING :
                       (pref->kind == STR_KIND_BYTE ? LI_TT_BYTE_STRING
                                                    : LI_TT_C_STRING);

    if (pref->raw) {
        for (;;) {
            if (lx->pos >= lx->len) {
                lex_diag(lx, "LI-LEX-0004", start, start_line, start_col,
                         "unterminated raw string literal");
                (void)lex_push_token(lx, kind, LI_KW_AS, start,
                                     lx->pos - start, start_line, start_col);
                return;
            }
            if (lx->src[lx->pos] == '"') {
                size_t q = lx->pos + 1;
                size_t seen = 0;
                while (seen < pref->hashes && q < lx->len &&
                       lx->src[q] == '#') {
                    seen++;
                    q++;
                }
                if (seen == pref->hashes) {
                    while (lx->pos < q) {
                        lx->pos++;
                        lx->col++;
                    }
                    (void)lex_push_token(lx, kind, LI_KW_AS, start,
                                         q - start, start_line, start_col);
                    return;
                }
            }
            if (lx->src[lx->pos] == '\n' || lx->src[lx->pos] == '\r') {
                advance_newline(lx);
            } else {
                advance_cp(lx);
            }
        }
    }

    while (lx->pos < lx->len) {
        unsigned char c = lx->src[lx->pos];
        if (c == '"') {
            lx->pos++;
            lx->col++;
            (void)lex_push_token(lx, kind, LI_KW_AS, start,
                                 lx->pos - start, start_line, start_col);
            return;
        }
        if (c == '\\') {
            lx->pos++;
            lx->col++;
            if (lx->pos >= lx->len) {
                break;
            }
            unsigned char esc = lx->src[lx->pos];
            if (esc == '\n' || esc == '\r') {
                advance_newline(lx);
                while (lx->pos < lx->len) {
                    unsigned char w = lx->src[lx->pos];
                    if (w == ' ' || w == '\t') {
                        lx->pos++;
                        lx->col++;
                    } else if (w == '\n' || w == '\r') {
                        advance_newline(lx);
                    } else {
                        break;
                    }
                }
                continue;
            }
            if (esc == 'n' || esc == 'r' || esc == 't' || esc == '\\' ||
                esc == '\'' || esc == '"' || esc == '0') {
                if (esc == '0' && pref->kind == STR_KIND_C) {
                    lex_diag(lx, "LI-LEX-0007", lx->pos - 1, lx->line,
                             lx->col - 1, "NUL is not allowed in a C string");
                }
                lx->pos++;
                lx->col++;
                continue;
            }
            if (esc == 'x') {
                size_t esc_pos = lx->pos - 1;
                uint32_t esc_line = lx->line;
                uint32_t esc_col = lx->col - 1;
                lx->pos++;
                lx->col++;
                if (lx->pos + 1 >= lx->len ||
                    !is_hex_digit(lx->src[lx->pos]) ||
                    !is_hex_digit(lx->src[lx->pos + 1])) {
                    lex_diag(lx, "LI-LEX-0007", esc_pos, esc_line, esc_col,
                             "\\x escape needs two hex digits");
                    while (lx->pos < lx->len &&
                           is_hex_digit(lx->src[lx->pos])) {
                        lx->pos++;
                        lx->col++;
                    }
                    continue;
                }
                unsigned value = (hex_value(lx->src[lx->pos]) << 4) |
                                 hex_value(lx->src[lx->pos + 1]);
                if (pref->kind == STR_KIND_STR && value > 0x7F) {
                    lex_diag(lx, "LI-LEX-0007", esc_pos, esc_line, esc_col,
                             "non-ASCII \\x escape in str literal");
                }
                if (pref->kind == STR_KIND_C && value == 0) {
                    lex_diag(lx, "LI-LEX-0007", esc_pos, esc_line, esc_col,
                             "NUL is not allowed in a C string");
                }
                lx->pos += 2;
                lx->col += 2;
                continue;
            }
            if (esc == 'u') {
                size_t esc_pos = lx->pos - 1;
                uint32_t esc_line = lx->line;
                uint32_t esc_col = lx->col - 1;
                lx->pos++;
                lx->col++;
                if (pref->kind == STR_KIND_BYTE) {
                    lex_diag(lx, "LI-LEX-0007", esc_pos, esc_line, esc_col,
                             "\\u escape is not allowed in a byte string");
                }
                if (lx->pos >= lx->len || lx->src[lx->pos] != '{') {
                    lex_diag(lx, "LI-LEX-0007", esc_pos, esc_line, esc_col,
                             "\\u escape needs {HEX}");
                    continue;
                }
                lx->pos++;
                lx->col++;
                unsigned value = 0;
                int digits = 0;
                while (lx->pos < lx->len && is_hex_digit(lx->src[lx->pos]) &&
                       digits < 7) {
                    value = (value << 4) | hex_value(lx->src[lx->pos]);
                    digits++;
                    lx->pos++;
                    lx->col++;
                }
                bool bad = digits < 1 || digits > 6 ||
                           lx->pos >= lx->len || lx->src[lx->pos] != '}' ||
                           value > 0x10FFFF ||
                           (value >= 0xD800 && value <= 0xDFFF);
                if (lx->pos < lx->len && lx->src[lx->pos] == '}') {
                    lx->pos++;
                    lx->col++;
                } else {
                    bad = true;
                }
                if (bad) {
                    lex_diag(lx, "LI-LEX-0007", esc_pos, esc_line, esc_col,
                             "invalid \\u{...} escape");
                } else if (pref->kind == STR_KIND_C && value == 0) {
                    lex_diag(lx, "LI-LEX-0007", esc_pos, esc_line, esc_col,
                             "NUL is not allowed in a C string");
                }
                continue;
            }
            {
                size_t esc_pos = lx->pos - 1;
                uint32_t esc_line = lx->line;
                uint32_t esc_col = lx->col - 1;
                lex_diag(lx, "LI-LEX-0007", esc_pos, esc_line, esc_col,
                         "unknown escape sequence");
                advance_cp(lx);
            }
            continue;
        }
        if (c == '\n' || c == '\r') {
            advance_newline(lx);
            continue;
        }
        if (c == 0 && pref->kind == STR_KIND_C) {
            lex_diag(lx, "LI-LEX-0007", lx->pos, lx->line, lx->col,
                     "NUL is not allowed in a C string");
            lx->pos++;
            lx->col++;
            continue;
        }
        advance_cp(lx);
    }

    lex_diag(lx, "LI-LEX-0004", start, start_line, start_col,
             "unterminated string literal");
    (void)lex_push_token(lx, kind, LI_KW_AS, start, lx->pos - start,
                         start_line, start_col);
}

/* 中文：解析字符转义，返回 Unicode 标量；byte 模式只允许单字节转义。 */
/* English: Parse a character escape and return a scalar; byte mode allows single-byte escapes only. */
static bool parse_char_escape(lexer *lx, bool byte_mode, uint32_t *out,
                              size_t *after_pos)
{
    size_t p = lx->pos;
    if (p >= lx->len) {
        return false;
    }
    unsigned char esc = lx->src[p];
    size_t start_esc = p - 1;
    uint32_t line = lx->line;
    uint32_t col = lx->col - 1;
    p++;
    switch (esc) {
    case 'n': *out = '\n'; *after_pos = p; return true;
    case 'r': *out = '\r'; *after_pos = p; return true;
    case 't': *out = '\t'; *after_pos = p; return true;
    case '\\': *out = '\\'; *after_pos = p; return true;
    case '\'': *out = '\''; *after_pos = p; return true;
    case '"': *out = '"'; *after_pos = p; return true;
    case '0': *out = 0; *after_pos = p; return true;
    case 'x': {
        if (p + 1 >= lx->len || !is_hex_digit(lx->src[p]) ||
            !is_hex_digit(lx->src[p + 1])) {
            lex_diag(lx, "LI-LEX-0007", start_esc, line, col,
                     "\\x escape needs two hex digits");
            return false;
        }
        unsigned value = (hex_value(lx->src[p]) << 4) |
                         hex_value(lx->src[p + 1]);
        if (!byte_mode && value > 0x7F) {
            lex_diag(lx, "LI-LEX-0007", start_esc, line, col,
                     "non-ASCII \\x escape in char literal");
            return false;
        }
        *out = value;
        *after_pos = p + 2;
        return true;
    }
    case 'u': {
        if (byte_mode) {
            lex_diag(lx, "LI-LEX-0007", start_esc, line, col,
                     "\\u escape is not allowed in a byte literal");
            return false;
        }
        if (p >= lx->len || lx->src[p] != '{') {
            lex_diag(lx, "LI-LEX-0007", start_esc, line, col,
                     "\\u escape needs {HEX}");
            return false;
        }
        p++;
        unsigned value = 0;
        int digits = 0;
        while (p < lx->len && is_hex_digit(lx->src[p]) && digits < 7) {
            value = (value << 4) | hex_value(lx->src[p]);
            digits++;
            p++;
        }
        bool bad = digits < 1 || digits > 6 || p >= lx->len ||
                   lx->src[p] != '}' || value > 0x10FFFF ||
                   (value >= 0xD800 && value <= 0xDFFF);
        if (p < lx->len && lx->src[p] == '}') {
            p++;
        } else {
            bad = true;
        }
        if (bad) {
            lex_diag(lx, "LI-LEX-0007", start_esc, line, col,
                     "invalid \\u{...} escape");
            return false;
        }
        *out = value;
        *after_pos = p;
        return true;
    }
    default:
        lex_diag(lx, "LI-LEX-0007", start_esc, line, col,
                 "unknown escape sequence");
        return false;
    }
}

static void scan_char_literal(lexer *lx, bool byte_mode)
{
    size_t start = lx->pos;
    uint32_t start_line = lx->line;
    uint32_t start_col = lx->col;
    if (byte_mode) {
        lx->pos += 2;
        lx->col += 2;
    } else {
        lx->pos += 1;
        lx->col += 1;
    }

    if (lx->pos >= lx->len) {
        lex_diag(lx, "LI-LEX-0004", start, start_line, start_col,
                 "unterminated character literal");
        (void)lex_push_token(lx, byte_mode ? LI_TT_BYTE_CHAR : LI_TT_CHAR,
                             LI_KW_AS, start, lx->pos - start, start_line,
                             start_col);
        return;
    }
    if (lx->src[lx->pos] == '\'') {
        lex_diag(lx, "LI-LEX-0006", start, start_line, start_col,
                 "empty character literal");
        lx->pos++;
        lx->col++;
        (void)lex_push_token(lx, byte_mode ? LI_TT_BYTE_CHAR : LI_TT_CHAR,
                             LI_KW_AS, start, lx->pos - start, start_line,
                             start_col);
        return;
    }

    size_t after = lx->pos;
    uint32_t cp = 0;
    bool ok = true;
    if (lx->src[after] == '\\') {
        lx->pos = after + 1;
        lx->col++;
        size_t p = 0;
        if (!parse_char_escape(lx, byte_mode, &cp, &p)) {
            ok = false;
            after = lx->pos;
            while (after < lx->len && lx->src[after] != '\'' &&
                   lx->src[after] != '\n' && lx->src[after] != '\r') {
                after++;
            }
        } else {
            after = p;
        }
    } else if (byte_mode) {
        unsigned char b = lx->src[after];
        if (b >= 0x80) {
            lex_diag(lx, "LI-LEX-0006", start, start_line, start_col,
                     "byte character literal must be ASCII");
            ok = false;
        } else {
            cp = b;
        }
        after++;
    } else {
        size_t n = decode_utf8(lx->src, lx->len, after, &cp);
        if (n == 0) {
            lex_diag(lx, "LI-LEX-0001", after, lx->line, lx->col,
                     "invalid UTF-8 sequence");
            ok = false;
            after++;
        } else {
            after += n;
        }
    }

    if (!ok) {
        while (after < lx->len && lx->src[after] != '\'' &&
               lx->src[after] != '\n' && lx->src[after] != '\r') {
            after++;
        }
    }
    bool closed = after < lx->len && lx->src[after] == '\'';
    if (!closed) {
        lex_diag(lx, "LI-LEX-0006", start, start_line, start_col,
                 "character literal must contain exactly one scalar");
        while (after < lx->len && lx->src[after] != '\'' &&
               lx->src[after] != '\n' && lx->src[after] != '\r') {
            after++;
        }
    }
    if (after < lx->len && lx->src[after] == '\'') {
        after++;
        lx->pos = after;
        lx->col = start_col + (uint32_t)(after - start);
        (void)lex_push_token(lx, byte_mode ? LI_TT_BYTE_CHAR : LI_TT_CHAR,
                             LI_KW_AS, start, after - start, start_line,
                             start_col);
    } else {
        lx->pos = after;
        lx->col += 1;
        (void)lex_push_token(lx, byte_mode ? LI_TT_BYTE_CHAR : LI_TT_CHAR,
                             LI_KW_AS, start, after - start, start_line,
                             start_col);
    }
}

/* 中文：扫描撇号开头记号，区分字符字面量、生命周期与越界字符。 */
/* English: Scan an apostrophe-initiated token, distinguishing char literals, lifetimes, and bad chars. */
static void scan_quote(lexer *lx)
{
    size_t start = lx->pos;
    uint32_t start_line = lx->line;
    uint32_t start_col = lx->col;
    size_t p = start + 1;
    if (p < lx->len && lx->src[p] == '\'') {
        lex_diag(lx, "LI-LEX-0006", start, start_line, start_col,
                 "empty character literal");
        lx->pos = p + 1;
        lx->col += 2;
        (void)lex_push_token(lx, LI_TT_CHAR, LI_KW_AS, start, 2,
                             start_line, start_col);
        return;
    }
    if (p < lx->len && lx->src[p] == '\\') {
        scan_char_literal(lx, false);
        return;
    }
    uint32_t cp = 0;
    size_t n = decode_utf8(lx->src, lx->len, p, &cp);
    if (n != 0 && is_ident_start_at(lx, p, NULL, NULL)) {
        /* 中文：先按标识符向后看；若紧跟单引号则是字符字面量。 */
        /* English: Look ahead as an identifier; if immediately followed by a quote it is a char literal. */
        size_t q = p;
        size_t w = 0;
        while (is_ident_continue_at(lx, q, &w)) {
            q += w;
        }
        if (q < lx->len && lx->src[q] == '\'') {
            scan_char_literal(lx, false);
            return;
        }
        lx->pos = q;
        lx->col = start_col + (uint32_t)(q - start);
        (void)lex_push_token(lx, LI_TT_LIFETIME, LI_KW_AS, start,
                             q - start, start_line, start_col);
        return;
    }
    scan_char_literal(lx, false);
}

/* 中文：检查数字串中的下划线是否只出现在数字之间。 */
/* English: Check that underscores in a digit run occur only between digits. */
static bool digit_run_valid(const unsigned char *s, size_t n, int base)
{
    if (n == 0 || s[0] == '_' || s[n - 1] == '_') {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        unsigned char c = s[i];
        if (c == '_') {
            if (i == 0 || i + 1 >= n) {
                return false;
            }
            unsigned char prev = s[i - 1];
            unsigned char next = s[i + 1];
            bool prev_ok = base == 16 ? is_hex_digit(prev) : is_ascii_digit(prev);
            bool next_ok = base == 16 ? is_hex_digit(next) : is_ascii_digit(next);
            if (!prev_ok || !next_ok) {
                return false;
            }
            continue;
        }
        if (base == 16 ? !is_hex_digit(c) : !is_ascii_digit(c)) {
            return false;
        }
    }
    return true;
}

static bool valid_int_suffix(const unsigned char *s, size_t n)
{
    static const char *const suffixes[] = {
        "i8", "i16", "i32", "i64", "i128", "isize",
        "u8", "u16", "u32", "u64", "u128", "usize"
    };
    for (size_t i = 0; i < sizeof(suffixes) / sizeof(suffixes[0]); i++) {
        size_t len = strlen(suffixes[i]);
        if (n == len && memcmp(s, suffixes[i], n) == 0) {
            return true;
        }
    }
    return false;
}

static bool valid_float_suffix(const unsigned char *s, size_t n)
{
    static const char *const suffixes[] = { "f16", "f32", "f64", "f128" };
    for (size_t i = 0; i < sizeof(suffixes) / sizeof(suffixes[0]); i++) {
        size_t len = strlen(suffixes[i]);
        if (n == len && memcmp(s, suffixes[i], n) == 0) {
            return true;
        }
    }
    return false;
}

static void scan_number(lexer *lx)
{
    size_t start = lx->pos;
    uint32_t start_line = lx->line;
    uint32_t start_col = lx->col;
    bool is_float = false;
    bool malformed = false;
    int base = 10;

    if (lx->src[lx->pos] == '0' && lx->pos + 1 < lx->len &&
        (lx->src[lx->pos + 1] == 'x' || lx->src[lx->pos + 1] == 'X' ||
         lx->src[lx->pos + 1] == 'o' || lx->src[lx->pos + 1] == 'O' ||
         lx->src[lx->pos + 1] == 'b' || lx->src[lx->pos + 1] == 'B')) {
        unsigned char prefix = lx->src[lx->pos + 1];
        base = (prefix == 'x' || prefix == 'X') ? 16 :
               (prefix == 'o' || prefix == 'O') ? 8 : 2;
        lx->pos += 2;
        lx->col += 2;
        size_t digits_start = lx->pos;
        while (lx->pos < lx->len) {
            unsigned char c = lx->src[lx->pos];
            bool digit = base == 16 ? is_hex_digit(c)
                                    : (base == 8 ? (c >= '0' && c <= '7')
                                                 : (c == '0' || c == '1'));
            if (!digit && c != '_') {
                break;
            }
            lx->pos++;
            lx->col++;
        }
        if (!digit_run_valid(lx->src + digits_start, lx->pos - digits_start,
                             base)) {
            malformed = true;
        }
    } else {
        size_t digits_start = lx->pos;
        if (lx->src[lx->pos] == '0' && lx->pos + 1 < lx->len &&
            (is_ascii_digit(lx->src[lx->pos + 1]) ||
             lx->src[lx->pos + 1] == '_')) {
            malformed = true;
        }
        while (lx->pos < lx->len &&
               (is_ascii_digit(lx->src[lx->pos]) ||
                lx->src[lx->pos] == '_')) {
            lx->pos++;
            lx->col++;
        }
        if (!digit_run_valid(lx->src + digits_start, lx->pos - digits_start,
                             10)) {
            malformed = true;
        }
        if (lx->pos + 1 < lx->len && lx->src[lx->pos] == '.' &&
            is_ascii_digit(lx->src[lx->pos + 1])) {
            is_float = true;
            lx->pos++;
            lx->col++;
            size_t frac_start = lx->pos;
            while (lx->pos < lx->len &&
                   (is_ascii_digit(lx->src[lx->pos]) ||
                    lx->src[lx->pos] == '_')) {
                lx->pos++;
                lx->col++;
            }
            if (!digit_run_valid(lx->src + frac_start, lx->pos - frac_start,
                                 10)) {
                malformed = true;
            }
        }
        if (lx->pos < lx->len &&
            (lx->src[lx->pos] == 'e' || lx->src[lx->pos] == 'E')) {
            is_float = true;
            lx->pos++;
            lx->col++;
            if (lx->pos < lx->len && (lx->src[lx->pos] == '+' ||
                                      lx->src[lx->pos] == '-')) {
                lx->pos++;
                lx->col++;
            }
            size_t exp_start = lx->pos;
            while (lx->pos < lx->len &&
                   (is_ascii_digit(lx->src[lx->pos]) ||
                    lx->src[lx->pos] == '_')) {
                lx->pos++;
                lx->col++;
            }
            if (lx->pos == exp_start ||
                !digit_run_valid(lx->src + exp_start, lx->pos - exp_start,
                                 10)) {
                malformed = true;
            }
        }
    }

    size_t suffix_start = lx->pos;
    while (lx->pos < lx->len &&
           (is_ascii_ident_continue(lx->src[lx->pos]))) {
        lx->pos++;
        lx->col++;
    }
    size_t suffix_len = lx->pos - suffix_start;
    if (suffix_len != 0) {
        const unsigned char *suffix = lx->src + suffix_start;
        bool ok = is_float ? valid_float_suffix(suffix, suffix_len)
                           : valid_int_suffix(suffix, suffix_len);
        if (!ok) {
            malformed = true;
        }
    }
    if (malformed) {
        lex_diag(lx, "LI-LEX-0005", start, start_line, start_col,
                 "malformed numeric literal");
    }
    (void)lex_push_token(lx, is_float ? LI_TT_FLOAT : LI_TT_INTEGER,
                         LI_KW_AS, start, lx->pos - start, start_line,
                         start_col);
}

static void scan_ident(lexer *lx)
{
    size_t start = lx->pos;
    uint32_t start_line = lx->line;
    uint32_t start_col = lx->col;
    bool raw = false;

    if (lx->src[lx->pos] == 'r' && lx->pos + 1 < lx->len &&
        lx->src[lx->pos + 1] == '#') {
        size_t w = 0;
        if (is_ident_start_at(lx, lx->pos + 2, &w, NULL)) {
            raw = true;
            lx->pos += 2;
            lx->col += 2;
            if (lx->src[lx->pos] == '_') {
                size_t q = lx->pos + 1;
                size_t cw = 0;
                if (!is_ident_continue_at(lx, q, &cw)) {
                    lex_diag(lx, "LI-LEX-0002", start, start_line, start_col,
                             "r#_ is not a valid raw identifier");
                }
            }
        }
    }
    if (!is_ident_start_at(lx, lx->pos, NULL, NULL)) {
        lex_diag(lx, "LI-LEX-0002", lx->pos, lx->line, lx->col,
                 "illegal character");
        advance_cp(lx);
        (void)lex_push_token(lx, LI_TT_IDENT, LI_KW_AS, start,
                             lx->pos - start, start_line, start_col);
        return;
    }

    size_t w = 0;
    is_ident_start_at(lx, lx->pos, &w, NULL);
    lx->pos += w;
    lx->col++;
    while (is_ident_continue_at(lx, lx->pos, &w)) {
        lx->pos += w;
        lx->col++;
    }

    if (raw) {
        (void)lex_push_token(lx, LI_TT_IDENT, LI_KW_AS, start,
                             lx->pos - start, start_line, start_col);
        return;
    }
    size_t len = lx->pos - start;
    for (size_t i = 0; i < sizeof(KEYWORDS) / sizeof(KEYWORDS[0]); i++) {
        if (KEYWORDS[i].len == len &&
            memcmp(lx->src + start, KEYWORDS[i].text, len) == 0) {
            (void)lex_push_token(lx, LI_TT_KEYWORD, KEYWORDS[i].kw, start,
                                 len, start_line, start_col);
            return;
        }
    }
    (void)lex_push_token(lx, LI_TT_IDENT, LI_KW_AS, start, len,
                         start_line, start_col);
}

static bool scan_punct(lexer *lx)
{
    for (size_t i = 0; i < sizeof(PUNCT) / sizeof(PUNCT[0]); i++) {
        size_t len = PUNCT[i].len;
        if (lx->pos + len <= lx->len &&
            memcmp(lx->src + lx->pos, PUNCT[i].text, len) == 0) {
            size_t start = lx->pos;
            uint32_t line = lx->line;
            uint32_t col = lx->col;
            lx->pos += len;
            lx->col += (uint32_t)len;
            (void)lex_push_token(lx, PUNCT[i].kind, LI_KW_AS, start, len,
                                 line, col);
            return true;
        }
    }
    return false;
}

bool li_lex(const char *src, size_t len, li_lex_result *out)
{
    li_lex_options options;
    options.script_mode = false;
    options.macro_mode = false;
    return li_lex_ex(src, len, options, out);
}

bool li_lex_ex(const char *src, size_t len, li_lex_options options,
               li_lex_result *out)
{
    if (out == NULL || (src == NULL && len != 0)) {
        return false;
    }
    memset(out, 0, sizeof(*out));

    lexer lx;
    lx.src = (const unsigned char *)src;
    lx.len = len;
    lx.pos = 0;
    lx.line = 1;
    lx.col = 1;
    lx.script_mode = options.script_mode;
    lx.macro_mode = options.macro_mode;
    lx.out = out;

    /* 中文：忽略文件开头的 UTF-8 BOM。 / English: Ignore a UTF-8 BOM at the start of the file. */
    if (len >= 3 && lx.src[0] == 0xEF && lx.src[1] == 0xBB &&
        lx.src[2] == 0xBF) {
        lx.pos = 3;
    }

    while (!out->oom) {
        skip_trivia(&lx);
        if (lx.pos >= lx.len) {
            break;
        }
        unsigned char c = lx.src[lx.pos];

        str_prefix pref;
        if (detect_string_prefix(&lx, &pref)) {
            scan_string(&lx, &pref);
            continue;
        }
        if (c == '\'') {
            scan_quote(&lx);
            continue;
        }
        if (c == 'b' && lx.pos + 1 < lx.len && lx.src[lx.pos + 1] == '\'') {
            scan_char_literal(&lx, true);
            continue;
        }
        if (is_ascii_digit(c)) {
            scan_number(&lx);
            continue;
        }
        if (c == 'r' && lx.pos + 1 < lx.len && lx.src[lx.pos + 1] == '#') {
            scan_ident(&lx);
            continue;
        }
        if (is_ident_start_at(&lx, lx.pos, NULL, NULL)) {
            scan_ident(&lx);
            continue;
        }
        if (c == '$') {
            size_t start = lx.pos;
            uint32_t line = lx.line;
            uint32_t col = lx.col;
            if (!lx.macro_mode) {
                lex_diag(&lx, "LI-LEX-0008", start, line, col,
                         "'$' is only allowed inside macro definitions and transcriptions");
            }
            lx.pos++;
            lx.col++;
            (void)lex_push_token(&lx, LI_TT_DOLLAR, LI_KW_AS, start, 1, line,
                                 col);
            continue;
        }
        if (scan_punct(&lx)) {
            continue;
        }
        if (c == '#') {
            if (lx.line == 1 && lx.out->token_count == 0 &&
                lx.pos + 1 < lx.len && lx.src[lx.pos + 1] == '!') {
                lex_diag(&lx, "LI-LEX-0002", lx.pos, lx.line, lx.col,
                         "shebang is only allowed in script mode");
                while (lx.pos < lx.len && lx.src[lx.pos] != '\n' &&
                       lx.src[lx.pos] != '\r') {
                    lx.pos++;
                    lx.col++;
                }
                continue;
            }
            lex_diag(&lx, "LI-LEX-0002", lx.pos, lx.line, lx.col,
                     "illegal character '#'");
            lx.pos++;
            lx.col++;
            continue;
        }
        if (c >= 0x80) {
            uint32_t cp = 0;
            size_t n = decode_utf8(lx.src, lx.len, lx.pos, &cp);
            if (n == 0) {
                lex_diag(&lx, "LI-LEX-0001", lx.pos, lx.line, lx.col,
                         "invalid UTF-8 sequence");
                lx.pos++;
                lx.col++;
                continue;
            }
            if (cp == 0xFEFF) {
                lex_diag(&lx, "LI-LEX-0002", lx.pos, lx.line, lx.col,
                         "U+FEFF is only allowed as a leading BOM");
                lx.pos += n;
                lx.col++;
                continue;
            }
            lex_diag(&lx, "LI-LEX-0002", lx.pos, lx.line, lx.col,
                     "illegal character U+%04X", (unsigned)cp);
            lx.pos += n;
            lx.col++;
            continue;
        }
        lex_diag(&lx, "LI-LEX-0002", lx.pos, lx.line, lx.col,
                 "illegal character 0x%02X", (unsigned)c);
        lx.pos++;
        lx.col++;
    }

    if (!out->oom) {
        (void)lex_push_token(&lx, LI_TT_EOF, LI_KW_AS, lx.pos, 0,
                             lx.line, lx.col);
    }
    return !out->oom;
}

void li_lex_result_free(li_lex_result *result)
{
    if (result == NULL) {
        return;
    }
    free(result->tokens);
    free(result->diags);
    memset(result, 0, sizeof(*result));
}

size_t li_keyword_pair_count(void)
{
    return sizeof(KEYWORDS) / sizeof(KEYWORDS[0]) / 2;
}

bool li_keyword_pair_at(size_t index, const char **english,
                        const char **chinese, li_kw *kind)
{
    size_t n = li_keyword_pair_count();
    if (index >= n || english == NULL || chinese == NULL || kind == NULL) {
        return false;
    }
    *english = KEYWORDS[index * 2].text;
    *chinese = KEYWORDS[index * 2 + 1].text;
    *kind = KEYWORDS[index * 2].kw;
    return true;
}

const char *li_keyword_name(li_kw kw)
{
    size_t index = (size_t)kw;
    if (index >= sizeof(KEYWORD_NAMES) / sizeof(KEYWORD_NAMES[0])) {
        return "?";
    }
    return KEYWORD_NAMES[index];
}

const char *li_token_kind_name(li_tok_kind kind)
{
    if ((size_t)kind >= LI_TT_COUNT || TOKEN_KIND_NAMES[kind] == NULL) {
        return "?";
    }
    return TOKEN_KIND_NAMES[kind];
}
