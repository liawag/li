#define _POSIX_C_SOURCE 200809L
/* 中文：文档站点双语生成（li site --out <dir>）与链接/配对检查（--check）。 */
/* English: Bilingual documentation site generator (li site --out <dir>) and link/pair checker (--check). */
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
                mkdir(tmp, 0755);
                *p = '/';
            }
        }
        mkdir(tmp, 0755);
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
    char **paths;
    int count;
} path_list;

static void pl_add(path_list *pl, const char *rel)
{
    char **grown = (char **)realloc(pl->paths,
                                    (size_t)(pl->count + 1) * sizeof(char *));
    if (grown == NULL) return;
    pl->paths = grown;
    pl->paths[pl->count++] = strdup(rel);
}

static void pl_walk(const char *base, const char *rel, path_list *pl)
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
        if (S_ISDIR(st.st_mode)) pl_walk(base, child, pl);
        else if (S_ISREG(st.st_mode)) pl_add(pl, child);
    }
    closedir(d);
}

static int cmp_paths(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static bool pl_has(path_list *pl, const char *rel)
{
    for (int i = 0; i < pl->count; i++) {
        if (strcmp(pl->paths[i], rel) == 0) return true;
    }
    return false;
}

static void check_pair_tree(site_ctx *c, const char *zh_dir, const char *en_dir)
{
    path_list zh = {NULL, 0};
    path_list en = {NULL, 0};
    pl_walk(zh_dir, "", &zh);
    pl_walk(en_dir, "", &en);
    if (zh.count > 1) qsort(zh.paths, (size_t)zh.count, sizeof(char *), cmp_paths);
    if (en.count > 1) qsort(en.paths, (size_t)en.count, sizeof(char *), cmp_paths);
    for (int i = 0; i < zh.count; i++) {
        if (!has_suffix(zh.paths[i], ".md")) continue;
        if (!pl_has(&en, zh.paths[i])) {
            char full[2048];
            snprintf(full, sizeof(full), "%s/%s", zh_dir, zh.paths[i]);
            site_fail(c, full, "missing English counterpart:", zh.paths[i]);
        }
    }
    for (int i = 0; i < en.count; i++) {
        if (!has_suffix(en.paths[i], ".md")) continue;
        if (!pl_has(&zh, en.paths[i])) {
            char full[2048];
            snprintf(full, sizeof(full), "%s/%s", en_dir, en.paths[i]);
            site_fail(c, full, "missing zh-CN counterpart:", en.paths[i]);
        }
    }
    for (int i = 0; i < zh.count; i++) free(zh.paths[i]);
    for (int i = 0; i < en.count; i++) free(en.paths[i]);
    free(zh.paths);
    free(en.paths);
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

/* 中文：极简 Markdown 渲染：标题、代码块、段落、链接、列表。 */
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
                          const char *rel, const char *lang,
                          const char *switch_href)
{
    (void)switch_href;
    char *text = li_tool_read_file_c(src);
    if (text == NULL) return false;
    size_t l = strlen(rel);
    char base[1024];
    snprintf(base, sizeof(base), "%s", rel);
    if (l >= 3) base[l - 3] = '\0';
    int depth = 0;
    for (const char *q = base; *q; q++) {
        if (*q == '/') depth++;
    }
    char computed_switch[1400];
    size_t used = 0;
    for (int i = 0; i <= depth && used + 4 < sizeof(computed_switch); i++) {
        memcpy(computed_switch + used, "../", 3);
        used += 3;
    }
    snprintf(computed_switch + used, sizeof(computed_switch) - used,
             "%s/%s.html", strcmp(lang, "zh-CN") == 0 ? "en" : "zh-CN", base);
    char mdpath[2048];
    char htmlpath[2048];
    snprintf(mdpath, sizeof(mdpath), "%s/%s/.md/%s.md", outdir, lang, base);
    snprintf(htmlpath, sizeof(htmlpath), "%s/%s/%s.html", outdir, lang, base);
    if (!write_file_mkdir(mdpath, text, strlen(text))) {
        free(text);
        return false;
    }
    char html_dir[2048];
    snprintf(html_dir, sizeof(html_dir), "%s", htmlpath);
    char *last_slash = strrchr(html_dir, '/');
    if (last_slash != NULL) {
        *last_slash = '\0';
        for (char *q = html_dir + 1; *q; q++) {
            if (*q == '/') {
                *q = '\0';
                mkdir(html_dir, 0755);
                *q = '/';
            }
        }
        mkdir(html_dir, 0755);
    }
    char tmp[1024];
    snprintf(tmp, sizeof(tmp), "%s/%s.html.tmp", outdir, lang);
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
            lang, rel, lang[0] == 'e' ? "../en/index.html" : "../zh-CN/index.html");
    render_md(text, f, computed_switch);
    fputs("\n</main></body></html>\n", f);
    fclose(f);
    free(text);
    rename(tmp, htmlpath);
    return true;
}

static void emit_index(site_ctx *c, const char *outdir, const char *lang,
                       path_list *pages)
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
    for (int i = 0; i < pages->count; i++) {
        const char *rel = pages->paths[i];
        if (!has_suffix(rel, ".md")) continue;
        char base[1024];
        copy_str(base, sizeof(base), rel);
        size_t l = strlen(base);
        base[l - 3] = '\0';
        char href[1024];
        fmt_buf(href, sizeof(href), "%s.html", base);
        fprintf(f, "<li><a href=\"%s\">%s</a></li>\n", href, rel);
    }
    fputs("</ul></body></html>\n", f);
    fclose(f);
}

static bool generate_tree(const char *root, const char *srcdir,
                          const char *outdir, const char *lang)
{
    path_list pl = {NULL, 0};
    char fullsrc[2048];
    snprintf(fullsrc, sizeof(fullsrc), "%s/%s", root, srcdir);
    pl_walk(fullsrc, "", &pl);
    if (pl.count > 1) qsort(pl.paths, (size_t)pl.count, sizeof(char *), cmp_paths);
    for (int i = 0; i < pl.count; i++) {
        if (!has_suffix(pl.paths[i], ".md")) continue;
        char src[2400];
        snprintf(src, sizeof(src), "%s/%s", fullsrc, pl.paths[i]);
        char outbase[1300];
        snprintf(outbase, sizeof(outbase), "docs/%s", pl.paths[i]);
        if (!generate_page(src, outdir, outbase, lang, NULL)) {
            return false;
        }
    }
    for (int i = 0; i < pl.count; i++) free(pl.paths[i]);
    free(pl.paths);
    return true;
}

static void collect_page_list(const char *root, const char *srcdir,
                              const char *subdir, path_list *out)
{
    char full[2048];
    snprintf(full, sizeof(full), "%s/%s/%s", root, srcdir, subdir);
    path_list pl = {NULL, 0};
    pl_walk(full, "", &pl);
    if (pl.count > 1) qsort(pl.paths, (size_t)pl.count, sizeof(char *), cmp_paths);
    for (int i = 0; i < pl.count; i++) {
        if (!has_suffix(pl.paths[i], ".md")) continue;
        char rel[1300];
        snprintf(rel, sizeof(rel), "%s/%s", srcdir, pl.paths[i]);
        pl_add(out, rel);
    }
    for (int i = 0; i < pl.count; i++) free(pl.paths[i]);
    free(pl.paths);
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
    char zh_docs[2048], en_docs[2048], zh_spec[2048], en_spec[2048];
    snprintf(zh_docs, sizeof(zh_docs), "%s/docs/zh-CN", root);
    snprintf(en_docs, sizeof(en_docs), "%s/docs/en", root);
    snprintf(zh_spec, sizeof(zh_spec), "%s/spec/zh-CN", root);
    snprintf(en_spec, sizeof(en_spec), "%s/spec/en", root);
    check_pair_tree(&c, zh_docs, en_docs);
    check_pair_tree(&c, zh_spec, en_spec);
    walk_check_dir(&c, zh_docs);
    walk_check_dir(&c, en_docs);
    walk_check_dir(&c, zh_spec);
    walk_check_dir(&c, en_spec);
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
    path_list zh_pages = {NULL, 0};
    path_list en_pages = {NULL, 0};
    collect_page_list(root, "docs", "zh-CN", &zh_pages);
    collect_page_list(root, "docs", "en", &en_pages);
    collect_page_list(root, "spec", "zh-CN", &zh_pages);
    collect_page_list(root, "spec", "en", &en_pages);
    /* 中文：按页面前缀生成 docs 与 spec 两棵树。 */
    if (!generate_tree(root, "docs/zh-CN", outdir, "zh-CN")) {
        site_fail(&c, outdir, "failed to generate docs zh-CN", NULL);
    }
    if (!generate_tree(root, "docs/en", outdir, "en")) {
        site_fail(&c, outdir, "failed to generate docs en", NULL);
    }
    char zhs[2048], ens[2048];
    snprintf(zhs, sizeof(zhs), "%s/spec/zh-CN", root);
    snprintf(ens, sizeof(ens), "%s/spec/en", root);
    path_list zs = {NULL, 0};
    path_list es = {NULL, 0};
    pl_walk(zhs, "", &zs);
    pl_walk(ens, "", &es);
    if (zs.count > 1) qsort(zs.paths, (size_t)zs.count, sizeof(char *), cmp_paths);
    if (es.count > 1) qsort(es.paths, (size_t)es.count, sizeof(char *), cmp_paths);
    for (int i = 0; i < zs.count; i++) {
        if (!has_suffix(zs.paths[i], ".md")) continue;
        char src[2400], rel[1300], sh[1200];
        snprintf(src, sizeof(src), "%s/spec/zh-CN/%s", root, zs.paths[i]);
        snprintf(rel, sizeof(rel), "spec/%s", zs.paths[i]);
        (void)sh;
        generate_page(src, outdir, rel, "zh-CN", NULL);
    }
    for (int i = 0; i < es.count; i++) {
        if (!has_suffix(es.paths[i], ".md")) continue;
        char src[2400], rel[1300], sh[1200];
        snprintf(src, sizeof(src), "%s/spec/en/%s", root, es.paths[i]);
        snprintf(rel, sizeof(rel), "spec/%s", es.paths[i]);
        (void)sh;
        generate_page(src, outdir, rel, "en", NULL);
    }
    char zidx[1024], eidx[1024];
    snprintf(zidx, sizeof(zidx), "%s/zh-CN/index.html", outdir);
    snprintf(eidx, sizeof(eidx), "%s/en/index.html", outdir);
    zh_pages.count = 0;
    en_pages.count = 0;
    collect_page_list(root, "docs", "zh-CN", &zh_pages);
    collect_page_list(root, "spec", "zh-CN", &zh_pages);
    collect_page_list(root, "docs", "en", &en_pages);
    collect_page_list(root, "spec", "en", &en_pages);
    emit_index(&c, outdir, "zh-CN", &zh_pages);
    emit_index(&c, outdir, "en", &en_pages);
    fprintf(stdout, "site: generated %d pages under %s\n", zh_pages.count,
            outdir);
    for (int i = 0; i < zh_pages.count; i++) free(zh_pages.paths[i]);
    for (int i = 0; i < en_pages.count; i++) free(en_pages.paths[i]);
    free(zh_pages.paths);
    free(en_pages.paths);
    for (int i = 0; i < zs.count; i++) free(zs.paths[i]);
    for (int i = 0; i < es.count; i++) free(es.paths[i]);
    free(zs.paths);
    free(es.paths);
    return c.failures == 0 ? 0 : 1;
}
