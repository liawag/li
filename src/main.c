/* 中文：li 命令行入口：词法检查、前端检查与原生 ELF 构建（M4 x86_64 后端）。 */
/* English: li command-line entry: lexing, frontend checks, and native ELF build (M4 x86_64 backend). */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "li/base.h"
#include "li/cache.h"
#include "li/cfg.h"
#include "li/ffi.h"
#include "li/aarch64.h"
#include "li/riscv64.h"
#include "li/armv7.h"
#include "li/thumbv7em.h"
#include "li/codegen.h"
#include "li/inline.h"
#include "li/ir.h"
#include "li/lexer.h"
#include "li/linker.h"
#include "li/object.h"
#include "li/opt.h"
#include "li/parser.h"
#include "li/progress.h"
#include "li/sema.h"
#include "li/targets.h"
#include "li/x86_64.h"
#include "li/tools.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef LI_VERSION
#define LI_VERSION "1.6.3"
#endif
/* 中文：编译器实现修订号；任何影响生成代码或缓存格式的实现变更都必须递增，
 * 使既有 .liinc 缓存整体失效，避免命中旧实现产物（M6 教训：addend 修正后旧缓存仍命中）。
 * English: Compiler implementation revision; bump on any change affecting emitted code or
 * cache format so stale .liinc caches from older implementations are invalidated. */
#define LI_CODEGEN_REV 11
#ifdef _WIN32
#include <io.h>
#define li_chmod _chmod
#define li_isatty _isatty
#define li_fileno _fileno
#else
#include <sys/stat.h>
#include <unistd.h>
#define li_chmod chmod
#define li_isatty isatty
#define li_fileno fileno
#endif

const char *li_cli_help_text(void)
{
    return
            "用法 / Usage:\n"
            "  li --version\n"
            "  li lex [--tokens] [--lang zh-CN|en] <file.li>\n"
            "  li check [--lang zh-CN|en] <file.li>\n"
            "  li ast <file.li>\n"
            "  li ir <file.li>\n"
            "  li build [--lang zh-CN|en] [--target <triple>] [--cfg-feature <name>] [--profile <debug|release|aggressive>] [--panic <abort|unwind>] [--test] [--proc-macro] [--ffi-check <desc>] [--progress|--no-progress] [--no-cache] <file.li> -o <output>\n"
            "  li ffi-desc [--lang zh-CN|en] [--target <triple>] <file.li>\n"
            "  li fmt [--check] [--write] <file.li>\n"
            "  li lint [--deny] <file.li>\n"
            "  li doc [--format md|json] <file.li>\n"
            "  li lsp\n"
            "  li dap\n"
            "  li bilingual-check [--root <dir>]\n"
            "  li sandbox run [--allow read,write,exec,network,env] [--timeout <sec>] [--audit <file>] -- <cmd> [args...]\n"
            "  li manifest check <pkgdir>\n"
            "  li lock [--update] <pkgdir>\n"
            "  li update <pkgdir>\n"
            "  li pkg <test|bench|pack|verify|build> ...\n"
            "  li publish <pkgdir> --index <dir> --key <keyfile>\n"
            "  li install <name>[@<version>] --index <dir> --store <dir> [--offline]\n"
            "  li keygen --out <prefix>\n"
            "  li site --out <dir> | --check\n"
            "  li audit [--root <dir>]\n"
            "  li targets\n"
            "English help: every command and message is bilingual (zh-CN / en).\n";
}

static void usage(FILE *out)
{
    /* 中文：帮助文本双语输出。 */
    /* English: Help text emitted bilingually. */
    fputs(li_cli_help_text(), out);
}

/* 中文：判断 stderr 是否连接到交互式终端；终端下默认显示编译进度，重定向时默认静默。 */
/* English: Report whether stderr is connected to an interactive terminal; compile progress defaults on for terminals and off for redirected output. */
static bool stderr_is_tty(void)
{
    return li_isatty(li_fileno(stderr)) != 0;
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
    li_arena sig_arena;
    li_parse_result parse;
    li_sema_result sema;
    li_cfg_config cfg;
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
    li_arena_destroy(&fe->sig_arena);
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

/* 中文：运行词法、语法与语义分析并报告阶段进度；返回诊断总数。 */
/* English: Run lexing, parsing, and semantic analysis while reporting stage progress; returns the total diagnostic count. */
static size_t run_frontend_ex(frontend *fe, const char *path, bool zh,
                              li_progress *progress,
                              const li_cfg_config *cfg)
{
    memset(fe, 0, sizeof(*fe));
    if (cfg != NULL) {
        fe->cfg = *cfg;
    }
    li_progress_step(progress, 0, "读取源码", "reading source");
    if (!read_file(path, &fe->src, &fe->len)) {
        li_progress_stop(progress);
        fprintf(stderr, "%s: %s\n", path,
                zh ? "无法读取文件" : "cannot read file");
        return (size_t)-1;
    }
    li_progress_step(progress, 2, "词法分析", "lexing");
    fe->lex_ok = li_lex(fe->src, fe->len, &fe->lex);
    if (fe->lex.diag_count != 0) {
        li_progress_stop(progress);
    }
    for (size_t i = 0; i < fe->lex.diag_count; i++) {
        const li_lex_diag *d = &fe->lex.diags[i];
        print_diag(path, d->code, d->line, d->col, d->message, zh);
    }
    if (!fe->lex_ok) {
        li_progress_stop(progress);
        fprintf(stderr, "%s\n", zh ? "内存不足" : "out of memory");
        return (size_t)-1;
    }
    if (!li_arena_init(&fe->arena, 0)) {
        li_progress_stop(progress);
        return (size_t)-1;
    }
    if (!li_arena_init(&fe->sig_arena, 0)) {
        li_arena_destroy(&fe->arena);
        li_progress_stop(progress);
        return (size_t)-1;
    }
    li_progress_step(progress, 30, "语法分析", "parsing");
    fe->parse_ok = li_parse_with_cfg(
        fe->src, fe->lex.tokens, fe->lex.token_count, &fe->arena,
        &fe->sig_arena, cfg != NULL ? &fe->cfg : NULL, &fe->parse);
    if (fe->parse.diag_count != 0) {
        li_progress_stop(progress);
    }
    for (size_t i = 0; i < fe->parse.diag_count; i++) {
        const li_diag *d = &fe->parse.diags[i];
        print_diag(path, d->code, d->line, d->col, d->message, zh);
    }
    if (!fe->parse_ok) {
        li_progress_stop(progress);
        fprintf(stderr, "%s\n", zh ? "内存不足" : "out of memory");
        return (size_t)-1;
    }
    if (fe->lex.diag_count != 0 || fe->parse.diag_count != 0) {
        return fe->lex.diag_count + fe->parse.diag_count;
    }
    /* 中文：AST 只引用源码缓冲区而不引用 token 数组；解析完成后立即释放 token，降低编译峰值内存。 */
    /* English: The AST references only the source buffer, not the token array; release the tokens right after parsing to cut peak compile memory. */
    size_t lex_diag_count = fe->lex.diag_count;
    li_lex_result_free(&fe->lex);
    li_progress_step(progress, 42, "语义分析", "semantic analysis");
    fe->sema_ok = li_sema(&fe->parse.program, &fe->sema);
    fe->sema_ran = true;
    if (fe->sema.diag_count != 0) {
        li_progress_stop(progress);
    }
    for (size_t i = 0; i < fe->sema.diag_count; i++) {
        const li_diag *d = &fe->sema.diags[i];
        print_diag(path, d->code, d->line, d->col, d->message, zh);
    }
    if (!fe->sema_ok) {
        li_progress_stop(progress);
        fprintf(stderr, "%s\n", zh ? "内存不足" : "out of memory");
        return (size_t)-1;
    }
    size_t ffi_diag_count = 0;
    if (fe->sema.diag_count == 0 && fe->parse.diag_count == 0) {
        const li_target_desc *ffi_target =
            fe->cfg.target != NULL ? fe->cfg.target : li_target_default();
        li_ffi_result ffi_res;
        if (!li_ffi_validate(&fe->parse.program, ffi_target, &ffi_res)) {
            li_progress_stop(progress);
            fprintf(stderr, "%s\n", zh ? "内存不足" : "out of memory");
            return (size_t)-1;
        }
        for (size_t i = 0; i < ffi_res.diag_count; i++) {
            const li_diag *d = &ffi_res.diags[i];
            print_diag(path, d->code, d->line, d->col, d->message, zh);
        }
        ffi_diag_count = ffi_res.diag_count;
        if (ffi_diag_count != 0) {
            li_progress_stop(progress);
        }
        li_ffi_result_free(&ffi_res);
    }
    return lex_diag_count + fe->parse.diag_count + fe->sema.diag_count +
           ffi_diag_count;
}

static size_t run_frontend(frontend *fe, const char *path, bool zh)
{
    return run_frontend_ex(fe, path, zh, NULL, NULL);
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

typedef struct {
    const char *target_triple;
    const char *profile;
    const char *panic;
    bool panic_explicit;
    bool test;
    bool proc_macro;
    const char *features[64];
    size_t feature_count;
} cfg_cli_options;

static void cfg_cli_init(cfg_cli_options *o)
{
    memset(o, 0, sizeof(*o));
    o->profile = "debug";
    o->panic = "unwind";
    o->panic_explicit = false;
}

/* 中文：解析 @cfg 相关的显式构建配置选项；返回是否匹配。 */
/* English: Parse explicit build-configuration options for @cfg; returns whether an option matched. */
static bool parse_cfg_cli(cfg_cli_options *o, int argc, char **argv, int *idx)
{
    const char *a = argv[*idx];
    if (strcmp(a, "--target") == 0 && *idx + 1 < argc) {
        o->target_triple = argv[++(*idx)];
        return true;
    }
    if (strcmp(a, "--cfg-feature") == 0 && *idx + 1 < argc) {
        const char *f = argv[++(*idx)];
        if (o->feature_count >= sizeof(o->features) / sizeof(o->features[0])) {
            fprintf(stderr, "too many --cfg-feature options\n");
            return false;
        }
        o->features[o->feature_count++] = f;
        return true;
    }
    if (strcmp(a, "--profile") == 0 && *idx + 1 < argc) {
        o->profile = argv[++(*idx)];
        return true;
    }
    if (strcmp(a, "--panic") == 0 && *idx + 1 < argc) {
        o->panic = argv[++(*idx)];
        o->panic_explicit = true;
        return true;
    }
    if (strcmp(a, "--test") == 0) {
        o->test = true;
        return true;
    }
    if (strcmp(a, "--proc-macro") == 0) {
        o->proc_macro = true;
        return true;
    }
    return false;
}

static bool build_cfg_config(const cfg_cli_options *o, li_cfg_config *cfg,
                             char *err, size_t err_cap)
{
    cfg->target = o->target_triple != NULL
                      ? li_target_find(o->target_triple,
                                       strlen(o->target_triple))
                      : li_target_default();
    if (cfg->target == NULL) {
        snprintf(err, err_cap, "unknown target: %s", o->target_triple);
        return false;
    }
    cfg->features = o->features;
    cfg->feature_count = o->feature_count;
    cfg->profile = o->profile;
    cfg->panic = o->panic;
    cfg->test = o->test;
    cfg->proc_macro = o->proc_macro;
    if (!o->panic_explicit && cfg->target->features != NULL) {
        for (size_t k = 0; k < cfg->target->feature_count; k++) {
            if (strcmp(cfg->target->features[k], "bare_metal") == 0) {
                cfg->panic = "abort"; /* 中文：裸机目标强制 panic=abort（LI-TARGET-0003）。 */
                break;
            }
        }
    }
    return li_cfg_validate_target(cfg, err, err_cap);
}

static int cmd_check(int argc, char **argv)
{
    const char *lang = "en";
    const char *path = NULL;
    cfg_cli_options opts;
    cfg_cli_init(&opts);
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--lang") == 0 && i + 1 < argc) {
            lang = argv[++i];
        } else if (parse_cfg_cli(&opts, argc, argv, &i)) {
            /* 中文：显式构建配置选项已解析。 / English: explicit build-configuration option parsed. */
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
    li_cfg_config cfg;
    char cfg_err[160];
    memset(&cfg, 0, sizeof(cfg));
    if (!build_cfg_config(&opts, &cfg, cfg_err, sizeof(cfg_err))) {
        fprintf(stderr, "%s\n", cfg_err);
        return 2;
    }
    if (!li_cfg_validate_target(&cfg, cfg_err, sizeof(cfg_err))) {
        fprintf(stderr, "%s\n", cfg_err);
        return 2;
    }
    frontend fe;
    size_t diags = run_frontend_ex(&fe, path, zh, NULL, &cfg);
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

static int cmd_ffi_desc(int argc, char **argv)
{
    const char *lang = "en";
    const char *path = NULL;
    cfg_cli_options opts;
    cfg_cli_init(&opts);
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--lang") == 0 && i + 1 < argc) {
            lang = argv[++i];
        } else if (parse_cfg_cli(&opts, argc, argv, &i)) {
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
    li_cfg_config cfg;
    char cfg_err[160];
    memset(&cfg, 0, sizeof(cfg));
    if (!build_cfg_config(&opts, &cfg, cfg_err, sizeof(cfg_err)) ||
        !li_cfg_validate_target(&cfg, cfg_err, sizeof(cfg_err))) {
        fprintf(stderr, "%s\n", cfg_err);
        return 2;
    }
    frontend fe;
    size_t diags = run_frontend_ex(&fe, path, zh, NULL, &cfg);
    if (diags != 0) {
        frontend_free(&fe);
        return diags == (size_t)-1 ? 2 : 1;
    }
    li_buf desc;
    char hash_hex[17];
    bool ok = li_ffi_descriptor(&fe.parse.program, cfg.target, &desc,
                                hash_hex);
    if (ok && desc.len != 0) {
        ok = fwrite(desc.data, 1, desc.len, stdout) == desc.len;
    }
    li_buf_free(&desc);
    frontend_free(&fe);
    return ok ? 0 : 2;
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
    const char *ffi_check_path = NULL;
    bool stderr_tty = stderr_is_tty();
    bool show_progress = stderr_tty;
    bool cache_enabled = true;
    cfg_cli_options opts;
    cfg_cli_init(&opts);
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--lang") == 0 && i + 1 < argc) {
            lang = argv[++i];
        } else if (parse_cfg_cli(&opts, argc, argv, &i)) {
            /* 中文：显式构建配置选项已解析。 / English: explicit build-configuration option parsed. */
        } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            output = argv[++i];
        } else if (strcmp(argv[i], "--ffi-check") == 0 && i + 1 < argc) {
            ffi_check_path = argv[++i];
        } else if (strcmp(argv[i], "--progress") == 0) {
            show_progress = true;
        } else if (strcmp(argv[i], "--no-progress") == 0) {
            show_progress = false;
        } else if (strcmp(argv[i], "--no-cache") == 0) {
            cache_enabled = false;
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
    /* 中文：目标描述来自内置冻结表（M6）；未知三元组显式失败；描述哈希进入缓存键（目标规格 §3.4）。 */
    /* English: the target description comes from the built-in frozen table (M6); unknown triples fail explicitly; the description hash enters the cache key (targets spec §3.4). */
    li_cfg_config cfg;
    char cfg_err[160];
    memset(&cfg, 0, sizeof(cfg));
    if (!build_cfg_config(&opts, &cfg, cfg_err, sizeof(cfg_err))) {
        fprintf(stderr, "%s\n", cfg_err);
        return 2;
    }
    if (!opts.panic_explicit && cfg.target != NULL && cfg.target->features != NULL) {
        for (size_t k = 0; k < cfg.target->feature_count; k++) {
            if (strcmp(cfg.target->features[k], "bare_metal") == 0) {
                cfg.panic = "abort"; /* 中文：裸机目标强制 panic=abort（LI-TARGET-0003）。 */
                break;
            }
        }
    }
    if (!li_cfg_validate_target(&cfg, cfg_err, sizeof(cfg_err))) {
        fprintf(stderr, "%s\n", cfg_err);
        return 2;
    }
    const li_target_desc *target = cfg.target;
    bool is_aarch64 = strcmp(target->backend, "aarch64") == 0;
    bool is_riscv64 = strcmp(target->backend, "riscv64") == 0;
    bool is_armv7 = strcmp(target->backend, "armv7") == 0;
    bool is_thumbv7em = strcmp(target->backend, "thumbv7em") == 0;
    li_obj_arch arch =
        is_aarch64 ? LI_OBJ_ARCH_AARCH64
        : is_riscv64 ? LI_OBJ_ARCH_RISCV64
        : is_armv7 ? LI_OBJ_ARCH_ARMV7
        : is_thumbv7em ? LI_OBJ_ARCH_THUMBV7EM
                       : LI_OBJ_ARCH_X86_64;
    /* 中文：缓存文件 <output>.liinc 与输出同目录，属于输出写入范围；缺席或损坏时静默回退冷编译。 */
    /* English: the cache file <output>.liinc lives next to the output within the output-write scope; a missing or corrupt cache silently falls back to a cold compile. */
    char *cache_path = (char *)malloc(strlen(output) + 8);
    if (cache_path == NULL) {
        return 2;
    }
    sprintf(cache_path, "%s.liinc", output);
    uint64_t cfg_hash = li_fnv1a64((const uint8_t *)opts.profile,
                                   strlen(opts.profile));
    cfg_hash = li_fnv1a64((const uint8_t *)opts.panic, strlen(opts.panic)) ^
               (cfg_hash * 0x100000001b3ULL);
    for (size_t i = 0; i < opts.feature_count; i++) {
        cfg_hash = li_fnv1a64((const uint8_t *)opts.features[i],
                              strlen(opts.features[i])) ^
                   (cfg_hash * 0x100000001b3ULL);
    }
    cfg_hash ^= (opts.test ? 1ULL : 0ULL) | (opts.proc_macro ? 2ULL : 0ULL);
    uint64_t options_hash =
        li_fnv1a64((const uint8_t *)LI_VERSION, strlen(LI_VERSION)) ^
        (target->description_hash * 0x100000001b3ULL) ^
        ((uint64_t)LI_CODEGEN_REV * 0x9E3779B97F4A7C15ULL) ^
        (cfg_hash * 0x100000001b3ULL);
    li_cache cache;
    memset(&cache, 0, sizeof(cache));
    bool cache_loaded = false;
    if (cache_enabled) {
        cache_loaded = li_cache_load(cache_path, &cache);
    }
    bool reuse = cache_loaded && cache.options_hash == options_hash;
    li_progress progress;
    li_progress_init(&progress, stderr, show_progress, stderr_tty, zh);
    /* 中文：先计算源码哈希；源码未变且缓存有效时直接复用整图，跳过全部编译阶段。 */
    /* English: hash the source first; when the source is unchanged and the cache is valid, reuse the whole image and skip every compile stage. */
    char *src0 = NULL;
    size_t len0 = 0;
    bool have_src = read_file(path, &src0, &len0);
    uint64_t source_hash =
        have_src ? li_fnv1a64((const uint8_t *)src0, len0) : 0;
    free(src0);
    if (have_src && reuse && cache.source_hash == source_hash &&
        cache.image != NULL && cache.image_len != 0) {
        li_progress_step(&progress, 98, "写入输出", "writing output");
        bool ok = write_file(output, cache.image, cache.image_len, true);
        if (!ok) {
            li_progress_stop(&progress);
            fprintf(stderr, "%s: %s\n", output,
                    zh ? "无法写入输出文件" : "cannot write output file");
            li_cache_free(&cache);
            free(cache_path);
            return 2;
        }
        li_progress_finish(&progress, "完成", "done");
        if (show_progress) {
            fprintf(stderr, "%s\n",
                    zh ? "缓存：整图命中" : "cache: image hit");
        }
        li_cache_free(&cache);
        free(cache_path);
        return 0;
    }
    frontend fe;
    size_t diags = run_frontend_ex(&fe, path, zh, &progress, &cfg);
    if (diags != 0) {
        frontend_free(&fe);
        return diags == (size_t)-1 ? 2 : 1;
    }
    int entry_fn = fe.sema.entry_fn;
    if (entry_fn < 0 || (size_t)entry_fn >= fe.parse.program.fn_count) {
        li_progress_stop(&progress);
        fprintf(stderr, "%s\n", zh ? "缺少入口函数" : "missing entry function");
        frontend_free(&fe);
        li_cache_free(&cache);
        free(cache_path);
        return 2;
    }
    if (ffi_check_path != NULL) {
        char *expected = NULL;
        size_t expected_len = 0;
        if (!read_file(ffi_check_path, &expected, &expected_len)) {
            li_progress_stop(&progress);
            fprintf(stderr, "%s: %s\n", ffi_check_path,
                    zh ? "无法读取文件" : "cannot read file");
            frontend_free(&fe);
            li_cache_free(&cache);
            free(cache_path);
            return 2;
        }
        li_ffi_result ffi_chk;
        bool ffi_ok = li_ffi_check_descriptor(&fe.parse.program, target,
                                              expected, &ffi_chk);
        free(expected);
        for (size_t i = 0; i < ffi_chk.diag_count; i++) {
            const li_diag *d = &ffi_chk.diags[i];
            print_diag(ffi_check_path, d->code, d->line, d->col, d->message,
                       zh);
        }
        li_ffi_result_free(&ffi_chk);
        if (!ffi_ok) {
            li_progress_stop(&progress);
            frontend_free(&fe);
            li_cache_free(&cache);
            free(cache_path);
            return 1;
        }
    }
    /* 中文：IR 降低、内联与优化各自使用独立区域，前阶段可尽早整体释放；函数体 AST 与签名/类型分置，降低后即可丢弃函数体。 */
    /* English: IR lowering, inlining, and optimization each use their own arena so earlier stages can be released as a whole; function-body AST is separated from signatures/types and dropped right after lowering. */
    li_arena lower_arena;
    li_arena inline_arena;
    li_arena opt_arena;
    memset(&lower_arena, 0, sizeof(lower_arena));
    memset(&inline_arena, 0, sizeof(inline_arena));
    memset(&opt_arena, 0, sizeof(opt_arena));
    if (!li_arena_init(&lower_arena, 0) || !li_arena_init(&inline_arena, 0) ||
        !li_arena_init(&opt_arena, 0)) {
        li_progress_stop(&progress);
        li_arena_destroy(&lower_arena);
        li_arena_destroy(&inline_arena);
        li_arena_destroy(&opt_arena);
        frontend_free(&fe);
        li_cache_free(&cache);
        free(cache_path);
        return 2;
    }
    li_progress_step(&progress, 55, "IR 降低", "IR lowering");
    li_ir_module module;
    if (!li_ir_lower(&fe.parse.program, entry_fn, &lower_arena, &module) ||
        module.unsupported) {
        li_progress_stop(&progress);
        fprintf(stderr,
                "IR lowering unsupported: program uses syntax or types "
                "outside the M1 IR subset "
                "(float/char/borrow/deref/tuple/array/index/field/generics/"
                "non-i32-bool signatures)\n");
        li_arena_destroy(&lower_arena);
        li_arena_destroy(&inline_arena);
        li_arena_destroy(&opt_arena);
        frontend_free(&fe);
        li_cache_free(&cache);
        free(cache_path);
        return 2;
    }
    /* 中文：函数体 AST 已完全降低进 IR，立即释放该区域（约 240MB/100 万行），仅保留函数签名与类型信息。 */
    /* English: Function-body AST is fully lowered into IR; release that arena now (~240MB per 1M lines) and keep only signatures and types. */
    li_arena_destroy(&fe.arena);
    bool has_float = li_ir_module_has_float(&module);
    if (has_float) {
        /* 中文：含 f64 指令的函数跳过仅面向整数 IR 的内联与优化阶段。 */
        /* English: Functions containing f64 instructions skip the integer-only inlining and optimization passes. */
        li_progress_step(&progress, 65, "函数内联", "inlining");
        li_progress_step(&progress, 73, "IR 优化", "optimizing");
        li_arena_destroy(&inline_arena);
    } else {
        /* 中文：M5 默认优化顺序：先保守内联小函数，再做常量传播/折叠、分支化简与安全死代码消除。 */
        /* English: M5 default optimization order: conservatively inline small functions, then run constant propagation/folding, branch simplification, and safe dead-code elimination. */
        li_progress_step(&progress, 65, "函数内联", "inlining");
        li_inline_options inline_opts;
        li_inline_options_default(&inline_opts);
        li_ir_module inlined;
        memset(&inlined, 0, sizeof(inlined));
        if (!li_inline_module(&fe.parse.program, &module, &inline_arena,
                              &inline_opts, &inlined, NULL)) {
            li_progress_stop(&progress);
            fprintf(stderr, "%s\n", zh ? "内联优化失败" : "inlining failed");
            li_arena_destroy(&lower_arena);
            li_arena_destroy(&inline_arena);
            li_arena_destroy(&opt_arena);
            frontend_free(&fe);
            li_cache_free(&cache);
            free(cache_path);
            return 2;
        }
        module = inlined;
        li_progress_step(&progress, 73, "IR 优化", "optimizing");
        if (!li_opt_module_inplace(&module, &opt_arena, NULL)) {
            li_progress_stop(&progress);
            fprintf(stderr, "%s\n", zh ? "优化失败" : "optimization failed");
            li_arena_destroy(&lower_arena);
            li_arena_destroy(&inline_arena);
            li_arena_destroy(&opt_arena);
            frontend_free(&fe);
            li_cache_free(&cache);
            free(cache_path);
            return 2;
        }
        /* 中文：优化输出已完整复制到 opt_arena，降低与内联区域可以释放。 */
        /* English: Optimized output is fully copied into opt_arena, so lowering and inlining arenas can be freed. */
        li_arena_destroy(&lower_arena);
        li_arena_destroy(&inline_arena);
    }
    /* 中文：M4 生成路径：IR -> 自研 x86_64 对象 -> 自研启动/运行时对象 -> 自研链接器 -> 静态 ELF；不调用系统 C 工具链。 */
    /* English: M4 generation path: IR -> self-built x86_64 object -> self-built startup/runtime objects -> self-built linker -> static ELF; no system C toolchain is invoked. */
    /* 中文：缓存可用时按函数拆分对象，以“优化后 IR 哈希”复用未变函数的机器码；无缓存时走整程序对象路径。 */
    /* English: with a usable cache, split objects per function and reuse unchanged functions' machine code keyed by the optimized-IR hash; without a cache use the whole-program object path. */
    size_t fn_count = module.fn_count;
    bool split_mode =
        reuse && fn_count != 0 && !has_float &&
        !li_ffi_program_has_ffi(&fe.parse.program);
    li_object *fn_objs = NULL;
    uint8_t *need = NULL;
    uint8_t *decoded = NULL;
    size_t cache_hits = 0;
    if (split_mode) {
        fn_objs = (li_object *)calloc(fn_count, sizeof(li_object));
        need = (uint8_t *)calloc(fn_count, sizeof(uint8_t));
        decoded = (uint8_t *)calloc(fn_count, sizeof(uint8_t));
        if (fn_objs == NULL || need == NULL || decoded == NULL) {
            li_progress_stop(&progress);
            fprintf(stderr, "%s\n", zh ? "内存不足" : "out of memory");
            free(fn_objs);
            free(need);
            free(decoded);
            li_arena_destroy(&opt_arena);
            frontend_free(&fe);
            li_cache_free(&cache);
            free(cache_path);
            return 2;
        }
        for (size_t i = 0; i < fn_count; i++) {
            const li_ir_function *ifn = &module.fns[i];
            if (li_cache_find(&cache, ifn->name, ifn->name_len,
                              li_hash_ir_function(ifn), &fn_objs[i])) {
                decoded[i] = 1;
                cache_hits++;
            } else {
                need[i] = 1;
            }
        }
    }
    li_object program_obj;
    li_object startup_obj;
    li_object runtime_obj;
    li_object c_runtime_obj;
    li_object_init(&program_obj, arch);
    li_object_init(&startup_obj, arch);
    li_object_init(&runtime_obj, arch);
    li_object_init(&c_runtime_obj, arch);
    bool has_ffi = li_ffi_program_has_ffi(&fe.parse.program);
    bool is_x86_64 = !is_aarch64 && !is_riscv64 && !is_armv7 &&
                     !is_thumbv7em;
    li_image image;
    memset(&image, 0, sizeof(image));
    const li_fn *entry = &fe.parse.program.fns[entry_fn];
    char entry_sym[192];
    li_ffi_entry_symbol(entry, entry_sym, sizeof(entry_sym));
    /* 中文：PE32+/Mach-O 由 OS 加载器直接把入口 RVA 交给自研 main，返回寄存器即退出码，
     * 不注入 Linux syscall 启动对象；ELF 目标继续使用自研 _start + 最小运行时。 */
    /* English: For PE32+/Mach-O the OS loader transfers directly to the self-built main
     * entry RVA and its return register becomes the exit code; no Linux syscall startup
     * objects are injected. ELF targets keep the self-built _start + minimal runtime. */
    bool elf_abi = strcmp(target->executable_format, "elf64-static") == 0 ||
                   strcmp(target->executable_format, "elf32-static") == 0;
    li_link_format link_fmt =
        strcmp(target->executable_format, "pe32plus") == 0
            ? LI_LINK_PE32PLUS
            : strcmp(target->executable_format, "macho64-static") == 0
                  ? LI_LINK_MACHO64
                  : strcmp(target->executable_format, "elf32-static") == 0
                        ? LI_LINK_ELF32
                        : LI_LINK_ELF64;
    li_progress_step(&progress, 81, "代码生成", "code generation");
    bool built;
    if (is_armv7) {
        built = split_mode
                    ? li_armv7_codegen_objects(&fe.parse.program, &module,
                                               need, fn_objs)
                    : li_armv7_codegen_object(&fe.parse.program, &module,
                                              &program_obj);
        if (built && elf_abi) {
            built = li_armv7_runtime_objects(entry_sym, strlen(entry_sym),
                                             &startup_obj, &runtime_obj);
        }
    } else if (is_riscv64) {
        built = split_mode
                    ? li_riscv64_codegen_objects(&fe.parse.program, &module,
                                                 need, fn_objs)
                    : li_riscv64_codegen_object(&fe.parse.program, &module,
                                                &program_obj);
        if (built && elf_abi) {
            built = strcmp(target->os_family, "bare_metal") == 0
                        ? li_riscv64_runtime_objects_bare(
                              entry_sym, strlen(entry_sym), &startup_obj,
                              &runtime_obj)
                        : li_riscv64_runtime_objects(entry_sym, strlen(entry_sym),
                                                     &startup_obj,
                                                     &runtime_obj);
        }
    } else if (is_thumbv7em) {
        built = split_mode
                    ? li_thumbv7em_codegen_objects(&fe.parse.program, &module,
                                                   need, fn_objs)
                    : li_thumbv7em_codegen_object(&fe.parse.program, &module,
                                                  &program_obj);
        if (built && elf_abi) {
            built = strcmp(target->os_family, "bare_metal") == 0
                        ? li_thumbv7em_runtime_objects_bare(
                              entry_sym, strlen(entry_sym), &startup_obj,
                              &runtime_obj)
                        : li_thumbv7em_runtime_objects(entry_sym,
                                                       strlen(entry_sym),
                                                       &startup_obj,
                                                       &runtime_obj);
        }
    } else if (is_aarch64) {
        built = split_mode
                    ? li_aarch64_codegen_objects(&fe.parse.program, &module,
                                                 need, fn_objs)
                    : li_aarch64_codegen_object(&fe.parse.program, &module,
                                                &program_obj);
        if (built && elf_abi) {
            built = li_aarch64_runtime_objects(entry_sym, strlen(entry_sym),
                                               &startup_obj, &runtime_obj);
        }
    } else {
        built = split_mode
                    ? li_x86_64_codegen_objects(&fe.parse.program, &module,
                                                need, fn_objs)
                    : li_x86_64_codegen_object(&fe.parse.program, &module,
                                               &program_obj);
        if (built && elf_abi) {
            built = li_x86_64_runtime_objects_ex(
                entry_sym, strlen(entry_sym), &startup_obj, &runtime_obj,
                strcmp(target->os_family, "freebsd") == 0 ? 1u : 231u);
        }
        if (built && has_ffi) {
            built = li_x86_64_c_runtime_object(&c_runtime_obj);
        }
    }
    bool link_c_runtime = built && has_ffi && is_x86_64 && elf_abi;
    if (built) {
        li_progress_step(&progress, 93, "链接", "linking");
        if (split_mode) {
            size_t extra = (elf_abi ? 2u : 0u) + (link_c_runtime ? 1u : 0u);
            const li_object **objs = (const li_object **)malloc(
                (fn_count + extra) * sizeof(*objs));
            if (objs == NULL) {
                built = false;
            } else {
                size_t k = 0;
                if (elf_abi) {
                    objs[k++] = &startup_obj;
                }
                for (size_t i = 0; i < fn_count; i++) {
                    objs[k++] = &fn_objs[i];
                }
                if (elf_abi) {
                    objs[k++] = &runtime_obj;
                }
                if (link_c_runtime) {
                    objs[k++] = &c_runtime_obj;
                }
                built = li_link_objects_ex(objs, k, target->entry_symbol,
                                           link_fmt, &image);
                free(objs);
            }
        } else {
            if (elf_abi) {
                const li_object *objects[4] = {&startup_obj, &program_obj,
                                               &runtime_obj, &c_runtime_obj};
                built = li_link_objects_ex(objects,
                                           link_c_runtime ? 4u : 3u,
                                           target->entry_symbol, link_fmt,
                                           &image);
            } else {
                const li_object *objects[1] = {&program_obj};
                built = li_link_objects_ex(objects, 1u, target->entry_symbol,
                                           link_fmt, &image);
            }
        }
    }
    /* 中文：先保存缓存（IR 与对象此刻仍存活），再统一释放对象、IR 与前端数据。 */
    /* English: save the cache first (IR and objects are still alive here), then release objects, IR, and frontend data uniformly. */
    bool saved = false;
    if (built && cache_enabled) {
        saved = li_cache_save(cache_path, source_hash, options_hash,
                              image.data, image.size,
                              split_mode ? &module : NULL,
                              split_mode ? fn_objs : NULL);
    }
    if (split_mode) {
        for (size_t i = 0; i < fn_count; i++) {
            if (decoded[i] != 0 || need[i] != 0) {
                li_object_free(&fn_objs[i]);
            }
        }
        free(fn_objs);
        free(need);
        free(decoded);
    } else {
        li_object_free(&program_obj);
    }
    li_object_free(&startup_obj);
    li_object_free(&runtime_obj);
    li_object_free(&c_runtime_obj);
    li_arena_destroy(&opt_arena);
    frontend_free(&fe);
    bool wrote = false;
    if (built) {
        li_progress_step(&progress, 98, "写入输出", "writing output");
        wrote = write_file(output, image.data, image.size, true);
    }
    li_image_free(&image);
    if (!built) {
        li_progress_stop(&progress);
        fprintf(stderr, "%s\n", zh ? "代码生成失败" : "code generation failed");
        li_cache_free(&cache);
        free(cache_path);
        return 2;
    }
    if (!wrote) {
        li_progress_stop(&progress);
        fprintf(stderr, "%s: %s\n", output,
                zh ? "无法写入输出文件" : "cannot write output file");
        li_cache_free(&cache);
        free(cache_path);
        return 2;
    }
    li_progress_finish(&progress, "完成", "done");
    if (show_progress) {
        if (!cache_enabled) {
            fprintf(stderr, "%s\n",
                    zh ? "缓存：已禁用" : "cache: disabled");
        } else if (!saved) {
            fprintf(stderr, "%s\n",
                    zh ? "缓存：写入失败" : "cache: save failed");
        } else if (split_mode) {
            fprintf(stderr,
                    zh ? "缓存：复用 %zu/%zu 个函数\n"
                       : "cache: %zu/%zu functions reused\n",
                    cache_hits, fn_count);
        } else {
            fprintf(stderr, "%s\n",
                    zh ? "缓存：未启用（写入整图）" : "cache: image saved");
        }
    }
    li_cache_free(&cache);
    free(cache_path);
    return 0;
}

/* 中文：列出内置目标描述（三元组、Tier、后端、验证方式）。
 * English: List the built-in target descriptions (triple, tier, backend, verification). */
static int cmd_targets(void)
{
    for (size_t i = 0; i < li_target_count(); i++) {
        const li_target_desc *t = li_target_at(i);
        if (t == NULL) {
            return 2;
        }
        printf("%-32s tier=%d arch=%-12s backend=%-10s verification=%s\n",
               t->triple, t->tier, t->arch, t->backend, t->verification);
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
        printf("li %s\n", LI_VERSION);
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
    if (strcmp(argv[1], "ffi-desc") == 0) {
        return cmd_ffi_desc(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "fmt") == 0) {
        return li_cmd_fmt(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "lint") == 0) {
        return li_cmd_lint(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "doc") == 0) {
        return li_cmd_doc(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "lsp") == 0) {
        return li_cmd_lsp(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "dap") == 0) {
        return li_cmd_dap(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "bilingual-check") == 0) {
        return li_cmd_bilingual_check(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "sandbox") == 0) {
        return li_cmd_sandbox(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "manifest") == 0) {
        return li_cmd_manifest(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "lock") == 0) {
        return li_cmd_lock(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "update") == 0) {
        return li_cmd_update(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "pkg") == 0) {
        return li_cmd_pkg(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "publish") == 0) {
        return li_cmd_publish(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "install") == 0) {
        return li_cmd_install(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "keygen") == 0) {
        return li_cmd_keygen(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "site") == 0) {
        return li_cmd_site(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "audit") == 0) {
        return li_cmd_audit(argc - 2, argv + 2);
    }
    if (strcmp(argv[1], "targets") == 0) {
        return cmd_targets();
    }
    fprintf(stderr, "unknown command: %s\n", argv[1]);
    usage(stderr);
    return 2;
}
