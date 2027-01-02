/* 中文：开发期 IR 解释器命令行（内部语义冒烟与测试工具，不安装、不随发布产物分发）。 */
/* English: Development-time IR interpreter CLI (internal semantic smoke and testing tool; not installed or shipped in release artifacts). */
#include "li/base.h"
#include "li/interp.h"
#include "li/ir.h"
#include "li/lexer.h"
#include "li/parser.h"
#include "li/sema.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(FILE *out)
{
    fprintf(out,
            "用法 / Usage:\n"
            "  li_interp <file.li>\n"
            "说明 / Note: development-time IR interpreter for semantic smoke\n"
            "tests only; it is not a target runtime.\n");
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

static void print_diag(const char *path, const char *code, uint32_t line,
                       uint32_t col, const char *message)
{
    fprintf(stderr, "%s:%u:%u: error %s: %s\n", path, line, col, code,
            message);
}

int main(int argc, char **argv)
{
    if (argc == 2 &&
        (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)) {
        usage(stdout);
        return 0;
    }
    if (argc != 2 || argv[1][0] == '-') {
        usage(stderr);
        return 2;
    }
    const char *path = argv[1];
    char *src = NULL;
    size_t len = 0;
    if (!read_file(path, &src, &len)) {
        fprintf(stderr, "%s: cannot read file\n", path);
        return 2;
    }

    li_lex_result lex;
    if (!li_lex(src, len, &lex)) {
        fprintf(stderr, "%s: out of memory\n", path);
        free(src);
        return 2;
    }
    for (size_t i = 0; i < lex.diag_count; i++) {
        const li_lex_diag *d = &lex.diags[i];
        print_diag(path, d->code, d->line, d->col, d->message);
    }

    li_arena arena;
    if (!li_arena_init(&arena, 0)) {
        li_lex_result_free(&lex);
        free(src);
        return 2;
    }
    li_parse_result parse;
    bool parse_ok = li_parse(src, lex.tokens, lex.token_count, &arena,
                             &parse);
    if (!parse_ok) {
        fprintf(stderr, "%s: out of memory\n", path);
        li_arena_destroy(&arena);
        li_lex_result_free(&lex);
        free(src);
        return 2;
    }
    for (size_t i = 0; i < parse.diag_count; i++) {
        const li_diag *d = &parse.diags[i];
        print_diag(path, d->code, d->line, d->col, d->message);
    }

    li_sema_result sema;
    memset(&sema, 0, sizeof(sema));
    bool sema_ok = true;
    bool ran_sema = false;
    if (lex.diag_count == 0 && parse.diag_count == 0) {
        sema_ok = li_sema(&parse.program, &sema);
        ran_sema = true;
        for (size_t i = 0; i < sema.diag_count; i++) {
            const li_diag *d = &sema.diags[i];
            print_diag(path, d->code, d->line, d->col, d->message);
        }
    }
    size_t diags = lex.diag_count + parse.diag_count +
                   (ran_sema ? sema.diag_count : 0);
    int exit_code = 0;
    if (!sema_ok || diags != 0 || lex.oom || parse.oom || sema.oom) {
        exit_code = 1;
    } else {
        li_ir_module module;
        if (!li_ir_lower(&parse.program, sema.entry_fn, &arena, &module)) {
            fprintf(stderr, "%s: out of memory\n", path);
            exit_code = 2;
        } else if (module.unsupported) {
            fprintf(stderr,
                    "IR lowering unsupported: program is outside the M1 IR "
                    "subset\n");
            exit_code = 2;
        } else {
            li_interp_result result;
            if (li_ir_interp(&parse.program, &module, &result) &&
                result.status == LI_INTERP_OK) {
                printf("exit %" PRId64 "\n", result.value);
            } else if (result.status == LI_INTERP_TRAP) {
                fprintf(stderr, "runtime trap: %s\n", result.trap_code);
                exit_code = 3;
            } else if (result.status == LI_INTERP_LIMIT) {
                fprintf(stderr, "interpreter limit exceeded\n");
                exit_code = 3;
            } else if (result.status == LI_INTERP_OOM) {
                fprintf(stderr, "%s: out of memory\n", path);
                exit_code = 2;
            } else {
                fprintf(stderr, "IR interpretation unsupported\n");
                exit_code = 2;
            }
        }
    }

    if (ran_sema) {
        li_sema_result_free(&sema);
    }
    li_parse_result_free(&parse);
    li_arena_destroy(&arena);
    li_lex_result_free(&lex);
    free(src);
    return exit_code;
}
