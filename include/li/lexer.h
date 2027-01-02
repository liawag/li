/* 中文：li 词法分析器接口（对应 docs/language/01-lexical.zh-CN.md / docs/language/01-lexical.en.md 的可实现子集）。 */
/* English: li lexer interface (an implementable subset of docs/language/01-lexical.zh-CN.md / docs/language/01-lexical.en.md). */
#ifndef LI_LEXER_H
#define LI_LEXER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* 中文：关键字 ID；英文与中文拼写映射到同一 ID。 */
/* English: Keyword IDs; English and Chinese spellings map to the same ID. */
typedef enum {
    LI_KW_AS = 0,
    LI_KW_ASYNC,
    LI_KW_AWAIT,
    LI_KW_BREAK,
    LI_KW_CATCH,
    LI_KW_CONST,
    LI_KW_CONTINUE,
    LI_KW_CRATE,
    LI_KW_DYN,
    LI_KW_ELSE,
    LI_KW_ENUM,
    LI_KW_EXCEPTION,
    LI_KW_EXTERN,
    LI_KW_FALSE,
    LI_KW_FN,
    LI_KW_FOR,
    LI_KW_IF,
    LI_KW_IMPL,
    LI_KW_IN,
    LI_KW_LET,
    LI_KW_LOOP,
    LI_KW_MACRO,
    LI_KW_MATCH,
    LI_KW_MOD,
    LI_KW_MOVE,
    LI_KW_MUT,
    LI_KW_NULL,
    LI_KW_PKG,
    LI_KW_PRIV,
    LI_KW_PUB,
    LI_KW_REF,
    LI_KW_RETURN,
    LI_KW_SELF,
    LI_KW_SELF_TYPE,
    LI_KW_STATIC,
    LI_KW_STRUCT,
    LI_KW_SUPER,
    LI_KW_THROW,
    LI_KW_THROWS,
    LI_KW_TRAIT,
    LI_KW_TRUE,
    LI_KW_TRY,
    LI_KW_TYPE,
    LI_KW_UNION,
    LI_KW_UNSAFE,
    LI_KW_USE,
    LI_KW_WHERE,
    LI_KW_WHILE
} li_kw;

typedef enum {
    LI_TT_EOF = 0,
    LI_TT_IDENT,
    LI_TT_KEYWORD,
    LI_TT_INTEGER,
    LI_TT_FLOAT,
    LI_TT_CHAR,
    LI_TT_BYTE_CHAR,
    LI_TT_STRING,
    LI_TT_BYTE_STRING,
    LI_TT_C_STRING,
    LI_TT_LIFETIME,

    LI_TT_LPAREN,
    LI_TT_RPAREN,
    LI_TT_LBRACKET,
    LI_TT_RBRACKET,
    LI_TT_LBRACE,
    LI_TT_RBRACE,
    LI_TT_COMMA,
    LI_TT_SEMI,
    LI_TT_COLON,
    LI_TT_COLONCOLON,
    LI_TT_ARROW,
    LI_TT_FATARROW,
    LI_TT_DOT,
    LI_TT_DOTDOT,
    LI_TT_DOTDOTEQ,
    LI_TT_DOTDOTDOT,
    LI_TT_AT,
    LI_TT_QUESTION,
    LI_TT_DOLLAR,

    LI_TT_PLUS,
    LI_TT_MINUS,
    LI_TT_STAR,
    LI_TT_SLASH,
    LI_TT_PERCENT,
    LI_TT_AMP,
    LI_TT_AMPAMP,
    LI_TT_PIPE,
    LI_TT_PIPEPIPE,
    LI_TT_CARET,
    LI_TT_BANG,
    LI_TT_SHL,
    LI_TT_SHR,
    LI_TT_EQEQ,
    LI_TT_NE,
    LI_TT_LT,
    LI_TT_LE,
    LI_TT_GT,
    LI_TT_GE,
    LI_TT_EQ,

    LI_TT_PLUSEQ,
    LI_TT_MINUSEQ,
    LI_TT_STAREQ,
    LI_TT_SLASHEQ,
    LI_TT_PERCENTEQ,
    LI_TT_AMPEQ,
    LI_TT_PIPEEQ,
    LI_TT_CARETEQ,
    LI_TT_SHLEQ,
    LI_TT_SHREQ,

    LI_TT_PLUSQ,
    LI_TT_MINUSQ,
    LI_TT_STARQ,
    LI_TT_PLUSPCT,
    LI_TT_MINUSPCT,
    LI_TT_STARPCT,
    LI_TT_PLUSPIPE,
    LI_TT_MINUSPIPE,
    LI_TT_STARPIPE,
    LI_TT_SHLPCT,
    LI_TT_SHRPCT,

    LI_TT_COUNT
} li_tok_kind;

typedef struct {
    /* 中文：紧凑 16 字节布局：大文件质量词法结果占用的内存减半。ida 字段保持 32 位以支持超大源码。 */
    /* English: compact 16-byte layout: halves memory for lex results on large files; offsets stay 32/16-bit to support large sources. */
    uint32_t offset;       /* 中文：源码字节偏移。 / English: byte offset in the source. */
    uint32_t len;          /* 中文：源码字节长度。 / English: byte length in the source. */
    uint32_t line;         /* 中文：从 1 开始的行号。 / English: 1-based line number. */
    uint16_t col;          /* 中文：从 1 开始的 Unicode 标量列号（超过 65535 饱和存储）。 / English: 1-based Unicode scalar column (saturates above 65535). */
    uint8_t kind;          /* 中文：li_tok_kind。 / English: li_tok_kind. */
    uint8_t kw;            /* 中文：仅当 kind == LI_TT_KEYWORD 时有效（li_kw）。 / English: valid only when kind == LI_TT_KEYWORD (li_kw). */
} li_token;

typedef struct {
    char code[24];         /* 中文：稳定错误码，如 LI-LEX-0001（容纳 LI-BILINGUAL-* 等长码）。 / English: stable code such as LI-LEX-0001 (holds longer codes such as LI-BILINGUAL-*). */
    size_t offset;
    uint32_t line;
    uint32_t col;
    char message[160];     /* 中文：英文调试消息；本地化目录后续接入。 / English: English debug message; localization comes later. */
} li_lex_diag;

typedef struct {
    li_token *tokens;
    size_t token_count;
    size_t token_cap;
    li_lex_diag *diags;
    size_t diag_count;
    size_t diag_cap;
    bool oom;
} li_lex_result;

/* 中文：词法分析选项；默认非脚本模式、非宏转写，首行 shebang 与宏外 `$` 按规范报错。 */
/* English: Lexing options; defaults are non-script, non-macro-transcription mode, where a leading shebang and `$` outside macros are diagnosed per spec. */
typedef struct {
    bool script_mode;      /* 中文：允许首行 shebang。 / English: allow a leading shebang line. */
    bool macro_mode;       /* 中文：允许 `$`（声明式宏定义/转写内部）。 / English: allow `$` (inside declarative macro definitions/transcriptions). */
} li_lex_options;

/* 中文：以默认选项分析源码；无论是否有词法错误都会尽量补齐记号与诊断。OOM 时返回 false。 */
/* English: Lex with default options; fills tokens and diagnostics as far as possible even with lexical errors. Returns false on OOM. */
bool li_lex(const char *src, size_t len, li_lex_result *out);

/* 中文：以显式选项分析源码。 */
/* English: Lex with explicit options. */
bool li_lex_ex(const char *src, size_t len, li_lex_options options,
               li_lex_result *out);

void li_lex_result_free(li_lex_result *result);

const char *li_keyword_name(li_kw kw);
size_t li_keyword_pair_count(void);
bool li_keyword_pair_at(size_t index, const char **english,
                        const char **chinese, li_kw *kind);
const char *li_token_kind_name(li_tok_kind kind);

#endif /* LI_LEXER_H */
