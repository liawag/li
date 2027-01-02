/* 中文：语法分析器与诊断接口。 */
/* English: Parser and diagnostic interface. */
#ifndef LI_PARSER_H
#define LI_PARSER_H

#include "li/ast.h"
#include "li/base.h"
#include "li/cfg.h"
#include "li/lexer.h"

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    char code[16];
    uint32_t line;
    uint32_t col;
    char message[160];
} li_diag;

typedef struct {
    li_program program;
    li_diag *diags;
    size_t diag_count;
    size_t diag_cap;
    bool oom;
} li_parse_result;

/* 中文：解析记号流为程序；语法错误记录诊断并尽力继续。OOM 时返回 false。 */
/* English: Parse the token stream into a program; syntax errors are recorded while continuing as far as possible. Returns false on OOM. */
bool li_parse(const char *src, const li_token *tokens, size_t token_count,
              li_arena *arena, li_parse_result *out);

/* 中文：把函数体 AST 与函数签名/类型分到两个 arena；函数体区域在 IR 降低后即可销毁以降低编译内存。 */
/* English: Split function-body AST and signatures/types across two arenas; the body arena can be destroyed after IR lowering to cut compile memory. */
bool li_parse_ex(const char *src, const li_token *tokens, size_t token_count,
                 li_arena *arena, li_arena *sig_arena, li_parse_result *out);

/* 中文：按显式构建配置解析并应用 @cfg / @cfg_attr 删除语义；cfg 为 NULL 时不求值。 */
/* English: Parse and apply @cfg / @cfg_attr deletion semantics under an explicit build config; NULL cfg disables evaluation. */
bool li_parse_with_cfg(const char *src, const li_token *tokens,
                       size_t token_count, li_arena *arena,
                       li_arena *sig_arena, const li_cfg_config *cfg,
                       li_parse_result *out);

void li_parse_result_free(li_parse_result *result);

#endif /* LI_PARSER_H */
