/* 中文：仓库与包安全审计（unsafe 统计、FFI 边界、双语公开 API、权限与锁签名状态）。 */
/* English: Repository and package security audit (unsafe stats, FFI boundaries, bilingual public APIs, permissions, lock signature status). */
#include "li/tools.h"

#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static void fmt_buf(char *dst, size_t cap, const char *fmt, ...)
{
    if (cap == 0) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(dst, cap, fmt, ap);
    va_end(ap);
}

typedef struct {
    int total;
    int failed;
    int unsafe_total;
    int ffi_total;
    FILE *out;
    bool first;
    const char *root;
} audit_ctx;

static bool read_all(const char *path, char **out, size_t *len)
{
    return li_tool_read_file(path, out, len);
}

static bool dir_exists(const char *p)
{
    struct stat st;
    return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

static bool file_exists(const char *p)
{
    struct stat st;
    return stat(p, &st) == 0 && S_ISREG(st.st_mode);
}

static void extract_toml_str(const char *text, const char *key, char *out,
                             size_t cap)
{
    out[0] = '\0';
    char pat[128];
    snprintf(pat, sizeof(pat), "%s = \"", key);
    const char *p = strstr(text, pat);
    if (p == NULL) return;
    p += strlen(pat);
    const char *e = strchr(p, '"');
    if (e == NULL) return;
    size_t len = (size_t)(e - p);
    if (len >= cap) len = cap - 1;
    memcpy(out, p, len);
    out[len] = '\0';
}

static void scan_li_file(const char *path, int *unsafe_count, int *ffi_count,
                         int *pub_count, int *bilingual_count, int *iface_count)
{
    char *txt = NULL;
    size_t len = 0;
    if (!read_all(path, &txt, &len)) return;
    const char *p = txt;
    bool in_line_comment = false;
    bool in_block_comment = false;
    bool in_string = false;
    bool line_has_bilingual = false;
    bool pending_pub = false;
    while (*p) {
        char ch = *p;
        if (in_line_comment) {
            if (ch == '\n') in_line_comment = false;
            p++;
            continue;
        }
        if (in_block_comment) {
            if (ch == '*' && p[1] == '/') {
                in_block_comment = false;
                p += 2;
            } else {
                p++;
            }
            continue;
        }
        if (in_string) {
            if (ch == '\\' && p[1] != '\0') {
                p += 2;
                continue;
            }
            if (ch == '"') in_string = false;
            p++;
            continue;
        }
        if (ch == '/' && p[1] == '/') {
            in_line_comment = true;
            p += 2;
            continue;
        }
        if (ch == '/' && p[1] == '*') {
            in_block_comment = true;
            p += 2;
            continue;
        }
        if (ch == '"') {
            in_string = true;
            p++;
            continue;
        }
        if (ch == '@' && strncmp(p, "@bilingual(", 11) == 0) {
            (*bilingual_count)++;
            line_has_bilingual = true;
            p += 11;
            continue;
        }
        if (strncmp(p, "unsafe", 6) == 0 &&
            !((p[6] >= 'a' && p[6] <= 'z') || (p[6] >= 'A' && p[6] <= 'Z') ||
              (p[6] >= '0' && p[6] <= '9') || p[6] == '_')) {
            (*unsafe_count)++;
            p += 6;
            continue;
        }
        if (strncmp(p, "extern", 6) == 0 && p[6] == ' ') {
            (*ffi_count)++;
            p += 6;
            continue;
        }
        if (strncmp(p, "pub", 3) == 0 && p[3] == ' ') {
            pending_pub = true;
            p += 3;
            continue;
        }
        if (strncmp(p, "fn", 2) == 0 && p[2] == ' ') {
            if (pending_pub) {
                (*pub_count)++;
                pending_pub = false;
            }
            p += 2;
            continue;
        }
        if (strncmp(p, "impl", 4) == 0 && p[4] == ' ') {
            (*iface_count)++;
            p += 4;
            continue;
        }
        if (ch == '\n') {
            if (pending_pub) {
                /* 中文：pub 与 fn 之间通常只有属性/空白；跨行继续保留。 */
            }
            line_has_bilingual = false;
        }
        p++;
    }
    free(txt);
    (void)line_has_bilingual;
}

static void scan_tree_files(const char *dir, int *unsafe_count, int *ffi_count,
                            int *pub_count, int *bilingual_count,
                            int *iface_count)
{
    DIR *d = opendir(dir);
    if (d == NULL) return;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0 ||
            strcmp(ent->d_name, "target") == 0) {
            continue;
        }
        char full[2048];
        snprintf(full, sizeof(full), "%s/%s", dir, ent->d_name);
        struct stat st;
        if (stat(full, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            scan_tree_files(full, unsafe_count, ffi_count, pub_count,
                            bilingual_count, iface_count);
        } else if (S_ISREG(st.st_mode)) {
            size_t l = strlen(ent->d_name);
            if (l > 3 && strcmp(ent->d_name + l - 3, ".li") == 0) {
                scan_li_file(full, unsafe_count, ffi_count, pub_count,
                             bilingual_count, iface_count);
            }
        }
    }
    closedir(d);
}

static void json_escape_print(FILE *out, const char *s)
{
    for (const char *p = s; *p; p++) {
        if (*p == '"' || *p == '\\') fputc('\\', out);
        if (*p == '\n') {
            fputs("\\n", out);
        } else if (*p == '\r') {
            fputs("\\r", out);
        } else if (*p == '\t') {
            fputs("\\t", out);
        } else {
            fputc(*p, out);
        }
    }
}

static void audit_package(audit_ctx *c, const char *pkgdir)
{
    char manifest_path[2048];
    snprintf(manifest_path, sizeof(manifest_path), "%s/li.toml", pkgdir);
    char *mf = NULL;
    size_t mflen = 0;
    if (!read_all(manifest_path, &mf, &mflen)) return;
    char name[128] = "";
    char version[64] = "";
    char desc[512] = "";
    extract_toml_str(mf, "name", name, sizeof(name));
    extract_toml_str(mf, "version", version, sizeof(version));
    extract_toml_str(mf, "description", desc, sizeof(desc));
    free(mf);

    int unsafe_count = 0;
    int ffi_count = 0;
    int pub_count = 0;
    int bilingual_count = 0;
    int iface_count = 0;
    char srcdir[2048];
    snprintf(srcdir, sizeof(srcdir), "%s/src", pkgdir);
    if (dir_exists(srcdir)) {
        scan_tree_files(srcdir, &unsafe_count, &ffi_count, &pub_count,
                        &bilingual_count, &iface_count);
    }
    char buildli[2048];
    snprintf(buildli, sizeof(buildli), "%s/build.li", pkgdir);
    if (file_exists(buildli)) {
        scan_li_file(buildli, &unsafe_count, &ffi_count, &pub_count,
                     &bilingual_count, &iface_count);
    }
    char zh[2048], en[2048];
    snprintf(zh, sizeof(zh), "%s/docs/zh-CN.md", pkgdir);
    snprintf(en, sizeof(en), "%s/docs/en.md", pkgdir);
    bool docs_zh = file_exists(zh);
    bool docs_en = file_exists(en);
    if (!docs_zh) {
        snprintf(zh, sizeof(zh), "%s/docs/zh-CN/index.md", pkgdir);
        docs_zh = file_exists(zh);
    }
    if (!docs_en) {
        snprintf(en, sizeof(en), "%s/docs/en/index.md", pkgdir);
        docs_en = file_exists(en);
    }
    char lockpath[2048];
    snprintf(lockpath, sizeof(lockpath), "%s/li.lock", pkgdir);
    bool lock_present = file_exists(lockpath);
    bool lock_signed = false;
    if (lock_present) {
        char *lock = li_tool_read_file_c(lockpath);
        if (lock != NULL) {
            lock_signed = strstr(lock, "lock-signature = \"") != NULL &&
                          strstr(lock, "lock-pubkey = \"") != NULL;
            free(lock);
        }
    }
    bool ok = docs_zh && docs_en && (pub_count == 0 ||
                                     bilingual_count >= pub_count);
    if (!ok) c->failed++;
    c->total++;
    c->unsafe_total += unsafe_count;
    c->ffi_total += ffi_count;
    char relpath[1200];
    const char *rp = pkgdir;
    size_t rl = strlen(c->root);
    if (strncmp(pkgdir, c->root, rl) == 0 && pkgdir[rl] == '/') {
        rp = pkgdir + rl + 1;
    }
    snprintf(relpath, sizeof(relpath), "%s", rp);
    FILE *out = c->out;
    if (!c->first) fputs(",\n", out);
    c->first = false;
    fputs("    {\"name\":\"", out);
    json_escape_print(out, name);
    fputs("\",\"version\":\"", out);
    json_escape_print(out, version);
    fputs("\",\"path\":\"", out);
    json_escape_print(out, relpath);
    fprintf(out,
            "\",\"unsafe\":%d,\"ffi_boundary\":%d,\"public_api\":%d,"
            "\"bilingual_aliases\":%d,\"docs_zh\":%s,\"docs_en\":%s,"
            "\"lock_present\":%s,\"lock_signed\":%s,\"status\":\"%s\"}",
            unsafe_count, ffi_count, pub_count, bilingual_count,
            docs_zh ? "true" : "false", docs_en ? "true" : "false",
            lock_present ? "true" : "false",
            lock_signed ? "true" : "false", ok ? "ok" : "fail");
}

static void audit_walk(audit_ctx *c, const char *dir)
{
    char mpath[2048];
    snprintf(mpath, sizeof(mpath), "%s/li.toml", dir);
    if (file_exists(mpath)) {
        char z[2048];
        snprintf(z, sizeof(z), "%s/libs", dir);
        if (!dir_exists(z)) {
            audit_package(c, dir);
        }
    }
    DIR *d = opendir(dir);
    if (d == NULL) return;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (ent->d_name[0] == '.' || strcmp(ent->d_name, "target") == 0 ||
            strcmp(ent->d_name, ".git") == 0) {
            continue;
        }
        char full[2048];
        snprintf(full, sizeof(full), "%s/%s", dir, ent->d_name);
        struct stat st;
        if (stat(full, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
        if (strcmp(ent->d_name, "store") == 0) continue;
        audit_walk(c, full);
    }
    closedir(d);
}

int li_cmd_audit(int argc, char **argv)
{
    const char *root = ".";
    const char *outfile = NULL;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--root") == 0 && i + 1 < argc) {
            root = argv[++i];
        } else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            outfile = argv[++i];
        } else {
            fprintf(stderr, "usage: li audit [--root <dir>] [--out <file>]\n");
            return 2;
        }
    }
    FILE *out = stdout;
    char tmp[2048];
    if (outfile != NULL) {
        snprintf(tmp, sizeof(tmp), "%s.tmp", outfile);
        out = fopen(tmp, "wb");
        if (out == NULL) {
            fprintf(stderr, "error: cannot write %s\n", outfile);
            return 1;
        }
    }
    audit_ctx c;
    memset(&c, 0, sizeof(c));
    c.out = out;
    c.first = true;
    c.root = root;
    fputs("{\n  \"root\":\"", out);
    json_escape_print(out, root);
    fputs("\",\n  \"packages\":[\n", out);
    /* 中文：若根目录本身是 libs 等子目录也递归查找；从 root/libs 开始避免扫描文档中的示例。 */
    char libs[2048];
    snprintf(libs, sizeof(libs), "%s/libs", root);
    if (dir_exists(libs)) {
        DIR *d = opendir(libs);
        if (d != NULL) {
            struct dirent *cat;
            while ((cat = readdir(d)) != NULL) {
                if (cat->d_name[0] == '.') continue;
                char catdir[2048];
                fmt_buf(catdir, sizeof(catdir), "%s/%s", libs, cat->d_name);
                if (!dir_exists(catdir)) continue;
                audit_walk(&c, catdir);
            }
            closedir(d);
        }
    } else {
        audit_walk(&c, root);
    }
    fprintf(out,
            "\n  ],\n  \"summary\":{\"total\":%d,\"failed\":%d,"
            "\"unsafe_total\":%d,\"ffi_total\":%d}\n}\n",
            c.total, c.failed, c.unsafe_total, c.ffi_total);
    if (outfile != NULL) {
        fclose(out);
        rename(tmp, outfile);
    }
    return c.failed == 0 && c.total > 0 ? 0 : (c.total == 0 ? 1 : 1);
}
