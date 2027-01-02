/* 中文：li 命令行入口：词法检查、前端检查与原生 ELF 构建（M1 试点）。 */
/* English: li command-line entry: lexing, frontend checks, and native ELF build (M1 pilot). */
#include "li/base.h"
#include "li/codegen.h"
#include "li/ir.h"
#include "li/lexer.h"
#include "li/parser.h"
#include "li/sema.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef LI_VERSION
#define LI_VERSION "0.4.0"
#endif
#ifdef _WIN32
#include <io.h>
#define li_chmod _chmod
#else
#include <sys/stat.h>
#define li_chmod chmod
#endif

static void usage(FILE *out)
{
    /* 中文：帮助文本双语输出。 */
    /* English: Help text emitted bilingually. */
    fprintf(out,
            "用法 / Usage:\n"
            "  li --version\n"
            "  li lex [--tokens] [--lang zh-CN|en] <file.li>\n"
            "  li check [--lang zh-CN|en] <file.li>\n"
            "  li ast <file.li>\n"
            "  li ir <file.li>\n"
            "  li build [--lang zh-CN|en] <file.li> -o <output>\n");
}

static bool read_file(const char *path, char **data_out, size_t *len_out)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return false;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return false;
    }
    long size = ftell(f);
    if (size < 0) {
        fclose(f);
        return false;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return false;
    }
    char *data = (char *)malloc((size_t)size + 1);
    if (data == NULL) {
        fclose(f);
        return false;
    }
    size_t got = fread(data, 1, (size_t)size, f);
    fclose(f);
    if (got != (size_t)size) {
        free(data);
        return false;
    }
    data[got] = '\0';
    *data_out = data;
    *len_out = got;
    return true;
}

static bool write_file(const char *path, const uint8_t *data, size_t size,
                       bool executable)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        return false;
    }
    size_t wrote = fwrite(data, 1, size, f);
    bool ok = wrote == size;
    if (fclose(f) != 0) {
        ok = false;
    }
    if (ok && executable) {
        (void)li_chmod(path, 0755);
    }
    return ok;
}

typedef struct {
    char *src;
    size_t len;
    li_lex_result lex;
    li_arena arena;
    li_parse_result parse;
    li_sema_result sema;
    bool lex_ok;
    bool parse_ok;
    bool sema_ok;
    bool sema_ran;
} frontend;

static void frontend_free(frontend *fe)
{
    li_sema_result_free(&fe->sema);
    li_parse_result_free(&fe->parse);
    li_arena_destroy(&fe->arena);
    li_lex_result_free(&fe->lex);
    free(fe->src);
    memset(fe, 0, sizeof(*fe));
}

static void print_diag(const char *path, const char *code, uint32_t line,
                       uint32_t col, const char *message, bool zh)
{
    fprintf(stderr, "%s:%u:%u: %s %s: %s\n", path, line, col,
            zh ? "错误" : "error", code, message);
}

/* 中文：运行词法、语法与语义分析；返回诊断总数。 */
/* English: Run lexing, parsing, and semantic analysis; returns the total diagnostic count. */
static size_t run_frontend(frontend *fe, const char *path, bool zh)
{
    memset(fe, 0, sizeof(*fe));
    if (!read_file(path, &fe->src, &fe->len)) {
        fprintf(stderr, "%s: %s\n", path,
                zh ? "无法读取文件" : "cannot read file");
        return (size_t)-1;
    }
    fe->lex_ok = li_lex(fe->src, fe->len, &fe->lex);
    for (size_t i = 0; i < fe->lex.diag_count; i++) {
        const li_lex_diag *d = &fe->lex.diags[i];
        print_diag(path, d->code, d->line, d->col, d->message, zh);
    }
    if (!fe->lex_ok) {
        fprintf(stderr, "%s\n", zh ? "内存不足" : "out of memory");
        return (size_t)-1;
    }
    if (!li_arena_init(&fe->arena, 0)) {
        return (size_t)-1;
    }
    fe->parse_ok = li_parse(fe->src, fe->lex.tokens, fe->lex.token_count,
                            &fe->arena, &fe->parse);
    for (size_t i = 0; i < fe->parse.diag_count; i++) {
        const li_diag *d = &fe->parse.diags[i];
        print_diag(path, d->code, d->line, d->col, d->message, zh);
    }
    if (!fe->parse_ok) {
        fprintf(stderr, "%s\n", zh ? "内存不足" : "out of memory");
        return (size_t)-1;
    }
    if (fe->lex.diag_count != 0 || fe->parse.diag_count != 0) {
        return fe->lex.diag_count + fe->parse.diag_count;
    }
    fe->sema_ok = li_sema(&fe->parse.program, &fe->sema);
    fe->sema_ran = true;
    for (size_t i = 0; i < fe->sema.diag_count; i++) {
        const li_diag *d = &fe->sema.diags[i];
        print_diag(path, d->code, d->line, d->col, d->message, zh);
    }
    if (!fe->sema_ok) {
        fprintf(stderr, "%s\n", zh ? "内存不足" : "out of memory");
        return (size_t)-1;
    }
    return fe->lex.diag_count + fe->parse.diag_count + fe->sema.diag_count;
}

static int cmd_lex(int argc, char **argv)
{
    bool show_tokens = false;
    const char *lang = "en";
    const char *path = NULL;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--tokens") == 0) {
            show_tokens = true;
        } else if (strcmp(argv[i], "--lang") == 0 && i + 1 < argc) {
            lang = argv[++i];
        } else if (argv[i][0] != '-') {
            path = argv[i];
        } else {
            fprintf(stderr, "unknown option: %s\n", argv[i]);
            return 2;
        }
    }
    if (path == NULL) {
        usage(stderr);
        return 2;
    }
    char *src = NULL;
    size_t len = 0;
    if (!read_file(path, &src, &len)) {
        fprintf(stderr, "cannot read file: %s\n", path);
        return 2;
    }
    li_lex_result r;
    if (!li_lex(src, len, &r)) {
        fprintf(stderr, "out of memory\n");
        free(src);
        return 2;
    }
    bool zh = strcmp(lang, "zh-CN") == 0;
    if (show_tokens) {
        for (size_t i = 0; i < r.token_count; i++) {
            const li_token *t = &r.tokens[i];
            printf("%u:%u\t%s", t->line, t->col,
                   li_token_kind_name(t->kind));
            if (t->kind == LI_TT_KEYWORD) {
                printf("\t%s", li_keyword_name(t->kw));
            } else if (t->kind != LI_TT_EOF) {
                printf("\t%.*s", (int)t->len, src + t->offset);
            }
            printf("\n");
        }
    }
    for (size_t i = 0; i < r.diag_count; i++) {
        const li_lex_diag *d = &r.diags[i];
        print_diag(path, d->code, d->line, d->col, d->message, zh);
    }
    int exit_code = r.diag_count == 0 ? 0 : 1;
    li_lex_result_free(&r);
    free(src);
    return exit_code;
}

static int cmd_check(int argc, char **argv)
{
    const char *lang = "en";
    const char *path = NULL;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--lang") == 0 && i + 1 < argc) {
            lang = argv[++i];
        } else if (argv[i][0] != '-') {
            path = argv[i];
        } else {
            fprintf(stderr, "unknown option: %s\n", argv[i]);
            return 2;
        }
    }
    if (path == NULL) {
        usage(stderr);
        return 2;
    }
    bool zh = strcmp(lang, "zh-CN") == 0;
    frontend fe;
    size_t diags = run_frontend(&fe, path, zh);
    int exit_code;
    if (diags == (size_t)-1) {
        exit_code = 2;
    } else {
        exit_code = diags == 0 ? 0 : 1;
    }
    if (exit_code == 0 && !zh) {
        printf("ok: %s\n", path);
    } else if (exit_code == 0 && zh) {
        printf("通过：%s\n", path);
    }
    frontend_free(&fe);
    return exit_code;
}

static int cmd_ast(int argc, char **argv)
{
    if (argc != 1 || argv[0][0] == '-') {
        usage(stderr);
        return 2;
    }
    frontend fe;
    size_t diags = run_frontend(&fe, argv[0], false);
    if (diags != 0) {
        frontend_free(&fe);
        return diags == (size_t)-1 ? 2 : 1;
    }
    li_buf out;
    li_buf_init(&out);
    bool ok = li_ast_dump(&fe.parse.program, &out);
    if (ok && out.len != 0) {
        ok = fwrite(out.data, 1, out.len, stdout) == out.len;
    }
    li_buf_free(&out);
    frontend_free(&fe);
    return ok ? 0 : 2;
}

static int cmd_ir(int argc, char **argv)
{
    if (argc != 1 || argv[0][0] == '-') {
        usage(stderr);
        return 2;
    }
    frontend fe;
    size_t diags = run_frontend(&fe, argv[0], false);
    if (diags != 0) {
        frontend_free(&fe);
        return diags == (size_t)-1 ? 2 : 1;
    }
    li_ir_module module;
    bool ok = li_ir_lower(&fe.parse.program, fe.sema.entry_fn, &fe.arena,
                          &module);
    /* 中文：M2 语法超出 M1 IR 子集时显式失败，绝不静默输出错误 IR。 */
    /* English: fail explicitly when M2 syntax exceeds the M1 IR subset; never silently dump wrong IR. */
    if (ok && module.unsupported) {
        fprintf(stderr,
                "IR lowering unsupported: program uses syntax or types "
                "outside the M1 IR subset "
                "(float/char/borrow/deref/tuple/array/index/field/generics/"
                "non-i32-bool signatures)\n");
        ok = false;
    }
    li_buf out;
    li_buf_init(&out);
    if (ok) {
        ok = li_ir_dump(&module, &out);
    }
    if (ok && out.len != 0) {
        ok = fwrite(out.data, 1, out.len, stdout) == out.len;
    }
    li_buf_free(&out);
    frontend_free(&fe);
    return ok ? 0 : 2;
}

static int cmd_build(int argc, char **argv)
{
    const char *lang = "en";
    const char *path = NULL;
    const char *output = NULL;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--lang") == 0 && i + 1 < argc) {
            lang = argv[++i];
        } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            output = argv[++i];
        } else if (argv[i][0] != '-') {
            path = argv[i];
        } else {
            fprintf(stderr, "unknown option: %s\n", argv[i]);
            return 2;
        }
    }
    if (path == NULL || output == NULL) {
        usage(stderr);
        return 2;
    }
    bool zh = strcmp(lang, "zh-CN") == 0;
    frontend fe;
    size_t diags = run_frontend(&fe, path, zh);
    if (diags != 0) {
        frontend_free(&fe);
        return diags == (size_t)-1 ? 2 : 1;
    }
    li_image image;
    if (!li_codegen_aarch64_linux(&fe.parse.program, fe.sema.entry_fn,
                                  &image)) {
        fprintf(stderr, "%s\n", zh ? "代码生成失败" : "code generation failed");
        frontend_free(&fe);
        return 2;
    }
    bool wrote = write_file(output, image.data, image.size, true);
    li_image_free(&image);
    frontend_free(&fe);
    if (!wrote) {
        fprintf(stderr, "%s: %s\n", output,
                zh ? "无法写入输出文件" : "cannot write output file");
        return 2;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        usage(stderr);
        return 2;
    }
    if (strcmp(argv[1], "--version") == 0) {
        printf("li %s (M3)\n", LI_VERSION);
        return 0;
    }
    if (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
        usage(stdout);
        return 0;
    }
    if (strcmp(argv[1], "lex") == 0) {
        return cmd_lex(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "check") == 0) {
        return cmd_check(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "ast") == 0) {
        return cmd_ast(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "ir") == 0) {
        return cmd_ir(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "build") == 0) {
        return cmd_build(argc - 2, argv + 2);
    }
    fprintf(stderr, "unknown command: %s\n", argv[1]);
    usage(stderr);
    return 2;
}
