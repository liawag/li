/* 中文：li 双语一致性机器检查（关键字表、公开 API 别名、诊断目录、CLI 帮助、文档注释、语言树路径）。 */
/* English: li bilingual consistency checker (keyword table, public API aliases, diagnostic catalog, CLI help, doc comments, language tree paths). */
#define _POSIX_C_SOURCE 200809L
#include "li/tools.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "li/lexer.h"

typedef struct {
    int failures;
    int passed;
    const char *root;
} bc_ctx;

static void bc_fail(bc_ctx *c, const char *path, int line, const char *code,
                    const char *fmt, const char *a, const char *b)
{
    c->failures++;
    fprintf(stderr, "%s:%d: error %s: ", path, line, code);
    fprintf(stderr, fmt, a ? a : "", b ? b : "");
    fputc('\n', stderr);
}

static void bc_ok(bc_ctx *c, const char *name)
{
    c->passed++;
    printf("ok %s\n", name);
}

static bool has_utf8_non_ascii(const char *s)
{
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p >= 0x80) {
            return true;
        }
    }
    return false;
}

static void check_keywords(bc_ctx *c)
{
    size_t n = li_keyword_pair_count();
    if (n == 0) {
        bc_fail(c, "src/lexer.c", 0, "LI-BILINGUAL-0001",
                "keyword table is empty%s%s", "", "");
        return;
    }
    bool seen[64];
    memset(seen, 0, sizeof(seen));
    for (size_t i = 0; i < n; i++) {
        const char *en = NULL;
        const char *zh = NULL;
        li_kw kind = LI_KW_AS;
        if (!li_keyword_pair_at(i, &en, &zh, &kind)) {
            bc_fail(c, "src/lexer.c", 0, "LI-BILINGUAL-0001",
                    "cannot read keyword pair %zu%s", "", "");
            continue;
        }
        if (en == NULL || en[0] == '\0' || zh == NULL || zh[0] == '\0' ||
            !has_utf8_non_ascii(zh)) {
            bc_fail(c, "src/lexer.c", 0, "LI-BILINGUAL-0001",
                    "keyword pair %zu lacks Chinese or English spelling%s",
                    "", "");
        }
        if ((size_t)kind < sizeof(seen) / sizeof(seen[0])) {
            if (seen[kind]) {
                bc_fail(c, "src/lexer.c", 0, "LI-BILINGUAL-0001",
                        "duplicate keyword id %zu%s", "", "");
            }
            seen[kind] = true;
        }
    }
    bc_ok(c, "keyword-table-pairs");
}

static char *read_text(const char *path)
{
    return li_tool_read_file_c(path);
}

static bool is_code_char(char ch)
{
    return (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '-';
}

/* 中文：从诊断目录的表格行提取错误码（| `LI-...` | 描述 |）。 */
typedef struct {
    char code[24];
    int count;
} code_count;

static int extract_codes(const char *text, code_count *codes, int cap)
{
    int n = 0;
    const char *line = text;
    while (*line) {
        const char *nl = strchr(line, '\n');
        size_t linelen = nl ? (size_t)(nl - line) : strlen(line);
        const char *p = line;
        const char *end = line + linelen;
        while (*p == ' ') p++;
        if (p < end && *p == '|') {
            const char *bar = p + 1;
            const char *next_bar = memchr(bar, '|', (size_t)(end - bar));
            if (next_bar != NULL) {
                const char *q = bar;
                while (q < end) {
                    q = memchr(q, 'L', (size_t)(end - q));
                    if (q == NULL) break;
                    if (q + 3 <= end && q[1] == 'I' && q[2] == '-') {
                        const char *s = q;
                        const char *e = q;
                        while (e < end && is_code_char(*e)) e++;
                        size_t len = (size_t)(e - s);
                        if (len >= 8 && len < 24 && e[-5] == '-' &&
                            e[-4] >= '0' && e[-4] <= '9' &&
                            e[-3] >= '0' && e[-3] <= '9' &&
                            e[-2] >= '0' && e[-2] <= '9' &&
                            e[-1] >= '0' && e[-1] <= '9') {
                            char tmp[24];
                            memcpy(tmp, s, len);
                            tmp[len] = '\0';
                            int found = -1;
                            for (int i = 0; i < n; i++) {
                                if (strcmp(codes[i].code, tmp) == 0) {
                                    found = i;
                                    break;
                                }
                            }
                            if (found >= 0) {
                                codes[found].count++;
                            } else if (n < cap) {
                                snprintf(codes[n].code, sizeof(codes[n].code),
                                         "%s", tmp);
                                codes[n].count = 1;
                                n++;
                            }
                        }
                        q = e;
                    } else {
                        q++;
                    }
                }
            }
        }
        if (nl == NULL) break;
        line = nl + 1;
    }
    return n;
}

static void check_diagnostics(bc_ctx *c)
{
    char zh_path[1024];
    char en_path[1024];
    snprintf(zh_path, sizeof(zh_path),
             "%s/docs/specification/diagnostics/codes.zh-CN.md", c->root);
    snprintf(en_path, sizeof(en_path),
             "%s/docs/specification/diagnostics/codes.en.md", c->root);
    char *zh = read_text(zh_path);
    char *en = read_text(en_path);
    if (zh == NULL || en == NULL) {
        bc_fail(c, "docs/specification/diagnostics/codes.md", 0, "LI-BILINGUAL-0004",
                "missing diagnostic catalog%s%s", "", "");
        free(zh);
        free(en);
        return;
    }
    code_count zh_codes[512];
    code_count en_codes[512];
    int zn = extract_codes(zh, zh_codes, 512);
    int enn = extract_codes(en, en_codes, 512);
    for (int i = 0; i < zn; i++) {
        bool found = false;
        for (int j = 0; j < enn; j++) {
            if (strcmp(zh_codes[i].code, en_codes[j].code) == 0) {
                found = true;
                break;
            }
        }
        if (!found) {
            bc_fail(c, en_path, 0, "LI-BILINGUAL-0004",
                    "diagnostic code %s missing from en catalog%s",
                    zh_codes[i].code, "");
        }
    }
    for (int j = 0; j < enn; j++) {
        bool found = false;
        for (int i = 0; i < zn; i++) {
            if (strcmp(en_codes[j].code, zh_codes[i].code) == 0) {
                found = true;
                break;
            }
        }
        if (!found) {
            bc_fail(c, zh_path, 0, "LI-BILINGUAL-0004",
                    "diagnostic code %s missing from zh-CN catalog%s",
                    en_codes[j].code, "");
        }
    }
    free(zh);
    free(en);
    bc_ok(c, "diagnostic-catalog-bilingual");
}

static bool list_rel(const char *base, const char *rel, char ***out,
                     int *count)
{
    char dir_path[2048];
    if (rel[0] == '\0') {
        snprintf(dir_path, sizeof(dir_path), "%s", base);
    } else {
        snprintf(dir_path, sizeof(dir_path), "%s/%s", base, rel);
    }
    DIR *d = opendir(dir_path);
    if (d == NULL) {
        return false;
    }
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
            continue;
        }
        char full[4096];
        snprintf(full, sizeof(full), "%s/%s", dir_path, ent->d_name);
        char child[2048];
        if (rel[0] == '\0') {
            snprintf(child, sizeof(child), "%s", ent->d_name);
        } else {
            snprintf(child, sizeof(child), "%s/%s", rel, ent->d_name);
        }
        struct stat st;
        if (stat(full, &st) != 0) {
            continue;
        }
        if (S_ISDIR(st.st_mode)) {
            list_rel(base, child, out, count);
        } else if (S_ISREG(st.st_mode)) {
            char **grown = realloc(*out, (size_t)(*count + 1) * sizeof(char *));
            if (grown == NULL) {
                closedir(d);
                return false;
            }
            *out = grown;
            (*out)[*count] = strdup(child);
            (*count)++;
        }
    }
    closedir(d);
    return true;
}

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static bool has_exact(char **list, int n, const char *name)
{
    for (int i = 0; i < n; i++) {
        if (strcmp(list[i], name) == 0) {
            return true;
        }
    }
    return false;
}

/* 中文：检查 docs 单树内的成对文件（README.md/README.zh-CN.md、X.en.md/X.zh-CN.md）。 */
/* English: Check paired files inside the single docs tree (README.md/README.zh-CN.md, X.en.md/X.zh-CN.md). */
static void check_tree(bc_ctx *c)
{
    char **list = NULL;
    int n = 0;
    char base[2048];
    snprintf(base, sizeof(base), "%s/docs", c->root);
    if (!list_rel(base, "", &list, &n)) {
        bc_fail(c, "docs", 0, "LI-BILINGUAL-0004",
                "documentation tree missing or unreadable: %s%s", "docs", "");
        return;
    }
    if (n > 1) qsort(list, (size_t)n, sizeof(char *), cmp_str);
    for (int i = 0; i < n; i++) {
        size_t l = strlen(list[i]);
        if (l < 4 || strcmp(list[i] + l - 3, ".md") != 0) {
            continue;
        }
        char other[2048];
        const char *name = list[i];
        const char *slash = strrchr(name, '/');
        const char *fname = slash ? slash + 1 : name;
        size_t plen = slash ? (size_t)(slash - name) + 1 : 0;
        size_t nl = strlen(fname);
        if (strcmp(fname, "README.md") == 0) {
            snprintf(other, sizeof(other), "%.*sREADME.zh-CN.md", (int)plen, name);
        } else if (strcmp(fname, "README.zh-CN.md") == 0) {
            snprintf(other, sizeof(other), "%.*sREADME.md", (int)plen, name);
        } else if (nl > 9 && strcmp(fname + nl - 9, ".zh-CN.md") == 0) {
            snprintf(other, sizeof(other), "%.*s%.*s.en.md", (int)plen, name,
                     (int)(nl - 9), fname);
        } else if (nl > 6 && strcmp(fname + nl - 6, ".en.md") == 0) {
            if (strcmp(fname, "README.en.md") == 0) {
                char full[1200];
                snprintf(full, sizeof(full), "%s/%s", base, name);
                bc_fail(c, full, 0, "LI-BILINGUAL-0004",
                        "README.en.md is forbidden%s%s", "", "");
                continue;
            }
            snprintf(other, sizeof(other), "%.*s%.*s.zh-CN.md", (int)plen, name,
                     (int)(nl - 6), fname);
        } else {
            char full[1200];
            snprintf(full, sizeof(full), "%s/%s", base, name);
            bc_fail(c, full, 0, "LI-BILINGUAL-0004",
                    "document name lacks language suffix%s%s", "", "");
            continue;
        }
        if (!has_exact(list, n, other)) {
            char full[1200];
            snprintf(full, sizeof(full), "%s/%s", base, name);
            bc_fail(c, full, 0, "LI-BILINGUAL-0004",
                    "missing counterpart %s for %s%s", other, name);
        }
    }
    for (int i = 0; i < n; i++) {
        free(list[i]);
    }
    free(list);
    if (c->failures == 0) {
        bc_ok(c, "docs-tree-pairs");
    }
}

static void check_help(bc_ctx *c)
{
    const char *help = li_cli_help_text();
    if (strstr(help, "用法") == NULL || strstr(help, "Usage") == NULL ||
        strstr(help, "English help") == NULL) {
        bc_fail(c, "src/main.c", 0, "LI-BILINGUAL-0004",
                "CLI help lacks Chinese or English section%s%s", "", "");
        return;
    }
    bc_ok(c, "cli-help-bilingual");
}

/* 中文：检查单个 li 源文件的公开 API 别名与文档注释。 */
static void check_source_file(bc_ctx *c, const char *path)
{
    char *text = read_text(path);
    if (text == NULL) {
        return;
    }
    int line_no = 0;
    int pending_doc_start = -1;
    bool doc_zh = false;
    bool doc_en = false;
    bool has_bilingual = false;
    bool pending_is_unsafe = false;
    char *save = NULL;
    char *line = strtok_r(text, "\n", &save);
    while (line != NULL) {
        line_no++;
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == ' ')) {
            line[--len] = '\0';
        }
        const char *trim = line;
        while (*trim == ' ' || *trim == '\t') {
            trim++;
        }
        if (strncmp(trim, "///", 3) == 0) {
            if (pending_doc_start < 0) {
                pending_doc_start = line_no;
                doc_zh = false;
                doc_en = false;
            }
            if (strstr(trim, "@zh-CN") != NULL) {
                doc_zh = true;
            }
            if (strstr(trim, "@en") != NULL) {
                doc_en = true;
            }
            line = strtok_r(NULL, "\n", &save);
            continue;
        }
        if (*trim == '@') {
            if (strstr(trim, "@bilingual(") != NULL) {
                has_bilingual = true;
            }
            if (strstr(trim, "@entry") != NULL ||
                strstr(trim, "@cfg") != NULL) {
                /* 其他属性不打断文档块，但 @entry 不是 API 声明。 */
            }
            line = strtok_r(NULL, "\n", &save);
            continue;
        }
        bool is_pub = false;
        bool is_fn = false;
        bool is_unsafe = false;
        const char *rest = trim;
        if (strncmp(rest, "pub ", 4) == 0) {
            is_pub = true;
            rest += 4;
        } else if (strncmp(rest, "公开 ", 7) == 0) {
            is_pub = true;
            rest += 7;
        }
        if (strncmp(rest, "unsafe ", 7) == 0) {
            is_unsafe = true;
            rest += 7;
        }
        if (strncmp(rest, "fn ", 3) == 0 || strncmp(rest, "函 ", 4) == 0) {
            is_fn = true;
        }
        if (is_pub && is_fn) {
            if (!has_bilingual) {
                bc_fail(c, path, line_no, "LI-BILINGUAL-0002",
                        "public API lacks @bilingual alias: %.60s%s", trim,
                        "");
            }
            if (!doc_zh || !doc_en) {
                bc_fail(c, path, pending_doc_start > 0 ? pending_doc_start
                                                       : line_no,
                        "LI-BILINGUAL-0004",
                        "public API docs need @zh-CN and @en: %.60s%s", trim,
                        "");
            }
            if (is_unsafe && pending_doc_start >= 0) {
                /* 重新扫描该文档块，检查安全契约标题成对出现。 */
                bool safety_zh = false;
                bool safety_en = false;
                char *scan = text;
                int ln = 0;
                while (scan < line && ln < pending_doc_start) {
                    char *nl = strchr(scan, '\n');
                    if (nl == NULL) {
                        break;
                    }
                    scan = nl + 1;
                    ln++;
                }
                while (scan < line) {
                    char *nl = strchr(scan, '\n');
                    size_t l = nl ? (size_t)(nl - scan) : strlen(scan);
                    if (strstr(scan, "# 安全契约") != NULL &&
                        (size_t)(strstr(scan, "# 安全契约") - scan) < l) {
                        safety_zh = true;
                    }
                    if (strstr(scan, "# Safety") != NULL &&
                        (size_t)(strstr(scan, "# Safety") - scan) < l) {
                        safety_en = true;
                    }
                    if (nl == NULL) {
                        break;
                    }
                    scan = nl + 1;
                }
                if (!safety_zh || !safety_en) {
                    bc_fail(c, path, pending_doc_start, "LI-BILINGUAL-0005",
                            "public unsafe API lacks bilingual safety contract%s%s",
                            "", "");
                }
            }
        }
        if (*trim != '\0' && strncmp(trim, "//", 2) != 0) {
            pending_doc_start = -1;
            doc_zh = false;
            doc_en = false;
            has_bilingual = false;
            pending_is_unsafe = false;
        }
        line = strtok_r(NULL, "\n", &save);
    }
    (void)pending_is_unsafe;
    free(text);
}

/* 中文：递归遍历 libs 下的 .li 源文件并检查所有包双语文档。 */
static void walk_libs(bc_ctx *c, const char *dir)
{
    DIR *d = opendir(dir);
    if (d == NULL) {
        return;
    }
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
            continue;
        }
        char full[2048];
        snprintf(full, sizeof(full), "%s/%s", dir, ent->d_name);
        struct stat st;
        if (stat(full, &st) != 0) {
            continue;
        }
        if (S_ISDIR(st.st_mode)) {
            walk_libs(c, full);
        } else if (S_ISREG(st.st_mode)) {
            size_t l = strlen(ent->d_name);
            if (l > 3 && strcmp(ent->d_name + l - 3, ".li") == 0) {
                /* 中文：测试与基准入口不是发布 API，不要求 @bilingual。 */
                if (strstr(full, "/tests/") == NULL &&
                    strstr(full, "/benches/") == NULL) {
                    check_source_file(c, full);
                }
            }
        }
    }
    closedir(d);
}

static void check_libs(bc_ctx *c)
{
    char libs_path[1024];
    snprintf(libs_path, sizeof(libs_path), "%s/libs", c->root);
    struct stat st;
    if (stat(libs_path, &st) != 0 || !S_ISDIR(st.st_mode)) {
        bc_fail(c, libs_path, 0, "LI-BILINGUAL-0002",
                "official library tree 'libs/' is missing%s%s", "", "");
        return;
    }
    int before = c->failures;
    walk_libs(c, libs_path);
    if (c->failures == before) {
        bc_ok(c, "public-api-aliases-and-doc-comments");
    }
}

int li_cmd_bilingual_check(int argc, char **argv)
{
    const char *root = ".";
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--root") == 0 && i + 1 < argc) {
            root = argv[++i];
        } else {
            fprintf(stderr, "usage: li bilingual-check [--root <dir>]\n");
            return 2;
        }
    }
    bc_ctx c;
    memset(&c, 0, sizeof(c));
    c.root = root;
    check_keywords(&c);
    check_diagnostics(&c);
    check_tree(&c);
    check_help(&c);
    check_libs(&c);
    printf("bilingual-check: %d passed, %d failed\n", c.passed, c.failures);
    return c.failures == 0 ? 0 : 1;
}
