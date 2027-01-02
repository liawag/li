#define _POSIX_C_SOURCE 200809L
/* 中文：文档站点双语生成（li site --out <dir>）与链接/配对检查（--check），面向单树 docs/ 布局。 */
/* English: Bilingual documentation site generator (li site --out <dir>) and link/pair checker (--check) for the single-tree docs/ layout. */
#include "li/tools.h"

#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static void copy_str(char *dst, size_t cap, const char *src)
{
    if (cap == 0) return;
    size_t n = src != NULL ? strlen(src) : 0;
    if (n >= cap) n = cap - 1;
    if (n > 0) memcpy(dst, src, n);
    dst[n] = '\0';
}

static void fmt_buf(char *dst, size_t cap, const char *fmt, ...)
{
    if (cap == 0) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(dst, cap, fmt, ap);
    va_end(ap);
}

typedef struct {
    int failures;
    int checked;
} site_ctx;

static bool write_file_mkdir(const char *path, const void *data, size_t len)
{
    char tmp[2048];
    copy_str(tmp, sizeof(tmp), path);
    char *slash = strrchr(tmp, '/');
    if (slash != NULL) {
        *slash = '\0';
        for (char *p = tmp + 1; *p; p++) {
            if (*p == '/') {
                *p = '\0';
                li_mkdir(tmp);
                *p = '/';
            }
        }
        li_mkdir(tmp);
    }
    return li_tool_write_file(path, data, len);
}

static void site_fail(site_ctx *c, const char *path, const char *msg,
                      const char *detail)
{
    c->failures++;
    fprintf(stderr, "%s: error LI-BILINGUAL-0004: %s%s%s\n", path, msg,
            detail ? " " : "", detail ? detail : "");
}

static bool has_suffix(const char *s, const char *suf)
{
    size_t l = strlen(s);
    size_t sl = strlen(suf);
    return l >= sl && strcmp(s + l - sl, suf) == 0;
}

/* 中文：分类文档文件名；返回 false 表示不是 .md 文档或命名不合规。
 * English: Classify a document file name; returns false when it is not a .md document or the name is invalid. */
static bool classify_doc(const char *name, const char **lang, char *logical,
                         size_t cap)
{
    if (!has_suffix(name, ".md")) return false;
    if (strcmp(name, "README.md") == 0) {
        *lang = "en";
        copy_str(logical, cap, "README");
        return true;
    }
    if (strcmp(name, "README.zh-CN.md") == 0) {
        *lang = "zh-CN";
        copy_str(logical, cap, "README");
        return true;
    }
    if (has_suffix(name, ".zh-CN.md")) {
        size_t n = strlen(name) - strlen(".zh-CN.md");
        if (n >= cap) n = cap - 1;
        memcpy(logical, name, n);
        logical[n] = '\0';
        *lang = "zh-CN";
        return true;
    }
    if (has_suffix(name, ".en.md")) {
        size_t n = strlen(name) - strlen(".en.md");
        if (n >= cap) n = cap - 1;
        memcpy(logical, name, n);
        logical[n] = '\0';
        *lang = "en";
        return true;
    }
    return false;
}

static void check_links(site_ctx *c, const char *path, const char *text)
{
    const char *p = text;
    while ((p = strstr(p, "](")) != NULL) {
        p += 2;
        const char *end = strchr(p, ')');
        if (end == NULL) break;
        size_t len = (size_t)(end - p);
        if (len == 0 || p[0] == '#' || p[0] == '>' ||
            strncmp(p, "http://", 7) == 0 ||
            strncmp(p, "https://", 8) == 0 ||
            strncmp(p, "mailto:", 7) == 0) {
            p = end;
            continue;
        }
        char target[1024];
        if (len >= sizeof(target)) len = sizeof(target) - 1;
        memcpy(target, p, len);
        target[len] = '\0';
        char *hash = strchr(target, '#');
        if (hash != NULL) *hash = '\0';
        char *query = strchr(target, '?');
        if (query != NULL) *query = '\0';
        if (target[0] == '\0') {
            p = end;
            continue;
        }
        c->checked++;
        char dir[1024];
        copy_str(dir, sizeof(dir), path);
        char *slash = strrchr(dir, '/');
        if (slash != NULL) *slash = '\0';
        char full[2048];
        if (target[0] == '/') {
            fmt_buf(full, sizeof(full), ".%s", target);
        } else {
            fmt_buf(full, sizeof(full), "%s/%s", dir, target);
        }
        struct stat st;
        if (stat(full, &st) != 0) {
            site_fail(c, path, "broken relative link:", target);
        }
        p = end;
    }
}

static void walk_check_dir(site_ctx *c, const char *dir)
{
    DIR *d = opendir(dir);
    if (d == NULL) return;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
            continue;
        }
        char full[2048];
        snprintf(full, sizeof(full), "%s/%s", dir, ent->d_name);
        struct stat st;
        if (stat(full, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            walk_check_dir(c, full);
        } else if (S_ISREG(st.st_mode) && has_suffix(ent->d_name, ".md")) {
            char *text = li_tool_read_file_c(full);
            if (text != NULL) {
                check_links(c, full, text);
                free(text);
            }
        }
    }
    closedir(d);
}

typedef struct {
    char *rel;      /* 相对 docs 的路径 / path relative to docs */
    char *lang;     /* en 或 zh-CN / en or zh-CN */
    char *logical;  /* 去掉语言后缀的逻辑名 / logical name without language suffix */
} doc_entry;

typedef struct {
    doc_entry *items;
    int count;
} doc_list;

static void dl_add(doc_list *dl, const char *rel, const char *lang,
                   const char *logical)
{
    doc_entry *grown = (doc_entry *)realloc(
        dl->items, (size_t)(dl->count + 1) * sizeof(doc_entry));
    if (grown == NULL) return;
    dl->items = grown;
    doc_entry *e = &dl->items[dl->count++];
    e->rel = strdup(rel);
    e->lang = strdup(lang);
    e->logical = strdup(logical);
}

static void dl_free(doc_list *dl)
{
    for (int i = 0; i < dl->count; i++) {
        free(dl->items[i].rel);
        free(dl->items[i].lang);
        free(dl->items[i].logical);
    }
    free(dl->items);
    dl->items = NULL;
    dl->count = 0;
}

static int cmp_entries(const void *a, const void *b)
{
    const doc_entry *x = (const doc_entry *)a;
    const doc_entry *y = (const doc_entry *)b;
    int c = strcmp(x->lang, y->lang);
    if (c != 0) return c;
    return strcmp(x->logical, y->logical);
}

/* 中文：递归收集 docs 树下的文档并按语言/逻辑名分类。
 * English: Recursively collect documents under the docs tree and classify them by language and logical name. */
static void collect_docs(const char *base, const char *rel, doc_list *dl)
{
    char dir[2048];
    if (rel[0] == '\0') snprintf(dir, sizeof(dir), "%s", base);
    else snprintf(dir, sizeof(dir), "%s/%s", base, rel);
    DIR *d = opendir(dir);
    if (d == NULL) return;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
            continue;
        }
        char child[2048];
        if (rel[0] == '\0') snprintf(child, sizeof(child), "%s", ent->d_name);
        else snprintf(child, sizeof(child), "%s/%s", rel, ent->d_name);
        char full[4096];
        snprintf(full, sizeof(full), "%s/%s", base, child);
        struct stat st;
        if (stat(full, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            collect_docs(base, child, dl);
            continue;
        }
        if (!S_ISREG(st.st_mode)) continue;
        const char *lang = NULL;
        char logical[1024];
        if (!classify_doc(ent->d_name, &lang, logical, sizeof(logical))) continue;
        char full_logical[1300];
        const char *slash = strrchr(child, '/');
        if (slash == NULL) {
            copy_str(full_logical, sizeof(full_logical), logical);
        } else {
            size_t plen = (size_t)(slash - child) + 1;
            if (plen >= sizeof(full_logical) - 1) plen = sizeof(full_logical) - 2;
            memcpy(full_logical, child, plen);
            full_logical[plen] = '\0';
            strncat(full_logical, logical,
                    sizeof(full_logical) - strlen(full_logical) - 1);
        }
        dl_add(dl, child, lang, full_logical);
    }
    closedir(d);
}

static bool dl_has(doc_list *dl, const char *lang, const char *logical)
{
    for (int i = 0; i < dl->count; i++) {
        if (strcmp(dl->items[i].lang, lang) == 0 &&
            strcmp(dl->items[i].logical, logical) == 0) {
            return true;
        }
    }
    return false;
}

static void check_doc_pairs(site_ctx *c, const char *docs_dir)
{
    doc_list dl = {NULL, 0};
    collect_docs(docs_dir, "", &dl);
    if (dl.count > 1) qsort(dl.items, (size_t)dl.count, sizeof(doc_entry), cmp_entries);
    for (int i = 0; i < dl.count; i++) {
        doc_entry *e = &dl.items[i];
        const char *other = strcmp(e->lang, "zh-CN") == 0 ? "en" : "zh-CN";
        if (!dl_has(&dl, other, e->logical)) {
            char full[2048];
            snprintf(full, sizeof(full), "%s/%s", docs_dir, e->rel);
            site_fail(c, full,
                      strcmp(e->lang, "zh-CN") == 0
                          ? "missing English counterpart:"
                          : "missing zh-CN counterpart:",
                      e->rel);
        }
    }
    dl_free(&dl);
}

static void html_escape(const char *s, size_t len, FILE *out)
{
    for (size_t i = 0; i < len; i++) {
        switch (s[i]) {
        case '&': fputs("&amp;", out); break;
        case '<': fputs("&lt;", out); break;
        case '>': fputs("&gt;", out); break;
        case '"': fputs("&quot;", out); break;
        default: fputc(s[i], out); break;
        }
    }
}

/* 中文：极简 Markdown 渲染：标题、代码块、段落、列表、语言切换链接。 */
/* English: Minimal Markdown rendering: headings, code blocks, paragraphs, lists, and the language switch link. */
static void render_md(const char *text, FILE *out, const char *lang_switch)
{
    const char *p = text;
    bool in_code = false;
    while (*p) {
        const char *nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        const char *line = p;
        const char *next = nl ? nl + 1 : p + len;
        if (len >= 3 && strncmp(line, "```", 3) == 0) {
            if (!in_code) {
                fputs("<pre><code>", out);
                in_code = true;
            } else {
                fputs("</code></pre>\n", out);
                in_code = false;
            }
            p = next;
            continue;
        }
        if (in_code) {
            html_escape(line, len, out);
            fputc('\n', out);
            p = next;
            continue;
        }
        if (len == 0) {
            p = next;
            continue;
        }
        if (line[0] == '#') {
            int lvl = 0;
            while (lvl < 6 && lvl < (int)len && line[lvl] == '#') lvl++;
            fprintf(out, "<h%d>", lvl);
            html_escape(line + lvl + (lvl < (int)len && line[lvl] == ' ' ? 1 : 0),
                        len - (size_t)lvl - (lvl < (int)len && line[lvl] == ' ' ? 1 : 0),
                        out);
            fprintf(out, "</h%d>\n", lvl);
        } else if (len >= 2 && line[0] == '-' && line[1] == ' ') {
            fputs("<li>", out);
            html_escape(line + 2, len - 2, out);
            fputs("</li>\n", out);
        } else {
            fputs("<p>", out);
            html_escape(line, len, out);
            fputs("</p>\n", out);
        }
        p = next;
    }
    if (in_code) fputs("</code></pre>\n", out);
    fprintf(out, "<hr><p><a href=\"%s\">切换语言 / Switch language</a></p>\n",
            lang_switch);
}

static bool generate_page(const char *src, const char *outdir,
                          const char *lang, const char *logical)
{
    char *text = li_tool_read_file_c(src);
    if (text == NULL) return false;
    int depth = 0;
    for (const char *q = logical; *q; q++) {
        if (*q == '/') depth++;
    }
    char sw[1400];
    size_t used = 0;
    for (int i = 0; i <= depth && used + 4 < sizeof(sw); i++) {
        memcpy(sw + used, "../", 3);
        used += 3;
    }
    snprintf(sw + used, sizeof(sw) - used, "%s/%s.html",
             strcmp(lang, "zh-CN") == 0 ? "en" : "zh-CN", logical);
    char mdpath[2048];
    char htmlpath[2048];
    snprintf(mdpath, sizeof(mdpath), "%s/%s/.md/%s.md", outdir, lang, logical);
    snprintf(htmlpath, sizeof(htmlpath), "%s/%s/%s.html", outdir, lang, logical);
    if (!write_file_mkdir(mdpath, text, strlen(text))) {
        free(text);
        return false;
    }
    if (!write_file_mkdir(htmlpath, "", 0)) {
        free(text);
        return false;
    }
    char tmp[2100];
    snprintf(tmp, sizeof(tmp), "%s.tmp", htmlpath);
    FILE *f = fopen(tmp, "wb");
    if (f == NULL) {
        free(text);
        return false;
    }
    fprintf(f,
            "<!DOCTYPE html><html lang=\"%s\"><head><meta charset=\"utf-8\">"
            "<title>%s</title><style>body{font-family:system-ui,sans-serif;"
            "max-width:900px;margin:2rem auto;padding:0 1rem;line-height:1.6}"
            "pre{background:#f4f4f4;padding:1rem;overflow:auto}</style></head>"
            "<body><nav><a href=\"%sindex.html\">li docs</a></nav><main>\n",
            lang, logical, lang[0] == 'e' ? "../en/" : "../zh-CN/");
    render_md(text, f, sw);
    fputs("\n</main></body></html>\n", f);
    fclose(f);
    free(text);
    rename(tmp, htmlpath);
    return true;
}

static void emit_index(site_ctx *c, const char *outdir, const char *lang,
                       doc_list *dl)
{
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s/index.html", outdir, lang);
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        site_fail(c, path, "cannot write index", NULL);
        return;
    }
    fprintf(f,
            "<!DOCTYPE html><html lang=\"%s\"><head><meta charset=\"utf-8\">"
            "<title>li documentation (%s)</title></head><body><h1>li "
            "documentation / 文档站点</h1><p><a href=\"%sindex.html\">"
            "Switch language / 切换语言</a></p><ul>\n",
            lang, lang, strcmp(lang, "zh-CN") == 0 ? "../en/" : "../zh-CN/");
    for (int i = 0; i < dl->count; i++) {
        doc_entry *e = &dl->items[i];
        if (strcmp(e->lang, lang) != 0) continue;
        fprintf(f, "<li><a href=\"%s.html\">%s.md</a></li>\n", e->logical,
                e->logical);
    }
    fputs("</ul></body></html>\n", f);
    fclose(f);
}

int li_cmd_site(int argc, char **argv)
{
    const char *root = ".";
    const char *outdir = NULL;
    bool check = false;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            outdir = argv[++i];
        } else if (strcmp(argv[i], "--check") == 0) {
            check = true;
        } else if (strcmp(argv[i], "--root") == 0 && i + 1 < argc) {
            root = argv[++i];
        } else {
            fprintf(stderr, "usage: li site --out <dir> | --check [--root <dir>]\n");
            return 2;
        }
    }
    site_ctx c;
    memset(&c, 0, sizeof(c));
    char docs[2048];
    snprintf(docs, sizeof(docs), "%s/docs", root);
    check_doc_pairs(&c, docs);
    walk_check_dir(&c, docs);
    char libs[2048];
    snprintf(libs, sizeof(libs), "%s/libs", root);
    walk_check_dir(&c, libs);
    if (check && outdir == NULL) {
        printf("site-check: %d links checked, %d errors\n", c.checked,
               c.failures);
        return c.failures == 0 ? 0 : 1;
    }
    if (outdir == NULL) {
        fprintf(stderr, "usage: li site --out <dir> | --check\n");
        return 2;
    }
    doc_list dl = {NULL, 0};
    collect_docs(docs, "", &dl);
    if (dl.count > 1) qsort(dl.items, (size_t)dl.count, sizeof(doc_entry), cmp_entries);
    int zh_pages = 0;
    for (int i = 0; i < dl.count; i++) {
        doc_entry *e = &dl.items[i];
        char src[2400];
        snprintf(src, sizeof(src), "%s/%s", docs, e->rel);
        if (!generate_page(src, outdir, e->lang, e->logical)) {
            site_fail(&c, src, "failed to generate page", e->rel);
        }
        if (strcmp(e->lang, "zh-CN") == 0) zh_pages++;
    }
    emit_index(&c, outdir, "zh-CN", &dl);
    emit_index(&c, outdir, "en", &dl);
    fprintf(stdout, "site: generated %d pages under %s\n", zh_pages, outdir);
    dl_free(&dl);
    return c.failures == 0 ? 0 : 1;
}
