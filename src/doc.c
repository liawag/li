/* 中文：li API 文档提取工具（Markdown / JSON，含双语别名与源码文档注释）。 */
/* English: li API documentation extractor (Markdown / JSON, including bilingual aliases and doc comments). */
#include "li/tools.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "li/base.h"
#include "li/lexer.h"
#include "li/parser.h"
#include "li/sema.h"

static void type_text(const li_type *t, char *buf, size_t cap)
{
    if (t == NULL) {
        snprintf(buf, cap, "()");
        return;
    }
    switch (t->kind) {
    case LI_TK_UNIT: snprintf(buf, cap, "()"); break;
    case LI_TK_NEVER: snprintf(buf, cap, "!"); break;
    case LI_TK_BOOL: snprintf(buf, cap, "bool"); break;
    case LI_TK_I8: snprintf(buf, cap, "i8"); break;
    case LI_TK_I16: snprintf(buf, cap, "i16"); break;
    case LI_TK_I32: snprintf(buf, cap, "i32"); break;
    case LI_TK_I64: snprintf(buf, cap, "i64"); break;
    case LI_TK_ISIZE: snprintf(buf, cap, "isize"); break;
    case LI_TK_U8: snprintf(buf, cap, "u8"); break;
    case LI_TK_U16: snprintf(buf, cap, "u16"); break;
    case LI_TK_U32: snprintf(buf, cap, "u32"); break;
    case LI_TK_U64: snprintf(buf, cap, "u64"); break;
    case LI_TK_USIZE: snprintf(buf, cap, "usize"); break;
    case LI_TK_F32: snprintf(buf, cap, "f32"); break;
    case LI_TK_F64: snprintf(buf, cap, "f64"); break;
    case LI_TK_CHAR: snprintf(buf, cap, "char"); break;
    case LI_TK_STR: snprintf(buf, cap, "str"); break;
    case LI_TK_REF:
    case LI_TK_MUT_REF:
    case LI_TK_RAW_CONST:
    case LI_TK_RAW_MUT: {
        char inner[96];
        type_text(t->elem, inner, sizeof(inner));
        const char *prefix = t->kind == LI_TK_REF ? "&"
                             : t->kind == LI_TK_MUT_REF ? "&mut "
                             : t->kind == LI_TK_RAW_CONST ? "*const "
                             : "*mut ";
        snprintf(buf, cap, "%s%s", prefix, inner);
        break;
    }
    case LI_TK_ARRAY: {
        char inner[96];
        type_text(t->elem, inner, sizeof(inner));
        snprintf(buf, cap, "[%s; %llu]", inner,
                 (unsigned long long)t->array_len);
        break;
    }
    case LI_TK_TUPLE: {
        size_t used = (size_t)snprintf(buf, cap, "(");
        for (size_t i = 0; i < t->count && used < cap; i++) {
            char inner[64];
            type_text(t->elems[i], inner, sizeof(inner));
            used += (size_t)snprintf(buf + used, cap - used, "%s%s",
                                     i == 0 ? "" : ", ", inner);
        }
        snprintf(buf + (used < cap ? used : cap - 1),
                 used < cap ? cap - used : 1, ")");
        break;
    }
    default:
        snprintf(buf, cap, "?");
        break;
    }
}

/* 中文：收集函数声明前连续的 /// 文档注释（去掉注释前缀）。 */
/* English: Collect consecutive /// doc comments preceding a function declaration. */
static void collect_doc(const char *src, size_t len, uint32_t line,
                        char *out, size_t cap)
{
    out[0] = '\0';
    /* 中文：定位每个行首；line 从 1 开始。 */
    size_t pos = 0;
    uint32_t cur = 1;
    size_t line_starts[4096];
    size_t nlines = 0;
    line_starts[nlines++] = 0;
    for (size_t i = 0; i < len && cur < line; i++) {
        if (src[i] == '\n') {
            cur++;
            if (nlines < 4096) {
                line_starts[nlines++] = i + 1;
            }
        }
    }
    if (line < 2 || (size_t)(line - 1) > nlines) {
        return;
    }
    size_t idx = (size_t)(line - 1); /* 目标行前一行的下一行索引 */
    size_t out_len = 0;
    while (idx > 0) {
        size_t ls = line_starts[idx - 1];
        size_t le = ls;
        while (le < len && src[le] != '\n') {
            le++;
        }
        while (ls < le && (src[ls] == ' ' || src[ls] == '\t')) {
            ls++;
        }
        if (le - ls >= 3 && strncmp(src + ls, "///", 3) == 0) {
            /* 中文：收集后逆序输出；先记录位置，简单起见只在单缓冲内拼接前缀。 */
            idx--;
            continue;
        }
        break;
    }
    while (idx < (size_t)(line - 1)) {
        size_t ls = line_starts[idx];
        size_t le = ls;
        while (le < len && src[le] != '\n') {
            le++;
        }
        size_t p = ls;
        while (p < le && (src[p] == ' ' || src[p] == '\t')) {
            p++;
        }
        if (le - p >= 3 && strncmp(src + p, "///", 3) == 0) {
            p += 3;
            if (p < le && src[p] == ' ') {
                p++;
            }
            size_t chunk = le - p;
            if (out_len + chunk + 2 < cap) {
                memcpy(out + out_len, src + p, chunk);
                out_len += chunk;
                out[out_len++] = '\n';
            }
        }
        idx++;
    }
    out[out_len] = '\0';
    (void)pos;
}

static void json_escape_to(FILE *out, const char *s)
{
    for (; *s != '\0'; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') {
            fputc('\\', out);
            fputc(c, out);
        } else if (c == '\n') {
            fputs("\\n", out);
        } else if (c == '\t') {
            fputs("\\t", out);
        } else {
            fputc(c, out);
        }
    }
}

int li_cmd_doc(int argc, char **argv)
{
    const char *path = NULL;
    bool json = false;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--format") == 0 && i + 1 < argc) {
            i++;
            json = strcmp(argv[i], "json") == 0;
        } else if (strncmp(argv[i], "--format=", 9) == 0) {
            json = strcmp(argv[i] + 9, "json") == 0;
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "li-doc: unknown option %s\n", argv[i]);
            return 2;
        } else {
            path = argv[i];
        }
    }
    if (path == NULL) {
        fprintf(stderr, "用法 / Usage: li doc [--format md|json] <file.li>\n");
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
        return 2;
    }
    li_arena arena;
    li_arena sig_arena;
    li_parse_result parse;
    memset(&parse, 0, sizeof(parse));
    int status = 0;
    if (lex.diag_count > 0) {
        for (size_t i = 0; i < lex.diag_count; i++) {
            fprintf(stderr, "%s:%u:%u: error %s: %s\n", path,
                    lex.diags[i].line, lex.diags[i].col, lex.diags[i].code,
                    lex.diags[i].message);
        }
        status = 1;
    } else if (!li_arena_init(&arena, 0) || !li_arena_init(&sig_arena, 0)) {
        status = 2;
    } else {
        if (!li_parse(src, lex.tokens, lex.token_count, &arena, &parse)) {
            status = 2;
        } else if (parse.diag_count > 0) {
            for (size_t i = 0; i < parse.diag_count; i++) {
                fprintf(stderr, "%s:%u:%u: error %s: %s\n", path,
                        parse.diags[i].line, parse.diags[i].col,
                        parse.diags[i].code, parse.diags[i].message);
            }
            status = 1;
        } else if (!json) {
            printf("# API Reference / 接口参考: %s\n\n", path);
            printf("## Functions / 函数\n\n");
            for (size_t i = 0; i < parse.program.fn_count; i++) {
                const li_fn *fn = &parse.program.fns[i];
                if (li_fn_is_extern(fn)) {
                    continue;
                }
                char ret[128];
                type_text(fn->return_type, ret, sizeof(ret));
                printf("### `%.*s`\n\n", (int)fn->len, fn->name);
                printf("- Visibility / 可见性: `%s`\n",
                       fn->is_public ? "pub" : "priv");
                printf("- Line / 行: %u\n", fn->line);
                if (fn->bilingual_name != NULL) {
                    printf("- Bilingual alias / 双语别名: `%.*s`\n",
                           (int)fn->bilingual_len, fn->bilingual_name);
                }
                printf("\n```li\n%s fn %.*s(", fn->is_public ? "pub" : "priv",
                       (int)fn->len, fn->name);
                for (size_t j = 0; j < fn->param_count; j++) {
                    char pt[128];
                    type_text(fn->params[j].type, pt, sizeof(pt));
                    printf("%s%.*s: %s", j == 0 ? "" : ", ",
                           (int)fn->params[j].len, fn->params[j].name, pt);
                }
                printf(") -> %s\n```\n\n", ret);
                char doc[1024];
                collect_doc(src, len, fn->line, doc, sizeof(doc));
                if (doc[0] != '\0') {
                    printf("%s\n", doc);
                }
            }
        } else {
            printf("{\"file\":\"");
            json_escape_to(stdout, path);
            printf("\",\"functions\":[");
            bool first = true;
            for (size_t i = 0; i < parse.program.fn_count; i++) {
                const li_fn *fn = &parse.program.fns[i];
                if (li_fn_is_extern(fn)) {
                    continue;
                }
                if (!first) {
                    printf(",");
                }
                first = false;
                char ret[128];
                type_text(fn->return_type, ret, sizeof(ret));
                printf("{\"name\":\"%.*s\",\"public\":%s,\"line\":%u,"
                       "\"return\":\"%s\",\"params\":[",
                       (int)fn->len, fn->name,
                       fn->is_public ? "true" : "false", fn->line, ret);
                for (size_t j = 0; j < fn->param_count; j++) {
                    char pt[128];
                    type_text(fn->params[j].type, pt, sizeof(pt));
                    printf("%s{\"name\":\"%.*s\",\"type\":\"%s\"}",
                           j == 0 ? "" : ",", (int)fn->params[j].len,
                           fn->params[j].name, pt);
                }
                printf("]}");
            }
            printf("]}\n");
        }
        li_arena_destroy(&arena);
        li_arena_destroy(&sig_arena);
    }
    li_parse_result_free(&parse);
    li_lex_result_free(&lex);
    free(src);
    return status;
}
