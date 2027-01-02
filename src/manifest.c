/* 中文：M9 清单、锁文件、内容寻址包管理与签名命令实现。 */
/* English: M9 manifest, lockfile, content-addressed package management, and signing commands. */
#define _GNU_SOURCE
#include "li/tools.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#ifndef _WIN32
#include <sys/wait.h>
#endif
#include <time.h>
#include <unistd.h>
#ifdef _WIN32
#include <process.h>
#include <io.h>
#endif

#include "li/crypto.h"
#include "li/sandbox.h"

#define MF_MAX_ITEMS 64
#define MF_STR 256

static void copy_str(char *dst, size_t cap, const char *src)
{
    if (cap == 0) return;
    size_t n = src != NULL ? strlen(src) : 0;
    if (n >= cap) n = cap - 1;
    if (n > 0) memcpy(dst, src, n);
    dst[n] = '\0';
}

static void append_str(char *dst, size_t cap, const char *src)
{
    if (cap == 0) return;
    size_t n = strlen(dst);
    if (n + 1 >= cap) return;
    copy_str(dst + n, cap - n, src);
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
    char name[MF_STR];
    char version[64];
    char source[1024];
    char checksum[128];
    char features[512];
    bool optional;
} mf_dep;

typedef struct {
    char name[MF_STR];
    char path[512];
    bool has_path;
} mf_target;

typedef struct {
    char key[MF_STR];
    char value[512];
} mf_kv;

typedef struct {
    char name[128];
    char version[32];
    char edition[32];
    char license[128];
    char description[512];
    char description_zh[512];
    char readme[512];
    char lib_name[MF_STR];
    char lib_path[512];
    bool has_lib;
    mf_target bins[MF_MAX_ITEMS];
    int bin_count;
    char build_script[512];
    bool has_build;
    mf_dep deps[MF_MAX_ITEMS];
    int dep_count;
    mf_dep dev_deps[MF_MAX_ITEMS];
    int dev_dep_count;
    mf_dep build_deps[MF_MAX_ITEMS];
    int build_dep_count;
    char features[MF_MAX_ITEMS][512];
    int feature_count;
    bool perm_read;
    bool perm_write;
    bool perm_exec;
    bool perm_network;
    bool perm_env;
    bool bperm_read;
    bool bperm_write;
    bool bperm_exec;
    bool bperm_network;
    bool bperm_env;
    char workspace_members[16][512];
    int workspace_count;
    char root[1024];
} manifest;

typedef struct {
    int line;
    char code[24];
    char message[256];
} mf_diag;

static void set_diag(mf_diag *d, int line, const char *code, const char *fmt,
                     ...)
{
    if (d->line != 0 || d->code[0] != '\0') {
        return;
    }
    d->line = line;
    snprintf(d->code, sizeof(d->code), "%s", code);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(d->message, sizeof(d->message), fmt, ap);
    va_end(ap);
}

typedef struct mf_val {
    int kind; /* 0 string, 1 int, 2 bool, 3 array, 4 table */
    char str[512];
    long long integer;
    bool boolean;
    struct mf_val *items;
    int item_count;
    char **keys;
    struct mf_val **vals;
} mf_val;

typedef struct {
    const char *p;
    int line;
    mf_diag *diag;
} val_parser;

static void val_free(mf_val *v);

static void val_skip_ws(val_parser *vp)
{
    while (*vp->p == ' ' || *vp->p == '\t') {
        vp->p++;
    }
}

static bool val_parse(val_parser *vp, mf_val **out);

static bool val_parse_string(val_parser *vp, mf_val *v)
{
    char quote = *vp->p++;
    size_t len = 0;
    while (*vp->p != '\0' && *vp->p != quote) {
        char ch = *vp->p++;
        if (quote == '"' && ch == '\\') {
            char e = *vp->p++;
            if (e == 'n') ch = '\n';
            else if (e == 't') ch = '\t';
            else if (e == '"') ch = '"';
            else if (e == '\\') ch = '\\';
            else {
                set_diag(vp->diag, vp->line, "LI-MANIFEST-0001",
                         "unsupported string escape");
                return false;
            }
        }
        if (len + 1 >= sizeof(v->str)) {
            set_diag(vp->diag, vp->line, "LI-MANIFEST-0003",
                     "string value too long");
            return false;
        }
        v->str[len++] = ch;
    }
    if (*vp->p != quote) {
        set_diag(vp->diag, vp->line, "LI-MANIFEST-0001",
                 "unterminated string");
        return false;
    }
    vp->p++;
    v->str[len] = '\0';
    v->kind = 0;
    return true;
}

static bool val_parse_array(val_parser *vp, mf_val *v)
{
    vp->p++;
    v->kind = 3;
    v->item_count = 0;
    v->items = NULL;
    for (;;) {
        val_skip_ws(vp);
        if (*vp->p == ']') {
            vp->p++;
            return true;
        }
        mf_val *item = NULL;
        if (!val_parse(vp, &item)) {
            val_free(item);
            return false;
        }
        mf_val *grown = (mf_val *)realloc(
            v->items, (size_t)(v->item_count + 1) * sizeof(mf_val));
        if (grown == NULL) {
            val_free(item);
            return false;
        }
        v->items = grown;
        v->items[v->item_count++] = *item;
        free(item);
        val_skip_ws(vp);
        if (*vp->p == ',') {
            vp->p++;
            continue;
        }
        if (*vp->p == ']') {
            vp->p++;
            return true;
        }
        set_diag(vp->diag, vp->line, "LI-MANIFEST-0001",
                 "expected ',' or ']' in array");
        return false;
    }
}

static bool val_parse_table(val_parser *vp, mf_val *v)
{
    vp->p++;
    v->kind = 4;
    v->keys = NULL;
    v->vals = NULL;
    v->item_count = 0;
    for (;;) {
        val_skip_ws(vp);
        if (*vp->p == '}') {
            vp->p++;
            return true;
        }
        const char *ks = vp->p;
        while ((*vp->p >= 'a' && *vp->p <= 'z') ||
               (*vp->p >= '0' && *vp->p <= '9') || *vp->p == '-' ||
               *vp->p == '_') {
            vp->p++;
        }
        size_t klen = (size_t)(vp->p - ks);
        if (klen == 0 || klen >= 128) {
            set_diag(vp->diag, vp->line, "LI-MANIFEST-0001",
                     "invalid inline table key");
            return false;
        }
        val_skip_ws(vp);
        if (*vp->p != '=') {
            set_diag(vp->diag, vp->line, "LI-MANIFEST-0001",
                     "expected '=' in inline table");
            return false;
        }
        vp->p++;
        mf_val *sub = NULL;
        if (!val_parse(vp, &sub)) {
            return false;
        }
        char **grownk = (char **)realloc(
            v->keys, (size_t)(v->item_count + 1) * sizeof(char *));
        if (grownk == NULL) {
            val_free(sub);
            return false;
        }
        v->keys = grownk;
        mf_val **grownv = (mf_val **)realloc(
            v->vals, (size_t)(v->item_count + 1) * sizeof(mf_val *));
        if (grownv == NULL) {
            val_free(sub);
            return false;
        }
        v->vals = grownv;
        char *key_copy = (char *)malloc(klen + 1);
        if (key_copy == NULL) {
            val_free(sub);
            return false;
        }
        memcpy(key_copy, ks, klen);
        key_copy[klen] = '\0';
        v->keys[v->item_count] = key_copy;
        v->vals[v->item_count] = sub;
        v->item_count++;
        val_skip_ws(vp);
        if (*vp->p == ',') {
            vp->p++;
            continue;
        }
        if (*vp->p == '}') {
            vp->p++;
            return true;
        }
        set_diag(vp->diag, vp->line, "LI-MANIFEST-0001",
                 "expected ',' or '}' in inline table");
        return false;
    }
}

static bool val_parse(val_parser *vp, mf_val **out)
{
    val_skip_ws(vp);
    if (*vp->p == '"' || *vp->p == '\'') {
        mf_val *v = (mf_val *)calloc(1, sizeof(mf_val));
        if (v == NULL) return false;
        if (!val_parse_string(vp, v)) {
            free(v);
            return false;
        }
        *out = v;
        return true;
    }
    if (*vp->p == '[') {
        mf_val *v = (mf_val *)calloc(1, sizeof(mf_val));
        if (v == NULL) return false;
        if (!val_parse_array(vp, v)) {
            free(v);
            return false;
        }
        *out = v;
        return true;
    }
    if (*vp->p == '{') {
        mf_val *v = (mf_val *)calloc(1, sizeof(mf_val));
        if (v == NULL) return false;
        if (!val_parse_table(vp, v)) {
            free(v);
            return false;
        }
        *out = v;
        return true;
    }
    const char *start = vp->p;
    while (*vp->p != '\0' && *vp->p != ',' && *vp->p != ']' &&
           *vp->p != '}' && *vp->p != ' ' && *vp->p != '\t' &&
           *vp->p != '#') {
        vp->p++;
    }
    size_t len = (size_t)(vp->p - start);
    if (len == 0) {
        set_diag(vp->diag, vp->line, "LI-MANIFEST-0001", "missing value");
        return false;
    }
    char token[256];
    if (len >= sizeof(token)) {
        len = sizeof(token) - 1;
    }
    memcpy(token, start, len);
    token[len] = '\0';
    mf_val *v = (mf_val *)calloc(1, sizeof(mf_val));
    if (v == NULL) return false;
    if (strcmp(token, "true") == 0 || strcmp(token, "false") == 0) {
        v->kind = 2;
        v->boolean = token[0] == 't';
    } else {
        char *end = NULL;
        errno = 0;
        long long iv = strtoll(token, &end, 10);
        if (errno != 0 || end == token || *end != '\0') {
            set_diag(vp->diag, vp->line, "LI-MANIFEST-0003",
                     "unsupported or invalid value '%s'", token);
            free(v);
            return false;
        }
        if (strchr(token, '.') != NULL || strchr(token, ':') != NULL) {
            set_diag(vp->diag, vp->line, "LI-MANIFEST-0003",
                     "floats and dates are not allowed in manifests");
            free(v);
            return false;
        }
        v->kind = 1;
        v->integer = iv;
    }
    *out = v;
    return true;
}

static void val_clear(mf_val *v)
{
    if (v == NULL) return;
    if (v->kind == 3) {
        for (int i = 0; i < v->item_count; i++) {
            val_clear(&v->items[i]);
        }
        free(v->items);
        v->items = NULL;
    } else if (v->kind == 4) {
        for (int i = 0; i < v->item_count; i++) {
            free(v->keys[i]);
            val_free(v->vals[i]);
        }
        free(v->keys);
        free(v->vals);
        v->keys = NULL;
        v->vals = NULL;
    }
    v->item_count = 0;
}

static void val_free(mf_val *v)
{
    if (v == NULL) return;
    val_clear(v);
    free(v);
}

static bool is_valid_utf8(const char *s, size_t len)
{
    size_t i = 0;
    while (i < len) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) {
            i++;
            continue;
        }
        int n = 0;
        if ((c & 0xE0) == 0xC0) n = 1;
        else if ((c & 0xF0) == 0xE0) n = 2;
        else if ((c & 0xF8) == 0xF0) n = 3;
        else return false;
        if (i + (size_t)n >= len) return false;
        for (int k = 1; k <= n; k++) {
            if (((unsigned char)s[i + (size_t)k] & 0xC0) != 0x80) {
                return false;
            }
        }
        i += (size_t)n + 1;
    }
    return true;
}

static void strip_comment(char *line)
{
    bool in_s = false;
    bool in_d = false;
    for (char *p = line; *p != '\0'; p++) {
        if (*p == '\\' && in_d) {
            p++;
            continue;
        }
        if (*p == '"' && !in_s) in_d = !in_d;
        else if (*p == '\'' && !in_d) in_s = !in_s;
        else if (*p == '#' && !in_s && !in_d) {
            *p = '\0';
            return;
        }
    }
}

static bool key_ok(const char *k)
{
    if (!((k[0] >= 'a' && k[0] <= 'z'))) return false;
    for (const char *p = k; *p; p++) {
        if (!((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') ||
              *p == '_' || *p == '-')) {
            return false;
        }
    }
    return true;
}

static bool known_section(const char *sec)
{
    if (strcmp(sec, "package") == 0 || strcmp(sec, "lib") == 0 ||
        strcmp(sec, "bin") == 0 || strcmp(sec, "build") == 0 ||
        strcmp(sec, "dependencies") == 0 ||
        strcmp(sec, "dev-dependencies") == 0 ||
        strcmp(sec, "build-dependencies") == 0 ||
        strcmp(sec, "features") == 0 || strcmp(sec, "workspace") == 0 ||
        strcmp(sec, "permissions") == 0 ||
        strcmp(sec, "permissions.build") == 0) {
        return true;
    }
    if (strncmp(sec, "profile.", 8) == 0 && sec[8] != '\0') {
        return true;
    }
    if (strncmp(sec, "target.", 7) == 0 &&
        strstr(sec, ".dependencies") != NULL) {
        return true;
    }
    return false;
}

static bool section_key_known(const char *sec, const char *k)
{
    if (strcmp(sec, "package") == 0) {
        static const char *keys[] = {
            "name", "version", "edition", "license", "description",
            "description-zh", "authors", "repository", "keywords",
            "categories", "readme", "links", "rust-version"};
        for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
            if (strcmp(k, keys[i]) == 0) return true;
        }
        return false;
    }
    if (strcmp(sec, "lib") == 0) {
        return strcmp(k, "name") == 0 || strcmp(k, "path") == 0 ||
               strcmp(k, "crate-type") == 0 ||
               strcmp(k, "proc-macro") == 0;
    }
    if (strcmp(sec, "bin") == 0) {
        return strcmp(k, "name") == 0 || strcmp(k, "path") == 0;
    }
    if (strcmp(sec, "build") == 0) {
        return strcmp(k, "script") == 0;
    }
    if (strcmp(sec, "workspace") == 0) {
        return strcmp(k, "members") == 0 || strcmp(k, "resolver") == 0 ||
               strcmp(k, "exclude") == 0;
    }
    if (strcmp(sec, "permissions") == 0 ||
        strcmp(sec, "permissions.build") == 0) {
        return strcmp(k, "read") == 0 || strcmp(k, "write") == 0 ||
               strcmp(k, "exec") == 0 || strcmp(k, "network") == 0 ||
               strcmp(k, "env") == 0;
    }
    if (strncmp(sec, "profile.", 8) == 0) {
        return strcmp(k, "opt") == 0 || strcmp(k, "lto") == 0 ||
               strcmp(k, "debug-info") == 0 || strcmp(k, "panic") == 0 ||
               strcmp(k, "alloc-error") == 0;
    }
    return true;
}

static bool dep_key_known(const char *k)
{
    static const char *keys[] = {
        "path", "git", "rev", "tag", "branch", "version", "index",
        "features", "optional", "default-features", "package"};
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        if (strcmp(k, keys[i]) == 0) return true;
    }
    return false;
}

static bool parse_dep_item(const char *name, const mf_val *v, mf_dep *dep,
                           mf_diag *d, int line)
{
    memset(dep, 0, sizeof(*dep));
    snprintf(dep->name, sizeof(dep->name), "%s", name);
    if (v->kind == 0) {
        snprintf(dep->source, sizeof(dep->source), "version:%s", v->str);
        return true;
    }
    if (v->kind != 4) {
        set_diag(d, line, "LI-MANIFEST-0003",
                 "dependency '%s' must be a string or inline table", name);
        return false;
    }
    int forms = 0;
    for (int i = 0; i < v->item_count; i++) {
        if (!dep_key_known(v->keys[i])) {
            set_diag(d, line, "LI-MANIFEST-0002",
                     "unknown dependency key '%s'", v->keys[i]);
            return false;
        }
    }
    const char *path = NULL;
    const char *git = NULL;
    const char *ver = NULL;
    const char *pkg = NULL;
    const char *rev = NULL;
    for (int i = 0; i < v->item_count; i++) {
        const char *k = v->keys[i];
        mf_val *w = v->vals[i];
        if (strcmp(k, "path") == 0 && w->kind == 0) path = w->str;
        else if (strcmp(k, "git") == 0 && w->kind == 0) git = w->str;
        else if (strcmp(k, "version") == 0 && w->kind == 0) ver = w->str;
        else if (strcmp(k, "package") == 0 && w->kind == 0) pkg = w->str;
        else if (strcmp(k, "rev") == 0 && w->kind == 0) rev = w->str;
        else if (strcmp(k, "optional") == 0 && w->kind == 2) dep->optional = w->boolean;
        else if (strcmp(k, "features") == 0 && w->kind == 3) {
            for (int j = 0; j < w->item_count; j++) {
                if (w->items[j].kind != 0) {
                    set_diag(d, line, "LI-MANIFEST-0003",
                             "dependency features must be strings");
                    return false;
                }
                if (dep->features[0] != '\0') append_str(dep->features, sizeof(dep->features), ",");
                append_str(dep->features, sizeof(dep->features), w->items[j].str);
            }
        } else if (strcmp(k, "features") == 0 || strcmp(k, "optional") == 0 ||
                   strcmp(k, "default-features") == 0 || strcmp(k, "index") == 0 ||
                   strcmp(k, "rev") == 0 || strcmp(k, "tag") == 0 ||
                   strcmp(k, "branch") == 0) {
            /* 中文：其他键已做基础类型检查或仅记录来源。 */
            if ((strcmp(k, "features") == 0 && w->kind != 3) ||
                ((strcmp(k, "optional") == 0 ||
                  strcmp(k, "default-features") == 0) && w->kind != 2) ||
                ((strcmp(k, "index") == 0 || strcmp(k, "rev") == 0 ||
                  strcmp(k, "tag") == 0 || strcmp(k, "branch") == 0) &&
                 w->kind != 0)) {
                set_diag(d, line, "LI-MANIFEST-0003",
                         "invalid type for dependency key '%s'", k);
                return false;
            }
        } else {
            set_diag(d, line, "LI-MANIFEST-0003",
                     "invalid dependency key '%s'", k);
            return false;
        }
    }
    if (pkg != NULL) {
        copy_str(dep->name, sizeof(dep->name), pkg);
    }
    if (path != NULL) {
        forms++;
        snprintf(dep->source, sizeof(dep->source), "path:%s", path);
    }
    if (git != NULL) {
        forms++;
        if (rev == NULL || strlen(rev) != 40) {
            set_diag(d, line, "LI-MANIFEST-0003",
                     "git dependency requires 40-hex rev");
            return false;
        }
        snprintf(dep->source, sizeof(dep->source), "git:%s", git);
    }
    if (ver != NULL) {
        forms++;
        if (path == NULL && git == NULL) {
            snprintf(dep->source, sizeof(dep->source), "version:%s", ver);
        }
    }
    if (forms == 0) {
        set_diag(d, line, "LI-MANIFEST-0003",
                 "dependency '%s' has no source (path/git/version)", name);
        return false;
    }
    return true;
}

static bool semver_ok(const char *v)
{
    int a = 0, b = 0, c = 0;
    char extra = '\0';
    if (sscanf(v, "%d.%d.%d%c", &a, &b, &c, &extra) != 3) {
        return false;
    }
    if (a < 0 || b < 0 || c < 0) return false;
    if (strchr(v, '-') != NULL) {
        /* 中文：允许预发布后缀，简单校验字符集。 */
        for (const char *p = v; *p; p++) {
            if (!((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'z') ||
                  (*p >= 'A' && *p <= 'Z') || *p == '.' || *p == '-' ||
                  *p == '+')) {
                return false;
            }
        }
    }
    return true;
}

static bool name_ok(const char *n)
{
    if (!(n[0] >= 'a' && n[0] <= 'z')) return false;
    size_t len = strlen(n);
    if (len > 64) return false;
    for (const char *p = n; *p; p++) {
        if (!((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') ||
              *p == '_' || *p == '-')) {
            return false;
        }
    }
    return true;
}

static bool path_escape(const char *p)
{
    if (p[0] == '/' || p[0] == '\\') return true;
    if (p[0] == '~') return true;
    if (p[1] == ':' && ((p[0] >= 'A' && p[0] <= 'Z') ||
                        (p[0] >= 'a' && p[0] <= 'z'))) {
        return true;
    }
    const char *q = p;
    while (*q) {
        if (q[0] == '.' && q[1] == '.' &&
            (q == p || q[-1] == '/') && (q[2] == '/' || q[2] == '\0')) {
            return true;
        }
        q++;
    }
    return false;
}

static bool join_safe(const char *root, const char *rel, char *out,
                      size_t cap)
{
    char root_real[PATH_MAX];
    if (li_realpath(root, root_real) == NULL) {
        fmt_buf(out, cap, "%s/%s", root, rel);
        return true;
    }
    if (rel[0] == '/') return false;
    char joined[PATH_MAX];
    fmt_buf(joined, sizeof(joined), "%s/%s", root_real, rel);
    char check[PATH_MAX];
    if (li_realpath(joined, check) != NULL) {
        size_t rl = strlen(root_real);
        if (strncmp(check, root_real, rl) != 0 ||
            (check[rl] != '/' && check[rl] != '\0')) {
            return false;
        }
        copy_str(out, cap, joined);
        return true;
    }
    copy_str(out, cap, joined);
    return true;
}

static bool file_exists(const char *path, bool want_dir)
{
    struct stat st;
    if (stat(path, &st) != 0) return false;
    if (want_dir) return S_ISDIR(st.st_mode);
    return S_ISREG(st.st_mode);
}

static bool parse_permission_value(const mf_val *v, bool *flag, mf_diag *d,
                                   int line)
{
    if (v->kind == 2) {
        *flag = v->boolean;
        return true;
    }
    if (v->kind == 3) {
        for (int i = 0; i < v->item_count; i++) {
            if (v->items[i].kind != 0) {
                set_diag(d, line, "LI-MANIFEST-0003",
                         "permission list entries must be strings");
                return false;
            }
        }
        *flag = v->item_count > 0;
        return true;
    }
    set_diag(d, line, "LI-MANIFEST-0003",
             "permission must be bool or string array");
    return false;
}

static bool parse_manifest_file(const char *pkgdir, const char *filename,
                                manifest *m, mf_diag *diag)
{
    memset(m, 0, sizeof(*m));
    copy_str(m->root, sizeof(m->root), pkgdir);
    char path[1400];
    fmt_buf(path, sizeof(path), "%s/%s", pkgdir, filename);
    char *text = NULL;
    size_t len = 0;
    if (!li_tool_read_file(path, &text, &len)) {
        set_diag(diag, 0, "LI-MANIFEST-0001", "cannot read %s", filename);
        return false;
    }
    if (!is_valid_utf8(text, len)) {
        set_diag(diag, 0, "LI-MANIFEST-0001", "manifest is not valid UTF-8");
        free(text);
        return false;
    }
    if (memchr(text, '\r', len) != NULL) {
        set_diag(diag, 0, "LI-MANIFEST-0001",
                 "manifest must use LF line endings");
        free(text);
        return false;
    }
    char section[128] = "";
    int section_id = 0;
    char seen[256][160];
    int seen_count = 0;
    bool has_manifest_version = false;
    long long manifest_version = 0;
    bool has_edition = false;
    char line_buf[2048];
    const char *cursor = text;
    int line_no = 0;
    bool ok = true;
    while (*cursor != '\0' && ok) {
        line_no++;
        const char *nl = strchr(cursor, '\n');
        size_t llen = nl ? (size_t)(nl - cursor) : strlen(cursor);
        if (llen >= sizeof(line_buf)) {
            set_diag(diag, line_no, "LI-MANIFEST-0001", "line too long");
            ok = false;
            break;
        }
        memcpy(line_buf, cursor, llen);
        line_buf[llen] = '\0';
        cursor = nl ? nl + 1 : cursor + llen;
        strip_comment(line_buf);
        char *line = line_buf;
        while (*line == ' ' || *line == '\t') line++;
        size_t l = strlen(line);
        while (l > 0 && (line[l - 1] == ' ' || line[l - 1] == '\t')) {
            line[--l] = '\0';
        }
        if (*line == '\0') continue;
        if (line[0] == '[') {
            if (line[1] == '[') {
                char *end = strstr(line + 2, "]]");
                if (end == NULL) {
                    set_diag(diag, line_no, "LI-MANIFEST-0001",
                             "unterminated array table header");
                    ok = false;
                    break;
                }
                *end = '\0';
                char name[128];
                snprintf(name, sizeof(name), "%s", line + 2);
                if (strcmp(name, "bin") != 0 || m->bin_count >= MF_MAX_ITEMS) {
                    if (strcmp(name, "bin") != 0) {
                        set_diag(diag, line_no, "LI-MANIFEST-0002",
                                 "unknown array table '%s'", name);
                    } else {
                        set_diag(diag, line_no, "LI-MANIFEST-0003",
                                 "too many [[bin]] targets");
                    }
                    ok = false;
                    break;
                }
                snprintf(section, sizeof(section), "bin");
                section_id++;
                m->bin_count++;
                continue;
            }
            char *end = strchr(line + 1, ']');
            if (end == NULL) {
                set_diag(diag, line_no, "LI-MANIFEST-0001",
                         "unterminated table header");
                ok = false;
                break;
            }
            *end = '\0';
            char name[160];
            copy_str(name, sizeof(name), line + 1);
            if (!known_section(name)) {
                set_diag(diag, line_no, "LI-MANIFEST-0002",
                         "unknown table '%s'", name);
                ok = false;
                break;
            }
            if (strcmp(name, "package") == 0 && m->has_lib) {
                /* ignore */
            }
            if (strcmp(name, "lib") == 0) {
                m->has_lib = true;
            }
            if (strcmp(name, "build") == 0) {
                m->has_build = true;
            }
            if (strcmp(name, "bin") != 0) {
                copy_str(section, sizeof(section), name);
                section_id++;
            }
            continue;
        }
        if (line[0] == '[') continue;
        char *eq = strchr(line, '=');
        if (eq == NULL) {
            set_diag(diag, line_no, "LI-MANIFEST-0001",
                     "expected key = value");
            ok = false;
            break;
        }
        *eq = '\0';
        char rawkey[160];
        copy_str(rawkey, sizeof(rawkey), line);
        char *key = rawkey;
        size_t kl = strlen(key);
        while (kl > 0 && (key[kl - 1] == ' ' || key[kl - 1] == '\t')) {
            key[--kl] = '\0';
        }
        if (!key_ok(key)) {
            set_diag(diag, line_no, "LI-MANIFEST-0001",
                     "invalid key syntax '%s'", key);
            ok = false;
            break;
        }
        if (*section == '\0' && strcmp(key, "manifest-version") != 0 &&
            strcmp(key, "edition") != 0) {
            set_diag(diag, line_no, "LI-MANIFEST-0002",
                     "unknown top-level key '%s'", key);
            ok = false;
            break;
        }
        if (*section != '\0' && !section_key_known(section, key)) {
            if (strcmp(section, "dependencies") == 0 ||
                strcmp(section, "dev-dependencies") == 0 ||
                strcmp(section, "build-dependencies") == 0 ||
                strcmp(section, "features") == 0) {
                /* dynamic keys allowed */
            } else {
                set_diag(diag, line_no, "LI-MANIFEST-0002",
                         "unknown key '%s' in [%s]", key, section);
                ok = false;
                break;
            }
        }
        char seen_key[320];
        snprintf(seen_key, sizeof(seen_key), "%d:%s", section_id, key);
        for (int i = 0; i < seen_count; i++) {
            if (strcmp(seen[i], seen_key) == 0) {
                set_diag(diag, line_no, "LI-MANIFEST-0001",
                         "duplicate key '%s'", key);
                ok = false;
                break;
            }
        }
        if (!ok) break;
        if (seen_count < 256) {
            copy_str(seen[seen_count], sizeof(seen[seen_count]), seen_key);
            seen_count++;
        }
        val_parser vp;
        vp.p = eq + 1;
        vp.line = line_no;
        vp.diag = diag;
        mf_val *val = NULL;
        if (!val_parse(&vp, &val)) {
            ok = false;
            break;
        }
        val_skip_ws(&vp);
        if (*vp.p != '\0') {
            set_diag(diag, line_no, "LI-MANIFEST-0001",
                     "unexpected trailing characters after value");
            val_free(val);
            ok = false;
            break;
        }
        if (*section == '\0') {
            if (strcmp(key, "manifest-version") == 0) {
                if (val->kind != 1 || val->integer != 1) {
                    set_diag(diag, line_no, "LI-MANIFEST-0003",
                             "manifest-version must be 1");
                    ok = false;
                }
                has_manifest_version = true;
                manifest_version = val->integer;
            } else if (strcmp(key, "edition") == 0) {
                if (val->kind != 0 || strcmp(val->str, "2026") != 0) {
                    set_diag(diag, line_no, "LI-MANIFEST-0003",
                             "edition must be \"2026\"");
                    ok = false;
                } else {
                    has_edition = true;
                    copy_str(m->edition, sizeof(m->edition), val->str);
                }
            }
        } else if (strcmp(section, "package") == 0) {
            if (val->kind != 0 && strcmp(key, "authors") != 0 &&
                strcmp(key, "keywords") != 0 &&
                strcmp(key, "categories") != 0) {
                set_diag(diag, line_no, "LI-MANIFEST-0003",
                         "package key '%s' expects a string", key);
                ok = false;
            } else if (strcmp(key, "name") == 0) {
                if (!name_ok(val->str)) {
                    set_diag(diag, line_no, "LI-MANIFEST-0003",
                             "invalid package name '%s'", val->str);
                    ok = false;
                }
                copy_str(m->name, sizeof(m->name), val->str);
            } else if (strcmp(key, "version") == 0) {
                if (!semver_ok(val->str)) {
                    set_diag(diag, line_no, "LI-MANIFEST-0003",
                             "invalid semantic version '%s'", val->str);
                    ok = false;
                }
                copy_str(m->version, sizeof(m->version), val->str);
            } else if (strcmp(key, "edition") == 0) {
                if (strcmp(val->str, "2026") != 0) {
                    set_diag(diag, line_no, "LI-MANIFEST-0003",
                             "edition must be \"2026\"");
                    ok = false;
                } else {
                    has_edition = true;
                    copy_str(m->edition, sizeof(m->edition), val->str);
                }
            } else if (strcmp(key, "license") == 0) {
                if (val->str[0] == '\0') {
                    set_diag(diag, line_no, "LI-MANIFEST-0003",
                             "license must not be empty");
                    ok = false;
                }
                copy_str(m->license, sizeof(m->license), val->str);
            } else if (strcmp(key, "description") == 0) {
                copy_str(m->description, sizeof(m->description), val->str);
            } else if (strcmp(key, "description-zh") == 0) {
                copy_str(m->description_zh, sizeof(m->description_zh),
                         val->str);
            } else if (strcmp(key, "readme") == 0) {
                copy_str(m->readme, sizeof(m->readme), val->str);
            }
        } else if (strcmp(section, "lib") == 0) {
            if (strcmp(key, "name") == 0 && val->kind == 0) {
                copy_str(m->lib_name, sizeof(m->lib_name), val->str);
            } else if (strcmp(key, "path") == 0 && val->kind == 0) {
                copy_str(m->lib_path, sizeof(m->lib_path), val->str);
            } else if (strcmp(key, "crate-type") == 0 && val->kind == 3) {
                for (int i = 0; i < val->item_count; i++) {
                    if (val->items[i].kind != 0 ||
                        (strcmp(val->items[i].str, "rlib") != 0 &&
                         strcmp(val->items[i].str, "staticlib") != 0 &&
                         strcmp(val->items[i].str, "cdylib") != 0 &&
                         strcmp(val->items[i].str, "proc-macro") != 0)) {
                        set_diag(diag, line_no, "LI-MANIFEST-0003",
                                 "invalid crate-type");
                        ok = false;
                    }
                }
            } else if (strcmp(key, "proc-macro") == 0 && val->kind == 2) {
                /* accepted */
            } else {
                set_diag(diag, line_no, "LI-MANIFEST-0003",
                         "invalid [lib] key value");
                ok = false;
            }
        } else if (strcmp(section, "bin") == 0) {
            mf_target *t = &m->bins[m->bin_count - 1];
            if (strcmp(key, "name") == 0 && val->kind == 0) {
                copy_str(t->name, sizeof(t->name), val->str);
            } else if (strcmp(key, "path") == 0 && val->kind == 0) {
                copy_str(t->path, sizeof(t->path), val->str);
                t->has_path = true;
            } else {
                set_diag(diag, line_no, "LI-MANIFEST-0003",
                         "invalid [[bin]] key value");
                ok = false;
            }
        } else if (strcmp(section, "build") == 0) {
            if (strcmp(key, "script") == 0 && val->kind == 0) {
                copy_str(m->build_script, sizeof(m->build_script), val->str);
            } else {
                set_diag(diag, line_no, "LI-MANIFEST-0003",
                         "invalid [build] key value");
                ok = false;
            }
        } else if (strcmp(section, "dependencies") == 0 ||
                   strcmp(section, "dev-dependencies") == 0 ||
                   strcmp(section, "build-dependencies") == 0) {
            mf_dep *arr = m->deps;
            int *cnt = &m->dep_count;
            if (strcmp(section, "dev-dependencies") == 0) {
                arr = m->dev_deps;
                cnt = &m->dev_dep_count;
            } else if (strcmp(section, "build-dependencies") == 0) {
                arr = m->build_deps;
                cnt = &m->build_dep_count;
            }
            if (!name_ok(key)) {
                set_diag(diag, line_no, "LI-MANIFEST-0003",
                         "invalid dependency name '%s'", key);
                ok = false;
            } else if (*cnt >= MF_MAX_ITEMS) {
                set_diag(diag, line_no, "LI-MANIFEST-0003",
                         "too many dependencies");
                ok = false;
            } else if (!parse_dep_item(key, val, &arr[*cnt], diag,
                                       line_no)) {
                ok = false;
            } else {
                (*cnt)++;
            }
        } else if (strcmp(section, "features") == 0) {
            if (strcmp(key, "core") == 0 || strcmp(key, "alloc") == 0 ||
                strcmp(key, "std") == 0 || strcmp(key, "exceptions") == 0 ||
                strcmp(key, "gc") == 0 || strcmp(key, "proc-macro") == 0) {
                set_diag(diag, line_no, "LI-CFG-0003",
                         "reserved feature name '%s'", key);
                ok = false;
            } else if (val->kind != 3) {
                set_diag(diag, line_no, "LI-MANIFEST-0003",
                         "feature '%s' must be an array", key);
                ok = false;
            } else {
                for (int i = 0; i < val->item_count; i++) {
                    if (val->items[i].kind != 0) {
                        set_diag(diag, line_no, "LI-MANIFEST-0003",
                                 "feature entries must be strings");
                        ok = false;
                    }
                }
                if (ok && m->feature_count < MF_MAX_ITEMS) {
                    char *slot = m->features[m->feature_count++];
                    copy_str(slot, 512, key);
                    append_str(slot, 512, "=");
                    for (int i = 0; i < val->item_count; i++) {
                        if (i > 0) append_str(slot, 512, ",");
                        append_str(slot, 512, val->items[i].str);
                    }
                }
            }
        } else if (strcmp(section, "workspace") == 0) {
            if (strcmp(key, "members") == 0 && val->kind == 3) {
                for (int i = 0; i < val->item_count &&
                                m->workspace_count < 16; i++) {
                    if (val->items[i].kind != 0) {
                        set_diag(diag, line_no, "LI-MANIFEST-0003",
                                 "workspace members must be strings");
                        ok = false;
                        break;
                    }
                    copy_str(m->workspace_members[m->workspace_count++], 512,
                             val->items[i].str);
                }
            }
        } else if (strcmp(section, "permissions") == 0 ||
                   strcmp(section, "permissions.build") == 0) {
            bool *flag = NULL;
            if (strcmp(section, "permissions") == 0) {
                if (strcmp(key, "read") == 0) flag = &m->perm_read;
                else if (strcmp(key, "write") == 0) flag = &m->perm_write;
                else if (strcmp(key, "exec") == 0) flag = &m->perm_exec;
                else if (strcmp(key, "network") == 0) flag = &m->perm_network;
                else if (strcmp(key, "env") == 0) flag = &m->perm_env;
            } else {
                if (strcmp(key, "read") == 0) flag = &m->bperm_read;
                else if (strcmp(key, "write") == 0) flag = &m->bperm_write;
                else if (strcmp(key, "exec") == 0) flag = &m->bperm_exec;
                else if (strcmp(key, "network") == 0) flag = &m->bperm_network;
                else if (strcmp(key, "env") == 0) flag = &m->bperm_env;
            }
            if (flag != NULL && !parse_permission_value(val, flag, diag,
                                                        line_no)) {
                ok = false;
            }
        } else if (strncmp(section, "profile.", 8) == 0) {
            if (strcmp(key, "opt") == 0) {
                if (val->kind != 1 || val->integer < 0 || val->integer > 3) {
                    set_diag(diag, line_no, "LI-MANIFEST-0003",
                             "profile opt must be 0..3");
                    ok = false;
                }
            } else if (strcmp(key, "lto") == 0) {
                if (val->kind != 0 ||
                    (strcmp(val->str, "off") != 0 &&
                     strcmp(val->str, "thin") != 0 &&
                     strcmp(val->str, "fat") != 0)) {
                    set_diag(diag, line_no, "LI-MANIFEST-0003",
                             "invalid lto value");
                    ok = false;
                }
            } else if (strcmp(key, "panic") == 0) {
                if (val->kind != 0 ||
                    (strcmp(val->str, "unwind") != 0 &&
                     strcmp(val->str, "abort") != 0)) {
                    set_diag(diag, line_no, "LI-MANIFEST-0003",
                             "invalid panic value");
                    ok = false;
                }
            } else if (strcmp(key, "debug-info") == 0) {
                if (val->kind != 2) {
                    set_diag(diag, line_no, "LI-MANIFEST-0003",
                             "debug-info must be bool");
                    ok = false;
                }
            } else if (strcmp(key, "alloc-error") == 0) {
                if (val->kind != 0 ||
                    (strcmp(val->str, "abort") != 0 &&
                     strcmp(val->str, "panic") != 0)) {
                    set_diag(diag, line_no, "LI-MANIFEST-0003",
                             "invalid alloc-error value");
                    ok = false;
                }
            }
        }
        val_free(val);
    }
    free(text);
    (void)manifest_version;
    if (!ok) {
        return false;
    }
    if (!has_manifest_version) {
        set_diag(diag, 1, "LI-MANIFEST-0003",
                 "missing manifest-version");
        return false;
    }
    if (!has_edition) {
        set_diag(diag, 1, "LI-MANIFEST-0003", "missing edition");
        return false;
    }
    if (m->name[0] == '\0' || m->version[0] == '\0' ||
        m->license[0] == '\0') {
        set_diag(diag, 1, "LI-MANIFEST-0003",
                 "package name, version, and license are required");
        return false;
    }
    if (!m->has_lib && m->bin_count == 0 &&
        strcmp(filename, "li.toml") == 0) {
        /* 中文：允许没有目标的库元包，但检查时至少是合法清单。 */
    }
    if (m->has_lib) {
        if (m->lib_path[0] == '\0') {
            snprintf(m->lib_path, sizeof(m->lib_path), "src/lib.li");
        }
        if (path_escape(m->lib_path)) {
            set_diag(diag, 1, "LI-MANIFEST-0004",
                     "lib path escapes package root");
            return false;
        }
        char full[1600];
        if (!join_safe(pkgdir, m->lib_path, full, sizeof(full)) ||
            !file_exists(full, false)) {
            set_diag(diag, 1, "LI-MANIFEST-0004",
                     "lib target file missing: %s", m->lib_path);
            return false;
        }
    }
    for (int i = 0; i < m->bin_count; i++) {
        mf_target *t = &m->bins[i];
        if (t->name[0] == '\0') {
            set_diag(diag, 1, "LI-MANIFEST-0003",
                     "[[bin]] requires name");
            return false;
        }
        if (!name_ok(t->name)) {
            set_diag(diag, 1, "LI-MANIFEST-0003",
                     "invalid bin name '%s'", t->name);
            return false;
        }
        if (!t->has_path) {
            fmt_buf(t->path, sizeof(t->path), "src/%s.li", t->name);
        }
        if (path_escape(t->path)) {
            set_diag(diag, 1, "LI-MANIFEST-0004",
                     "bin path escapes package root");
            return false;
        }
        char full[1600];
        if (!join_safe(pkgdir, t->path, full, sizeof(full)) ||
            !file_exists(full, false)) {
            set_diag(diag, 1, "LI-MANIFEST-0004",
                     "bin target file missing: %s", t->path);
            return false;
        }
        for (int j = 0; j < i; j++) {
            if (strcmp(m->bins[j].name, t->name) == 0) {
                set_diag(diag, 1, "LI-MANIFEST-0003",
                         "duplicate target name '%s'", t->name);
                return false;
            }
        }
    }
    if (m->build_script[0] != '\0') {
        if (path_escape(m->build_script)) {
            set_diag(diag, 1, "LI-MANIFEST-0004",
                     "build script path escapes package root");
            return false;
        }
        char full[1600];
        if (!join_safe(pkgdir, m->build_script, full, sizeof(full)) ||
            !file_exists(full, false)) {
            set_diag(diag, 1, "LI-MANIFEST-0004",
                     "build script missing: %s", m->build_script);
            return false;
        }
    } else if (m->has_build) {
        set_diag(diag, 1, "LI-MANIFEST-0003",
                 "[build] requires script");
        return false;
    }
    if (m->readme[0] != '\0') {
        if (path_escape(m->readme)) {
            set_diag(diag, 1, "LI-MANIFEST-0004",
                     "readme path escapes package root");
            return false;
        }
        char full[1600];
        if (!join_safe(pkgdir, m->readme, full, sizeof(full)) ||
            !file_exists(full, false)) {
            set_diag(diag, 1, "LI-MANIFEST-0004",
                     "readme file missing: %s", m->readme);
            return false;
        }
    }
    /* 中文：特性引用校验 LI-CFG-0002。 */
    for (int i = 0; i < m->feature_count; i++) {
        char copy[512];
        snprintf(copy, sizeof(copy), "%s", m->features[i]);
        char *eq = strchr(copy, '=');
        if (eq == NULL) continue;
        *eq = '\0';
        char *vals = eq + 1;
        char *save = NULL;
        for (char *tok = strtok_r(vals, ",", &save); tok != NULL;
             tok = strtok_r(NULL, ",", &save)) {
            if (strncmp(tok, "dep:", 4) == 0) {
                const char *dn = tok + 4;
                bool found = false;
                bool optional = false;
                for (int j = 0; j < m->dep_count; j++) {
                    if (strcmp(m->deps[j].name, dn) == 0) {
                        found = true;
                        optional = m->deps[j].optional;
                    }
                }
                if (!found || !optional) {
                    set_diag(diag, 1, "LI-CFG-0002",
                             "feature '%s' references non-optional dependency '%s'",
                             copy, dn);
                    return false;
                }
            } else if (strchr(tok, '/') != NULL) {
                char depname[128];
                const char *slash = strchr(tok, '/');
                size_t dl = (size_t)(slash - tok);
                if (dl >= sizeof(depname)) dl = sizeof(depname) - 1;
                memcpy(depname, tok, dl);
                depname[dl] = '\0';
                bool found = false;
                for (int j = 0; j < m->dep_count; j++) {
                    if (strcmp(m->deps[j].name, depname) == 0) found = true;
                }
                if (!found) {
                    set_diag(diag, 1, "LI-CFG-0002",
                             "feature '%s' references undeclared dependency '%s'",
                             copy, depname);
                    return false;
                }
            } else {
                bool found = false;
                for (int j = 0; j < m->feature_count; j++) {
                    char fn[128];
                    const char *fq = strchr(m->features[j], '=');
                    size_t fl = fq ? (size_t)(fq - m->features[j])
                                   : strlen(m->features[j]);
                    if (fl >= sizeof(fn)) fl = sizeof(fn) - 1;
                    memcpy(fn, m->features[j], fl);
                    fn[fl] = '\0';
                    if (strcmp(fn, tok) == 0) found = true;
                }
                for (int j = 0; j < m->dep_count; j++) {
                    if (strcmp(m->deps[j].name, tok) == 0 &&
                        m->deps[j].optional) {
                        found = true;
                    }
                }
                if (!found) {
                    set_diag(diag, 1, "LI-CFG-0002",
                             "feature '%s' references undeclared feature '%s'",
                             copy, tok);
                    return false;
                }
            }
        }
    }
    /* 中文：依赖路径校验。 */
    for (int i = 0; i < m->dep_count; i++) {
        if (strncmp(m->deps[i].source, "path:", 5) != 0) continue;
        const char *rel = m->deps[i].source + 5;
        if (path_escape(rel)) {
            set_diag(diag, 1, "LI-MANIFEST-0004",
                     "dependency path escapes package root: %s", rel);
            return false;
        }
        char full[1600];
        if (!join_safe(pkgdir, rel, full, sizeof(full)) ||
            !file_exists(full, true)) {
            set_diag(diag, 1, "LI-MANIFEST-0004",
                     "dependency path missing: %s", rel);
            return false;
        }
        char dep_manifest[1700];
        snprintf(dep_manifest, sizeof(dep_manifest), "%s/li.toml", full);
        if (!file_exists(dep_manifest, false)) {
            set_diag(diag, 1, "LI-MANIFEST-0004",
                     "dependency has no li.toml: %s", rel);
            return false;
        }
    }
    return true;
}

static bool parse_manifest_dir(const char *pkgdir, manifest *m, mf_diag *diag)
{
    return parse_manifest_file(pkgdir, "li.toml", m, diag);
}

static void print_diag(const char *path, mf_diag *d)
{
    fprintf(stderr, "%s:%d: error %s: %s\n", path, d->line, d->code,
            d->message);
}

int li_cmd_manifest(int argc, char **argv)
{
    if (argc < 2 || strcmp(argv[0], "check") != 0) {
        fprintf(stderr, "usage: li manifest check <pkgdir>\n");
        return 2;
    }
    const char *dir = argv[1];
    manifest m;
    mf_diag diag;
    memset(&diag, 0, sizeof(diag));
    if (!parse_manifest_dir(dir, &m, &diag)) {
        print_diag(dir, &diag);
        return 1;
    }
    printf("ok: manifest %s %s\n", m.name, m.version);
    return 0;
}

/* ---------- 通用辅助：字符串缓冲、文件树、哈希、签名密钥 ---------- */

typedef struct {
    char *data;
    size_t len;
    size_t cap;
} sbuf;

static void sb_init(sbuf *b)
{
    b->data = NULL;
    b->len = 0;
    b->cap = 0;
}

static void sb_free(sbuf *b)
{
    free(b->data);
    b->data = NULL;
    b->len = b->cap = 0;
}

static void sb_append(sbuf *b, const char *s, size_t n)
{
    if (b->len + n + 1 > b->cap) {
        size_t ncap = b->cap == 0 ? 256 : b->cap * 2;
        while (ncap < b->len + n + 1) ncap *= 2;
        char *grown = (char *)realloc(b->data, ncap);
        if (grown == NULL) return;
        b->data = grown;
        b->cap = ncap;
    }
    if (n > 0) memcpy(b->data + b->len, s, n);
    b->len += n;
    b->data[b->len] = '\0';
}

static void sb_add(sbuf *b, const char *s)
{
    sb_append(b, s, strlen(s));
}

static void sb_addf(sbuf *b, const char *fmt, ...)
{
    char tmp[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if ((size_t)n >= sizeof(tmp)) n = (int)sizeof(tmp) - 1;
    sb_append(b, tmp, (size_t)n);
}

typedef struct {
    char **paths;
    int count;
} file_list;

static void fl_add(file_list *fl, const char *rel)
{
    char **grown = (char **)realloc(fl->paths,
                                    (size_t)(fl->count + 1) * sizeof(char *));
    if (grown == NULL) return;
    fl->paths = grown;
    fl->paths[fl->count++] = strdup(rel);
}

static void fl_walk_ex(const char *base, const char *rel, file_list *fl,
                       bool skip_lock)
{
    char dir[2048];
    if (rel[0] == '\0') {
        snprintf(dir, sizeof(dir), "%s", base);
    } else {
        snprintf(dir, sizeof(dir), "%s/%s", base, rel);
    }
    DIR *d = opendir(dir);
    if (d == NULL) return;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0 ||
            strcmp(ent->d_name, ".git") == 0 ||
            strcmp(ent->d_name, "target") == 0) {
            continue;
        }
        char child[2048];
        if (rel[0] == '\0') {
            snprintf(child, sizeof(child), "%s", ent->d_name);
        } else {
            snprintf(child, sizeof(child), "%s/%s", rel, ent->d_name);
        }
        char full[4096];
        snprintf(full, sizeof(full), "%s/%s", base, child);
        struct stat st;
        if (stat(full, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            fl_walk_ex(base, child, fl, skip_lock);
        } else if (S_ISREG(st.st_mode)) {
            size_t l = strlen(child);
            if (l > 8 && strcmp(child + l - 8, ".liar") == 0) continue;
            if (l > 5 && strcmp(child + l - 5, ".liinc") == 0) continue;
            if (skip_lock && strcmp(child, "li.lock") == 0) continue;
            fl_add(fl, child);
        }
    }
    closedir(d);
}

static int cmp_path(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static void fl_free(file_list *fl)
{
    for (int i = 0; i < fl->count; i++) free(fl->paths[i]);
    free(fl->paths);
    fl->paths = NULL;
    fl->count = 0;
}

static void sha256_bytes_hex(const void *data, size_t len, char hex[65])
{
    uint8_t digest[32];
    li_sha256(data, len, digest);
    li_hex_encode(digest, 32, hex);
}

static bool sha256_file_hex(const char *path, char hex[65])
{
    char *data = NULL;
    size_t len = 0;
    if (!li_tool_read_file(path, &data, &len)) return false;
    sha256_bytes_hex(data, len, hex);
    free(data);
    return true;
}

static bool hash_package_tree(const char *dir, char hex[65])
{
    file_list fl = {NULL, 0};
    fl_walk_ex(dir, "", &fl, true);
    if (fl.count > 1) qsort(fl.paths, (size_t)fl.count, sizeof(char *), cmp_path);
    sbuf buf;
    sb_init(&buf);
    for (int i = 0; i < fl.count; i++) {
        char full[4096];
        snprintf(full, sizeof(full), "%s/%s", dir, fl.paths[i]);
        char *data = NULL;
        size_t len = 0;
        if (!li_tool_read_file(full, &data, &len)) {
            fl_free(&fl);
            sb_free(&buf);
            return false;
        }
        sb_add(&buf, fl.paths[i]);
        sb_add(&buf, "\n");
        sb_addf(&buf, "%zu\n", len);
        sb_append(&buf, data, len);
        free(data);
    }
    sha256_bytes_hex(buf.data ? buf.data : "", buf.len, hex);
    sb_free(&buf);
    fl_free(&fl);
    return true;
}

static void target_desc_hash(char out[80])
{
    char hex[65];
    sha256_bytes_hex("li-target-desc-v1:x86_64-unknown-linux-gnu", 40, hex);
    snprintf(out, 80, "sha256:%s", hex);
}

static void perm_summary(const manifest *m, bool build_perm, char *out,
                         size_t cap)
{
    bool r = build_perm ? m->bperm_read : m->perm_read;
    bool w = build_perm ? m->bperm_write : m->perm_write;
    bool x = build_perm ? m->bperm_exec : m->perm_exec;
    bool n = build_perm ? m->bperm_network : m->perm_network;
    bool e = build_perm ? m->bperm_env : m->perm_env;
    out[0] = '\0';
    if (r) strcat(out, "\"read\"");
    if (w) {
        if (out[0]) strcat(out, ", ");
        strcat(out, "\"write\"");
    }
    if (x) {
        if (out[0]) strcat(out, ", ");
        strcat(out, "\"exec\"");
    }
    if (n) {
        if (out[0]) strcat(out, ", ");
        strcat(out, "\"network\"");
    }
    if (e) {
        if (out[0]) strcat(out, ", ");
        strcat(out, "\"env\"");
    }
    (void)cap;
}

static bool load_seed(const char *path, uint8_t seed[32])
{
    char *txt = li_tool_read_file_c(path);
    if (txt == NULL) return false;
    size_t len = strlen(txt);
    while (len > 0 && (txt[len - 1] == '\n' || txt[len - 1] == '\r' ||
                       txt[len - 1] == ' ')) {
        txt[--len] = '\0';
    }
    bool ok = len >= 64 && li_hex_decode(txt, seed, 32);
    free(txt);
    return ok;
}

static bool load_pubkey(const char *path, uint8_t pk[32])
{
    char *txt = li_tool_read_file_c(path);
    if (txt == NULL) return false;
    size_t len = strlen(txt);
    while (len > 0 && (txt[len - 1] == '\n' || txt[len - 1] == '\r' ||
                       txt[len - 1] == ' ')) {
        txt[--len] = '\0';
    }
    bool ok = len >= 64 && li_hex_decode(txt, pk, 32);
    free(txt);
    return ok;
}

static bool write_file_mkdirs(const char *path, const void *data, size_t len)
{
    char tmp[2048];
    snprintf(tmp, sizeof(tmp), "%s", path);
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

/* ---------- 锁文件生成与验证 ---------- */

typedef struct {
    char name[128];
    char version[64];
    char source[1024];
    char checksum[80];
    char features[512];
    char deps[512];
} lock_pkg;

typedef struct {
    lock_pkg *pkgs;
    int count;
    int cap;
    char stack[16][1024];
    int stack_depth;
    char error_code[24];
    char error_msg[256];
} lock_resolver;

static bool resolver_add(lock_resolver *r, const lock_pkg *p)
{
    for (int i = 0; i < r->count; i++) {
        if (strcmp(r->pkgs[i].name, p->name) == 0 &&
            strcmp(r->pkgs[i].version, p->version) == 0 &&
            strcmp(r->pkgs[i].source, p->source) == 0) {
            return true;
        }
    }
    if (r->count == r->cap) {
        int ncap = r->cap == 0 ? 16 : r->cap * 2;
        lock_pkg *grown = (lock_pkg *)realloc(
            r->pkgs, (size_t)ncap * sizeof(lock_pkg));
        if (grown == NULL) return false;
        r->pkgs = grown;
        r->cap = ncap;
    }
    r->pkgs[r->count++] = *p;
    return true;
}

static int cmp_lock_pkg(const void *a, const void *b)
{
    const lock_pkg *pa = (const lock_pkg *)a;
    const lock_pkg *pb = (const lock_pkg *)b;
    int c = strcmp(pa->name, pb->name);
    if (c != 0) return c;
    c = strcmp(pa->version, pb->version);
    if (c != 0) return c;
    return strcmp(pa->source, pb->source);
}

static char *index_find_file(const char *index_dir, const char *name,
                             const char *version)
{
    if (index_dir == NULL || index_dir[0] == '\0') return NULL;
    char dir[1600];
    snprintf(dir, sizeof(dir), "%s/packages/%s", index_dir, name);
    DIR *d = opendir(dir);
    if (d == NULL) return NULL;
    struct dirent *ent;
    char *best = NULL;
    while ((ent = readdir(d)) != NULL) {
        if (ent->d_name[0] == '.') continue;
        size_t l = strlen(ent->d_name);
        if (l < 6 || strcmp(ent->d_name + l - 5, ".toml") != 0) continue;
        char ver[128];
        size_t vl = l - 5;
        if (vl >= sizeof(ver)) vl = sizeof(ver) - 1;
        memcpy(ver, ent->d_name, vl);
        ver[vl] = '\0';
        bool match = false;
        if (version == NULL || version[0] == '\0' || strcmp(version, "*") == 0) {
            match = true;
        } else if (version[0] == '^') {
            int ma = 0, mi = 0, pa = 0;
            int va = 0, vi = 0, vp = 0;
            if (sscanf(version + 1, "%d.%d.%d", &ma, &mi, &pa) >= 1 &&
                sscanf(ver, "%d.%d.%d", &va, &vi, &vp) >= 1) {
                match = (va == ma && vi >= mi);
            }
        } else {
            match = strcmp(ver, version) == 0;
        }
        if (match) {
            if (best == NULL || strcmp(ver, best) > 0) {
                free(best);
                char full[1800];
                fmt_buf(full, sizeof(full), "%s/%s", dir, ent->d_name);
                best = strdup(full);
            }
        }
    }
    closedir(d);
    return best;
}

static bool extract_meta_field(const char *text, const char *key, char *out,
                               size_t cap)
{
    char pat[160];
    snprintf(pat, sizeof(pat), "%s = \"", key);
    const char *p = strstr(text, pat);
    if (p == NULL) return false;
    p += strlen(pat);
    const char *e = strchr(p, '"');
    if (e == NULL) return false;
    size_t len = (size_t)(e - p);
    if (len >= cap) len = cap - 1;
    memcpy(out, p, len);
    out[len] = '\0';
    return true;
}

static bool lock_resolve_dep(lock_resolver *r, const char *pkgdir,
                             const mf_dep *dep, const char *index_dir);

static bool lock_resolve_dir(lock_resolver *r, const char *pkgdir,
                             const char *rel_source, const char *index_dir)
{
    char full[2048];
    snprintf(full, sizeof(full), "%s/%s", pkgdir, rel_source);
    char real[PATH_MAX];
    if (li_realpath(full, real) == NULL) {
        snprintf(r->error_code, sizeof(r->error_code), "LI-LOCK-0001");
        snprintf(r->error_msg, sizeof(r->error_msg),
                 "dependency path not found: %s", rel_source);
        return false;
    }
    for (int i = 0; i < r->stack_depth; i++) {
        if (strcmp(r->stack[i], real) == 0) {
            snprintf(r->error_code, sizeof(r->error_code), "LI-LOCK-0001");
            snprintf(r->error_msg, sizeof(r->error_msg),
                     "dependency cycle detected at %s", rel_source);
            return false;
        }
    }
    if (r->stack_depth >= 16) {
        snprintf(r->error_code, sizeof(r->error_code), "LI-LOCK-0001");
        snprintf(r->error_msg, sizeof(r->error_msg),
                 "dependency graph too deep");
        return false;
    }
    copy_str(r->stack[r->stack_depth++], 1024, real);
    manifest dm;
    mf_diag dd;
    memset(&dd, 0, sizeof(dd));
    bool ok = parse_manifest_dir(full, &dm, &dd);
    if (!ok) {
        copy_str(r->error_code, sizeof(r->error_code),
                 dd.code[0] ? dd.code : "LI-MANIFEST-0003");
        copy_str(r->error_msg, sizeof(r->error_msg), dd.message);
        r->stack_depth--;
        return false;
    }
    lock_pkg lp;
    memset(&lp, 0, sizeof(lp));
    copy_str(lp.name, sizeof(lp.name), dm.name);
    copy_str(lp.version, sizeof(lp.version), dm.version);
    fmt_buf(lp.source, sizeof(lp.source), "path+%s", rel_source);
    char hex[65];
    if (!hash_package_tree(full, hex)) {
        snprintf(r->error_code, sizeof(r->error_code), "LI-LOCK-0001");
        snprintf(r->error_msg, sizeof(r->error_msg), "cannot hash dependency");
        r->stack_depth--;
        return false;
    }
    fmt_buf(lp.checksum, sizeof(lp.checksum), "sha256:%s", hex);
    lp.features[0] = '\0';
    lp.deps[0] = '\0';
    for (int i = 0; i < dm.dep_count; i++) {
        if (!lock_resolve_dep(r, full, &dm.deps[i], index_dir)) {
            r->stack_depth--;
            return false;
        }
        if (lp.deps[0]) append_str(lp.deps, sizeof(lp.deps), ",");
        append_str(lp.deps, sizeof(lp.deps), dm.deps[i].name);
    }
    if (!resolver_add(r, &lp)) {
        r->stack_depth--;
        return false;
    }
    r->stack_depth--;
    return true;
}

static bool lock_resolve_dep(lock_resolver *r, const char *pkgdir,
                             const mf_dep *dep, const char *index_dir)
{
    if (strncmp(dep->source, "path:", 5) == 0) {
        return lock_resolve_dir(r, pkgdir, dep->source + 5, index_dir);
    }
    if (strncmp(dep->source, "version:", 8) == 0) {
        char *meta_path = index_find_file(index_dir, dep->name,
                                          dep->source + 8);
        if (meta_path == NULL) {
            copy_str(r->error_code, sizeof(r->error_code), "LI-LOCK-0001");
            fmt_buf(r->error_msg, sizeof(r->error_msg),
                    "index metadata missing for %s", dep->name);
            return false;
        }
        char *text = li_tool_read_file_c(meta_path);
        free(meta_path);
        if (text == NULL) {
            snprintf(r->error_code, sizeof(r->error_code), "LI-LOCK-0001");
            snprintf(r->error_msg, sizeof(r->error_msg), "cannot read index metadata");
            return false;
        }
        char version[64] = "";
        char checksum[128] = "";
        char source[512] = "";
        char archive[512] = "";
        if (!extract_meta_field(text, "version", version, sizeof(version)) ||
            !extract_meta_field(text, "checksum", checksum,
                                sizeof(checksum))) {
            free(text);
            copy_str(r->error_code, sizeof(r->error_code), "LI-LOCK-0001");
            fmt_buf(r->error_msg, sizeof(r->error_msg),
                    "invalid index metadata for %s", dep->name);
            return false;
        }
        free(text);
        lock_pkg lp;
        memset(&lp, 0, sizeof(lp));
        copy_str(lp.name, sizeof(lp.name), dep->name);
        copy_str(lp.version, sizeof(lp.version), version);
        fmt_buf(lp.source, sizeof(lp.source), "index+%s",
                index_dir != NULL ? index_dir : "default");
        copy_str(lp.checksum, sizeof(lp.checksum), checksum);
        (void)source;
        (void)archive;
        return resolver_add(r, &lp);
    }
    snprintf(r->error_code, sizeof(r->error_code), "LI-LOCK-0001");
    snprintf(r->error_msg, sizeof(r->error_msg),
             "git dependencies are not available offline");
    return false;
}

static void sorted_csv(const char *in, char *out, size_t cap)
{
    char tmp[512];
    snprintf(tmp, sizeof(tmp), "%s", in);
    char *items[32];
    int n = 0;
    char *save = NULL;
    for (char *tok = strtok_r(tmp, ",", &save); tok != NULL && n < 32;
         tok = strtok_r(NULL, ",", &save)) {
        items[n++] = tok;
    }
    if (n > 1) qsort(items, (size_t)n, sizeof(char *), cmp_path);
    out[0] = '\0';
    for (int i = 0; i < n; i++) {
        if (i > 0) strncat(out, ", ", cap - strlen(out) - 1);
        strncat(out, items[i], cap - strlen(out) - 1);
    }
}

static bool build_lock_content(const char *pkgdir, const manifest *m,
                               const char *index_dir, bool include_meta,
                               const char *signer, const char *pubkey_hex,
                               sbuf *out, char *err_code, char *err_msg)
{
    lock_resolver r;
    memset(&r, 0, sizeof(r));
    r.count = 0;
    for (int i = 0; i < m->dep_count; i++) {
        if (!lock_resolve_dep(&r, pkgdir, &m->deps[i], index_dir)) {
            snprintf(err_code, 24, "%s",
                     r.error_code[0] ? r.error_code : "LI-LOCK-0001");
            snprintf(err_msg, 256, "%s",
                     r.error_msg[0] ? r.error_msg : "resolution failed");
            free(r.pkgs);
            return false;
        }
    }
    if (r.count > 1) {
        qsort(r.pkgs, (size_t)r.count, sizeof(lock_pkg), cmp_lock_pkg);
    }
    sb_init(out);
    sb_addf(out, "lock-version = 1\n\n[[root]]\n");
    sb_addf(out, "name = \"%s\"\nversion = \"%s\"\n", m->name, m->version);
    sb_add(out, "target = \"x86_64-unknown-linux-gnu\"\n");
    char tdh[80];
    target_desc_hash(tdh);
    sb_addf(out, "target-desc-hash = \"%s\"\n", tdh);
    sb_add(out, "profile = \"release\"\n");
    sb_add(out, "features = [\"default\"]\n");
    char perms[256];
    perm_summary(m, false, perms, sizeof(perms));
    sb_addf(out, "permissions = [%s]\n", perms);
    for (int i = 0; i < r.count; i++) {
        lock_pkg *lp = &r.pkgs[i];
        sb_addf(out, "\n[[package]]\nname = \"%s\"\nversion = \"%s\"\n", lp->name,
                lp->version);
        sb_addf(out, "source = \"%s\"\nchecksum = \"%s\"\n", lp->source,
                lp->checksum);
        char feat[512];
        sorted_csv(lp->features, feat, sizeof(feat));
        if (feat[0] == '\0') {
            sb_add(out, "features = []\n");
        } else {
            sb_add(out, "features = [");
            char tmp[512];
            snprintf(tmp, sizeof(tmp), "%s", feat);
            bool firstf = true;
            char *savef = NULL;
            for (char *tok = strtok_r(tmp, ",", &savef); tok != NULL;
                 tok = strtok_r(NULL, ",", &savef)) {
                if (!firstf) sb_add(out, ", ");
                sb_addf(out, "\"%s\"", tok);
                firstf = false;
            }
            sb_add(out, "]\n");
        }
        char deps[512];
        sorted_csv(lp->deps, deps, sizeof(deps));
        if (deps[0] == '\0') {
            sb_add(out, "dependencies = []\n");
        } else {
            sb_add(out, "dependencies = [");
            /* 中文：依赖边按 name version 形式输出。 */
            char tmp[512];
            snprintf(tmp, sizeof(tmp), "%s", deps);
            bool first = true;
            char *save = NULL;
            for (char *tok = strtok_r(tmp, ",", &save); tok != NULL;
                 tok = strtok_r(NULL, ",", &save)) {
                if (!first) sb_add(out, ", ");
                sb_addf(out, "\"%s\"", tok);
                first = false;
            }
            sb_add(out, "]\n");
        }
    }
    free(r.pkgs);
    if (include_meta) {
        sb_addf(out, "\n[metadata]\nlock-signer = \"%s\"\n",
                signer ? signer : "li-dev");
        if (pubkey_hex != NULL && pubkey_hex[0] != '\0') {
            sb_addf(out, "lock-pubkey = \"%s\"\n", pubkey_hex);
        }
    }
    return true;
}

static bool lock_sign_and_write(const char *pkgdir, const manifest *m,
                                const char *index_dir, const char *keyfile,
                                bool update_only, char *err_code,
                                char *err_msg)
{
    char lockpath[1600];
    snprintf(lockpath, sizeof(lockpath), "%s/li.lock", pkgdir);
    if (update_only && keyfile == NULL) {
        /* 中文：无密钥更新时，若现有锁已签名则仅在无元数据主体未变化时保留原文件。 */
        char *old = li_tool_read_file_c(lockpath);
        if (old != NULL && strstr(old, "lock-signature = \"") != NULL) {
            const char *nmeta = strstr(old, "\n[metadata]");
            sbuf fresh;
            sb_init(&fresh);
            bool ok = build_lock_content(pkgdir, m, index_dir, false, NULL, NULL,
                                         &fresh, err_code, err_msg);
            bool same = ok && nmeta != NULL &&
                        (size_t)(nmeta - old) == fresh.len &&
                        memcmp(old, fresh.data, fresh.len) == 0;
            sb_free(&fresh);
            if (!same) {
                free(old);
                snprintf(err_code, 24, "LI-LOCK-0003");
                snprintf(err_msg, 256,
                         "signed lockfile would change; provide --key to re-sign");
                return false;
            }
            free(old);
            printf("unchanged: %s\n", lockpath);
            return true;
        }
        free(old);
    }
    uint8_t seed[32];
    uint8_t pk[32];
    char pkhex[65] = "";
    char signer[128] = "li-dev";
    bool have_key = false;
    if (keyfile != NULL) {
        if (!load_seed(keyfile, seed) || !li_ed25519_pubkey(seed, pk)) {
            snprintf(err_code, 24, "LI-LOCK-0003");
            snprintf(err_msg, 256, "invalid signing key '%s'", keyfile);
            return false;
        }
        li_hex_encode(pk, 32, pkhex);
        have_key = true;
        char base[256];
        snprintf(base, sizeof(base), "%s", keyfile);
        char *slash = strrchr(base, '/');
        char *dot = strrchr(slash ? slash + 1 : base, '.');
        if (dot) *dot = '\0';
        copy_str(signer, sizeof(signer), slash ? slash + 1 : base);
    }
    sbuf body;
    if (!build_lock_content(pkgdir, m, index_dir, true, signer, pkhex, &body,
                            err_code, err_msg)) {
        return false;
    }
    sbuf full;
    sb_init(&full);
    sb_append(&full, body.data, body.len);
    if (have_key) {
        uint8_t sig[64];
        if (!li_ed25519_sign(seed, body.data ? body.data : "", body.len, sig)) {
            sb_free(&body);
            sb_free(&full);
            snprintf(err_code, 24, "LI-LOCK-0003");
            snprintf(err_msg, 256, "signing failed");
            return false;
        }
        char sighex[129];
        li_hex_encode(sig, 64, sighex);
        sb_addf(&full, "lock-signature = \"%s\"\n", sighex);
    }
    char *old = li_tool_read_file_c(lockpath);
    bool unchanged = old != NULL && strlen(old) == full.len &&
                     memcmp(old, full.data, full.len) == 0;
    free(old);
    if (!unchanged) {
        if (!li_tool_write_file(lockpath, full.data, full.len)) {
            sb_free(&body);
            sb_free(&full);
            snprintf(err_code, 24, "LI-LOCK-0001");
            snprintf(err_msg, 256, "cannot write li.lock");
            return false;
        }
    }
    printf("%s: %s\n", unchanged ? "unchanged" : "wrote", lockpath);
    sb_free(&body);
    sb_free(&full);
    return true;
}

static bool verify_lock_content(const char *pkgdir, const manifest *m,
                                const char *index_dir, char *err_code,
                                char *err_msg)
{
    char lockpath[1600];
    snprintf(lockpath, sizeof(lockpath), "%s/li.lock", pkgdir);
    char *text = li_tool_read_file_c(lockpath);
    if (text == NULL) {
        snprintf(err_code, 24, "LI-LOCK-0001");
        snprintf(err_msg, 256, "missing li.lock");
        return false;
    }
    size_t len = strlen(text);
    if (strncmp(text, "lock-version = 1\n", 17) != 0) {
        snprintf(err_code, 24, "LI-LOCK-0001");
        snprintf(err_msg, 256, "invalid lock-version");
        free(text);
        return false;
    }
    char current_tdh[80];
    target_desc_hash(current_tdh);
    const char *tdh = strstr(text, "target-desc-hash = \"");
    if (tdh == NULL) {
        snprintf(err_code, 24, "LI-LOCK-0003");
        snprintf(err_msg, 256, "lockfile lacks target-desc-hash");
        free(text);
        return false;
    }
    tdh += 20;
    const char *tdhe = strchr(tdh, '"');
    if (tdhe == NULL || (size_t)(tdhe - tdh) != strlen(current_tdh) ||
        strncmp(tdh, current_tdh, strlen(current_tdh)) != 0) {
        snprintf(err_code, 24, "LI-LOCK-0003");
        snprintf(err_msg, 256, "target-desc-hash mismatch");
        free(text);
        return false;
    }
    const char *nmeta = strstr(text, "\n[metadata]");
    if (nmeta == NULL) {
        snprintf(err_code, 24, "LI-LOCK-0001");
        snprintf(err_msg, 256, "lockfile missing [metadata]");
        free(text);
        return false;
    }
    sbuf fresh;
    char tmpc[24] = "";
    char tmpm[256] = "";
    if (!build_lock_content(pkgdir, m, index_dir, false, NULL, NULL, &fresh,
                            tmpc, tmpm)) {
        snprintf(err_code, 24, "%s", tmpc[0] ? tmpc : "LI-LOCK-0001");
        snprintf(err_msg, 256, "%s", tmpm[0] ? tmpm : "resolve failed");
        free(text);
        return false;
    }
    size_t existing_nm_len = (size_t)(nmeta - text);
    bool nm_equal = existing_nm_len == fresh.len &&
                    memcmp(text, fresh.data, fresh.len) == 0;
    if (!nm_equal) {
        /* 中文：区分校验和/目标哈希不匹配（0003）与依赖图不一致（0002）。 */
        const char *sig_line = strstr(text, "lock-signature = \"");
        size_t sig_start = 0;
        if (sig_line != NULL) {
            const char *line0 = sig_line;
            while (line0 > text && line0[-1] != '\n') line0--;
            sig_start = (size_t)(line0 - text);
        } else {
            sig_start = existing_nm_len;
        }
        char *body = (char *)malloc(sig_start + 1);
        if (body == NULL) {
            sb_free(&fresh);
            free(text);
            snprintf(err_code, 24, "LI-LOCK-0001");
            snprintf(err_msg, 256, "out of memory");
            return false;
        }
        memcpy(body, text, sig_start);
        body[sig_start] = '\0';
        char pkhex[65] = "";
        if (!extract_meta_field(body, "lock-pubkey", pkhex, sizeof(pkhex))) {
            snprintf(err_code, 24, "LI-LOCK-0003");
            snprintf(err_msg, 256, "lockfile is not signed");
            free(body);
            sb_free(&fresh);
            free(text);
            return false;
        }
        const char *p = strstr(text, "lock-signature = \"");
        if (p == NULL) {
            snprintf(err_code, 24, "LI-LOCK-0003");
            snprintf(err_msg, 256, "lockfile is not signed");
            free(body);
            sb_free(&fresh);
            free(text);
            return false;
        }
        p += strlen("lock-signature = \"");
        char sighex[129] = "";
        size_t sl = strcspn(p, "\"");
        if (sl >= sizeof(sighex)) sl = sizeof(sighex) - 1;
        memcpy(sighex, p, sl);
        sighex[sl] = '\0';
        uint8_t pk[32];
        uint8_t sig[64];
        bool sig_ok = strlen(pkhex) >= 64 && li_hex_decode(pkhex, pk, 32) &&
                      strlen(sighex) == 128 && li_hex_decode(sighex, sig, 64) &&
                      li_ed25519_verify(pk, body, sig_start, sig);
        free(body);
        if (!sig_ok) {
            snprintf(err_code, 24, "LI-LOCK-0003");
            snprintf(err_msg, 256, "lockfile signature verification failed");
            free(text);
            sb_free(&fresh);
            return false;
        }
        /* 中文：若现有校验和行均出现在 fresh 中则视为依赖图不一致，否则为校验和不匹配。 */
        bool checksum_bad = false;
        const char *scan = text;
        while ((scan = strstr(scan, "checksum = \"")) != NULL) {
            const char *cs = scan + 12;
            const char *ce = strchr(cs, '"');
            if (ce == NULL) break;
            size_t cl = (size_t)(ce - cs);
            char chk[128];
            if (cl >= sizeof(chk)) cl = sizeof(chk) - 1;
            memcpy(chk, cs, cl);
            chk[cl] = '\0';
            if (strstr(fresh.data, chk) == NULL) {
                checksum_bad = true;
            }
            scan = ce;
        }
        if (!checksum_bad && strstr(text, "name = \"") != NULL) {
            /* 根名称或版本变化也可能是 0003 以外的 0002；保持 0002。 */
        }
        snprintf(err_code, 24, "%s",
                 checksum_bad ? "LI-LOCK-0003" : "LI-LOCK-0002");
        snprintf(err_msg, 256, "%s",
                 checksum_bad ? "package checksum mismatch"
                              : "lockfile is out of date with li.toml");
        free(text);
        sb_free(&fresh);
        return false;
    }
    sb_free(&fresh);
    /* 验证签名（默认开启）。 */
    const char *sig_line = strstr(text, "lock-signature = \"");
    if (sig_line == NULL) {
        snprintf(err_code, 24, "LI-LOCK-0003");
        snprintf(err_msg, 256, "lockfile is not signed");
        free(text);
        return false;
    }
    const char *line0 = sig_line;
    while (line0 > text && line0[-1] != '\n') line0--;
    size_t sig_start = (size_t)(line0 - text);
    const char *p = sig_line + strlen("lock-signature = \"");
    char sighex[129] = "";
    size_t sl = strcspn(p, "\"");
    if (sl >= sizeof(sighex)) sl = sizeof(sighex) - 1;
    memcpy(sighex, p, sl);
    sighex[sl] = '\0';
    char *body = (char *)malloc(sig_start + 1);
    if (body == NULL) {
        free(text);
        snprintf(err_code, 24, "LI-LOCK-0001");
        snprintf(err_msg, 256, "out of memory");
        return false;
    }
    memcpy(body, text, sig_start);
    body[sig_start] = '\0';
    char pkhex[65] = "";
    bool has_pk = extract_meta_field(body, "lock-pubkey", pkhex, sizeof(pkhex));
    uint8_t pk[32];
    uint8_t sig[64];
    bool ok = has_pk && strlen(pkhex) >= 64 && li_hex_decode(pkhex, pk, 32) &&
              strlen(sighex) == 128 && li_hex_decode(sighex, sig, 64) &&
              li_ed25519_verify(pk, body, sig_start, sig);
    free(body);
    free(text);
    if (!ok) {
        snprintf(err_code, 24, "LI-LOCK-0003");
        snprintf(err_msg, 256, "lockfile signature verification failed");
        return false;
    }
    (void)len;
    return true;
}

int li_cmd_lock(int argc, char **argv)
{
    bool update = false;
    const char *key = NULL;
    const char *index_dir = NULL;
    const char *dir = NULL;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--update") == 0) {
            update = true;
        } else if (strcmp(argv[i], "--key") == 0 && i + 1 < argc) {
            key = argv[++i];
        } else if (strcmp(argv[i], "--index") == 0 && i + 1 < argc) {
            index_dir = argv[++i];
        } else if (argv[i][0] != '-') {
            dir = argv[i];
        } else {
            fprintf(stderr, "usage: li lock [--update] [--key <file>] [--index <dir>] <pkgdir>\n");
            return 2;
        }
    }
    if (dir == NULL) {
        fprintf(stderr, "usage: li lock [--update] [--key <file>] [--index <dir>] <pkgdir>\n");
        return 2;
    }
    manifest m;
    mf_diag diag;
    memset(&diag, 0, sizeof(diag));
    if (!parse_manifest_dir(dir, &m, &diag)) {
        print_diag(dir, &diag);
        return 1;
    }
    char err_code[24] = "";
    char err_msg[256] = "";
    if (!update) {
        char lockpath[1600];
        snprintf(lockpath, sizeof(lockpath), "%s/li.lock", dir);
        if (file_exists(lockpath, false)) {
            if (!verify_lock_content(dir, &m, index_dir, err_code, err_msg)) {
                fprintf(stderr, "%s: error %s: %s\n", dir, err_code, err_msg);
                return 1;
            }
            printf("ok: %s/li.lock is up to date\n", dir);
            return 0;
        }
    }
    if (!lock_sign_and_write(dir, &m, index_dir, key, update, err_code,
                             err_msg)) {
        fprintf(stderr, "%s: error %s: %s\n", dir, err_code, err_msg);
        return 1;
    }
    return 0;
}

int li_cmd_update(int argc, char **argv)
{
    /* 中文：显式更新即强制重写，仅在内容变化时落盘。 */
    char **av = (char **)malloc((size_t)(argc + 2) * sizeof(char *));
    if (av == NULL) return 1;
    av[0] = (char *)"--update";
    for (int i = 0; i < argc; i++) av[i + 1] = argv[i];
    int rc = li_cmd_lock(argc + 1, av);
    free(av);
    return rc;
}

/* ---------- 归档（.liar）、打包、验证与安装 ---------- */

static void put_u16(sbuf *b, uint16_t v)
{
    char x[2] = {(char)(v & 0xff), (char)((v >> 8) & 0xff)};
    sb_append(b, x, 2);
}

static void put_u32(sbuf *b, uint32_t v)
{
    char x[4];
    for (int i = 0; i < 4; i++) x[i] = (char)((v >> (8 * i)) & 0xff);
    sb_append(b, x, 4);
}

static void put_u64(sbuf *b, uint64_t v)
{
    char x[8];
    for (int i = 0; i < 8; i++) x[i] = (char)((v >> (8 * i)) & 0xff);
    sb_append(b, x, 8);
}

static uint16_t get_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t get_u64(const uint8_t *p)
{
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) v |= (uint64_t)p[i] << (8 * i);
    return v;
}

static bool build_archive(const char *pkgdir, const char *keyfile,
                          bool include_lock, sbuf *out, char *err_code,
                          char *err_msg)
{
    file_list fl = {NULL, 0};
    fl_walk_ex(pkgdir, "", &fl, !include_lock);
    if (fl.count > 1) qsort(fl.paths, (size_t)fl.count, sizeof(char *), cmp_path);
    sbuf payload;
    sb_init(&payload);
    put_u32(&payload, (uint32_t)fl.count);
    for (int i = 0; i < fl.count; i++) {
        char full[4096];
        snprintf(full, sizeof(full), "%s/%s", pkgdir, fl.paths[i]);
        char *data = NULL;
        size_t len = 0;
        if (!li_tool_read_file(full, &data, &len)) {
            fl_free(&fl);
            sb_free(&payload);
            sb_free(out);
            snprintf(err_code, 24, "LI-MANIFEST-0004");
            snprintf(err_msg, 256, "cannot read %s", fl.paths[i]);
            return false;
        }
        size_t pl = strlen(fl.paths[i]);
        put_u16(&payload, (uint16_t)pl);
        sb_append(&payload, fl.paths[i], pl);
        put_u64(&payload, (uint64_t)len);
        sb_append(&payload, data, len);
        free(data);
    }
    fl_free(&fl);
    sb_init(out);
    sb_append(out, "LIAR1\0\0\0", 8);
    uint8_t seed[32];
    uint8_t pk[32] = {0};
    uint8_t sig[64] = {0};
    bool signed_flag = false;
    if (keyfile != NULL) {
        if (!load_seed(keyfile, seed) || !li_ed25519_pubkey(seed, pk) ||
            !li_ed25519_sign(seed, payload.data, payload.len, sig)) {
            sb_free(&payload);
            sb_free(out);
            snprintf(err_code, 24, "LI-LOCK-0003");
            snprintf(err_msg, 256, "invalid signing key");
            return false;
        }
        signed_flag = true;
    }
    char flags = signed_flag ? 1 : 0;
    sb_append(out, &flags, 1);
    sb_append(out, (const char *)pk, 32);
    sb_append(out, (const char *)sig, 64);
    put_u64(out, (uint64_t)payload.len);
    sb_append(out, payload.data, payload.len);
    sb_free(&payload);
    return true;
}

typedef struct {
    const uint8_t *data;
    size_t len;
    size_t pos;
} reader;

static bool archive_entries(const char *path, const uint8_t **payload_out,
                            size_t *payload_len, bool verify_sig,
                            const uint8_t *expect_pk, char *err_code,
                            char *err_msg)
{
    char *data = NULL;
    size_t len = 0;
    if (!li_tool_read_file(path, &data, &len)) {
        snprintf(err_code, 24, "LI-LOCK-0001");
        snprintf(err_msg, 256, "cannot read archive");
        return false;
    }
    if (len < 8 + 1 + 32 + 64 + 8 ||
        memcmp(data, "LIAR1\0\0\0", 8) != 0) {
        snprintf(err_code, 24, "LI-LOCK-0001");
        snprintf(err_msg, 256, "invalid archive magic");
        free(data);
        return false;
    }
    const uint8_t *p = (const uint8_t *)data;
    uint8_t flags = p[8];
    const uint8_t *pk = p + 9;
    const uint8_t *sig = p + 41;
    uint64_t plen = get_u64(p + 105);
    if (plen + 113 != len) {
        snprintf(err_code, 24, "LI-LOCK-0003");
        snprintf(err_msg, 256, "archive length mismatch");
        free(data);
        return false;
    }
    const uint8_t *payload = p + 113;
    if ((flags & 1) != 0) {
        bool ok = li_ed25519_verify(pk, payload, (size_t)plen, sig);
        if (!ok) {
            snprintf(err_code, 24, "LI-LOCK-0003");
            snprintf(err_msg, 256, "archive signature verification failed");
            free(data);
            return false;
        }
    } else if (verify_sig) {
        snprintf(err_code, 24, "LI-LOCK-0003");
        snprintf(err_msg, 256, "archive is not signed");
        free(data);
        return false;
    }
    if (expect_pk != NULL && memcmp(pk, expect_pk, 32) != 0) {
        snprintf(err_code, 24, "LI-LOCK-0003");
        snprintf(err_msg, 256, "archive signer does not match expected key");
        free(data);
        return false;
    }
    /* 中文：解析条目索引并校验路径安全；调用方需要数据时再复制。 */
    if (plen < 4) {
        snprintf(err_code, 24, "LI-LOCK-0001");
        snprintf(err_msg, 256, "truncated archive payload");
        free(data);
        return false;
    }
    uint32_t count = get_u32(payload);
    size_t pos = 4;
    for (uint32_t i = 0; i < count; i++) {
        if (pos + 2 > plen) {
            snprintf(err_code, 24, "LI-LOCK-0001");
            snprintf(err_msg, 256, "truncated archive entry");
            free(data);
            return false;
        }
        uint16_t nl = get_u16(payload + pos);
        pos += 2;
        if (pos + nl + 8 > plen) {
            snprintf(err_code, 24, "LI-LOCK-0001");
            snprintf(err_msg, 256, "truncated archive entry");
            free(data);
            return false;
        }
        char name[1024];
        if (nl >= sizeof(name)) nl = sizeof(name) - 1;
        memcpy(name, payload + pos, nl);
        name[nl] = '\0';
        if (path_escape(name) || name[0] == '/') {
            snprintf(err_code, 24, "LI-LOCK-0003");
            snprintf(err_msg, 256, "archive path traversal rejected");
            free(data);
            return false;
        }
        pos += nl;
        uint64_t sz = get_u64(payload + pos);
        pos += 8;
        if (sz > plen || pos + sz > plen) {
            snprintf(err_code, 24, "LI-LOCK-0001");
            snprintf(err_msg, 256, "truncated archive file data");
            free(data);
            return false;
        }
        pos += (size_t)sz;
    }
    if (pos != plen) {
        snprintf(err_code, 24, "LI-LOCK-0001");
        snprintf(err_msg, 256, "trailing bytes in archive");
        free(data);
        return false;
    }
    if (payload_out != NULL && payload_len != NULL) {
        char *copy = (char *)malloc((size_t)plen);
        if (copy == NULL) {
            free(data);
            snprintf(err_code, 24, "LI-LOCK-0001");
            snprintf(err_msg, 256, "out of memory");
            return false;
        }
        memcpy(copy, payload, (size_t)plen);
        *payload_out = (const uint8_t *)copy;
        *payload_len = (size_t)plen;
    }
    free(data);
    return true;
}

static bool extract_archive_to(const char *path, const char *dest_dir,
                               const uint8_t *expect_pk, char *err_code,
                               char *err_msg)
{
    const uint8_t *payload = NULL;
    size_t plen = 0;
    if (!archive_entries(path, &payload, &plen, true, expect_pk, err_code,
                         err_msg)) {
        return false;
    }
    uint32_t count = get_u32(payload);
    size_t pos = 4;
    for (uint32_t i = 0; i < count; i++) {
        uint16_t nl = get_u16(payload + pos);
        pos += 2;
        char name[1024];
        memcpy(name, payload + pos, nl);
        name[nl] = '\0';
        pos += nl;
        uint64_t sz = get_u64(payload + pos);
        pos += 8;
        char full[2048];
        fmt_buf(full, sizeof(full), "%s/%s", dest_dir, name);
        if (!write_file_mkdirs(full, payload + pos, (size_t)sz)) {
            free((void *)payload);
            copy_str(err_code, 24, "LI-LOCK-0001");
            fmt_buf(err_msg, 256, "cannot extract %s", name);
            return false;
        }
        pos += (size_t)sz;
    }
    free((void *)payload);
    return true;
}

#ifdef _WIN32
static int self_build(const char *src, const char *out, bool check_only)
{
    const char *exe = _pgmptr;
    if (exe == NULL) {
        return -1;
    }
    if (check_only) {
        const char *argv[] = {exe, "check", src, NULL};
        return (int)_spawnv(_P_WAIT, exe, argv);
    }
    const char *argv[] = {exe, "build", "--no-cache", src, "-o", out, NULL};
    return (int)_spawnv(_P_WAIT, exe, argv);
}
#else
static int self_build(const char *src, const char *out, bool check_only)
{
    char exe[1024];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    if (n <= 0) {
        snprintf(exe, sizeof(exe), "li");
    } else {
        exe[n] = '\0';
    }
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        if (check_only) {
            execl(exe, exe, "check", src, (char *)NULL);
        } else {
            execl(exe, exe, "build", "--no-cache", src, "-o", out,
                  (char *)NULL);
        }
        _exit(127);
    }
    int status = 0;
    if (waitpid(pid, &status, 0) < 0) return -1;
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    return 1;
}
#endif

static bool make_caps_for_build(const manifest *m, li_sandbox_caps *caps)
{
    memset(caps, 0, sizeof(*caps));
    caps->read = m->bperm_read;
    caps->write = m->bperm_write;
    caps->exec = m->bperm_exec;
    caps->network = m->bperm_network;
    caps->env = m->bperm_env;
    return true;
}

static bool run_package_test(const char *pkgdir, const manifest *m,
                             const char *testfile, const char *label,
                             bool is_bench, int *passed, int *failed)
{
    char libpath[2048];
    snprintf(libpath, sizeof(libpath), "%s/%s", pkgdir,
             m->lib_path[0] ? m->lib_path : "src/lib.li");
    char *lib = NULL;
    size_t lib_len = 0;
    if (m->has_lib && !li_tool_read_file(libpath, &lib, &lib_len)) {
        fprintf(stderr, "error LI-MANIFEST-0004: cannot read %s\n", libpath);
        (*failed)++;
        return false;
    }
    char *test = NULL;
    size_t test_len = 0;
    if (!li_tool_read_file(testfile, &test, &test_len)) {
        free(lib);
        (*failed)++;
        return false;
    }
    char tmpdir[256];
    snprintf(tmpdir, sizeof(tmpdir), "/tmp/li_pkg_%d", (int)getpid());
    li_mkdir(tmpdir);
    char srcpath[512];
    char binpath[512];
    fmt_buf(srcpath, sizeof(srcpath), "%s/%s_%d.li", tmpdir, label,
            (int)getpid());
    fmt_buf(binpath, sizeof(binpath), "%s/%s_%d.bin", tmpdir, label,
            (int)getpid());
    FILE *f = fopen(srcpath, "wb");
    if (f == NULL) {
        free(lib);
        free(test);
        (*failed)++;
        return false;
    }
    if (lib != NULL) fwrite(lib, 1, lib_len, f);
    fwrite("\n", 1, 1, f);
    fwrite(test, 1, test_len, f);
    fclose(f);
    free(lib);
    free(test);
    unlink(binpath);
    int brc = self_build(srcpath, binpath, false);
    unlink(srcpath);
    if (brc != 0) {
        fprintf(stderr, "FAIL %s: build failed (rc=%d)\n", label, brc);
        (*failed)++;
        return false;
    }
    char *argv[2] = {binpath, NULL};
    li_sandbox_caps caps;
    memset(&caps, 0, sizeof(caps));
    li_sandbox_result res;
    double t0 = li_monotonic_ms();
    int run_ok = li_sandbox_run(argv, &caps, 15, NULL, &res);
    double t1 = li_monotonic_ms();
    long ms = (long)(t1 - t0);
    unlink(binpath);
    if (run_ok != 0 || res.timed_out || res.denied || res.term_signal != 0 ||
        res.exit_code != 0) {
        fprintf(stderr,
                "FAIL %s: exit=%d signal=%d denied=%d timeout=%d\n", label,
                res.exit_code, res.term_signal, res.denied ? 1 : 0,
                res.timed_out ? 1 : 0);
        (*failed)++;
        return false;
    }
    if (is_bench) {
        printf("BENCH %s: %ld ms\n", label, ms);
    } else {
        printf("PASS %s\n", label);
    }
    (*passed)++;
    return true;
}

static void list_dir_files(const char *dir, const char *ext, char ***out,
                           int *count)
{
    *out = NULL;
    *count = 0;
    DIR *d = opendir(dir);
    if (d == NULL) return;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        size_t l = strlen(ent->d_name);
        size_t el = strlen(ext);
        if (l <= el || strcmp(ent->d_name + l - el, ext) != 0) continue;
        char **grown = (char **)realloc(*out,
                                        (size_t)(*count + 1) * sizeof(char *));
        if (grown == NULL) break;
        *out = grown;
        (*out)[*count] = strdup(ent->d_name);
        (*count)++;
    }
    closedir(d);
    if (*count > 1) qsort(*out, (size_t)*count, sizeof(char *), cmp_path);
}

static int pkg_test_or_bench(const char *dir, const manifest *m, bool bench)
{
    char subdir[1600];
    snprintf(subdir, sizeof(subdir), "%s/%s", dir, bench ? "benches" : "tests");
    char **files = NULL;
    int n = 0;
    list_dir_files(subdir, ".li", &files, &n);
    if (n == 0) {
        fprintf(stderr, "error LI-MANIFEST-0004: no %s files in %s\n",
                bench ? "benchmark" : "test", subdir);
        return 1;
    }
    int passed = 0;
    int failed = 0;
    for (int i = 0; i < n; i++) {
        char full[2048];
        snprintf(full, sizeof(full), "%s/%s", subdir, files[i]);
        char label[256];
        snprintf(label, sizeof(label), "%s", files[i]);
        char *dot = strrchr(label, '.');
        if (dot) *dot = '\0';
        run_package_test(dir, m, full, label, bench, &passed, &failed);
        free(files[i]);
    }
    free(files);
    printf("%s: %d passed, %d failed\n",
           bench ? "bench" : "test", passed, failed);
    return failed == 0 ? 0 : 1;
}

int li_cmd_pkg(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr,
                "usage: li pkg <test|bench|pack|verify|build> <pkgdir> ...\n");
        return 2;
    }
    const char *sub = argv[0];
    if (strcmp(sub, "verify") == 0) {
        const char *archive = NULL;
        const char *pubkey = NULL;
        const char *checksum = NULL;
        bool allow_unsigned = false;
        for (int i = 1; i < argc; i++) {
            if (strcmp(argv[i], "--pubkey") == 0 && i + 1 < argc) {
                pubkey = argv[++i];
            } else if (strcmp(argv[i], "--checksum") == 0 && i + 1 < argc) {
                checksum = argv[++i];
            } else if (strcmp(argv[i], "--allow-unsigned") == 0) {
                allow_unsigned = true;
            } else {
                archive = argv[i];
            }
        }
        if (archive == NULL) {
            fprintf(stderr, "usage: li pkg verify <file.liar>\n");
            return 2;
        }
        if (checksum != NULL) {
            char hex[65];
            if (!sha256_file_hex(archive, hex)) {
                fprintf(stderr, "error LI-LOCK-0001: cannot hash archive\n");
                return 1;
            }
            char want[80];
            snprintf(want, sizeof(want), "sha256:%s", hex);
            if (strcmp(want, checksum) != 0) {
                fprintf(stderr, "error LI-LOCK-0003: checksum mismatch\n");
                return 1;
            }
        }
        uint8_t pk[32];
        const uint8_t *expect = NULL;
        if (pubkey != NULL) {
            if (!load_pubkey(pubkey, pk)) {
                fprintf(stderr, "error LI-LOCK-0003: invalid public key\n");
                return 1;
            }
            expect = pk;
        }
        char code[24];
        char msg[256];
        if (!archive_entries(archive, NULL, NULL, !allow_unsigned, expect,
                             code, msg)) {
            fprintf(stderr, "error %s: %s\n", code, msg);
            return 1;
        }
        printf("ok: %s verified\n", archive);
        return 0;
    }
    if (argc < 2) {
        fprintf(stderr, "missing package directory\n");
        return 2;
    }
    const char *dir = argv[1];
    manifest m;
    mf_diag diag;
    memset(&diag, 0, sizeof(diag));
    if (!parse_manifest_dir(dir, &m, &diag)) {
        print_diag(dir, &diag);
        return 1;
    }
    if (strcmp(sub, "test") == 0) {
        return pkg_test_or_bench(dir, &m, false);
    }
    if (strcmp(sub, "bench") == 0) {
        return pkg_test_or_bench(dir, &m, true);
    }
    if (strcmp(sub, "pack") == 0) {
        const char *key = NULL;
        const char *outpath = NULL;
        for (int i = 2; i < argc; i++) {
            if (strcmp(argv[i], "--key") == 0 && i + 1 < argc) {
                key = argv[++i];
            } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
                outpath = argv[++i];
            }
        }
        char defout[2048];
        if (outpath == NULL) {
            snprintf(defout, sizeof(defout), "%s/target/%s-%s.liar", dir,
                     m.name, m.version);
            outpath = defout;
        }
        sbuf ar;
        char code[24] = "";
        char msg[256] = "";
        if (!build_archive(dir, key, true, &ar, code, msg)) {
            fprintf(stderr, "error %s: %s\n", code, msg);
            return 1;
        }
        if (!write_file_mkdirs(outpath, ar.data, ar.len)) {
            fprintf(stderr, "error LI-LOCK-0001: cannot write archive\n");
            sb_free(&ar);
            return 1;
        }
        sb_free(&ar);
        printf("packed: %s\n", outpath);
        return 0;
    }
    if (strcmp(sub, "build") == 0) {
        char idx[1024] = "";
        const char *index_dir = NULL;
        for (int i = 2; i < argc; i++) {
            if (strcmp(argv[i], "--index") == 0 && i + 1 < argc) {
                index_dir = argv[++i];
            }
        }
        (void)idx;
        char code[24] = "";
        char msg[256] = "";
        if (!verify_lock_content(dir, &m, index_dir, code, msg)) {
            fprintf(stderr, "%s: error %s: %s\n", dir, code, msg);
            return 1;
        }
        if (m.build_script[0] != '\0') {
            char script[2048];
            snprintf(script, sizeof(script), "%s/%s", dir, m.build_script);
            char tmpbin[512];
            snprintf(tmpbin, sizeof(tmpbin), "/tmp/li_build_%d.bin",
                     (int)getpid());
            unlink(tmpbin);
            if (self_build(script, tmpbin, false) != 0) {
                fprintf(stderr, "error LI-MANIFEST-0004: build script compile failed\n");
                unlink(tmpbin);
                return 1;
            }
            char targetdir[2048];
            snprintf(targetdir, sizeof(targetdir), "%s/target", dir);
            li_mkdir(targetdir);
            char audit[2048];
            fmt_buf(audit, sizeof(audit), "%s/build-audit.jsonl", targetdir);
            li_sandbox_caps caps;
            make_caps_for_build(&m, &caps);
            char *argv_s[2] = {tmpbin, NULL};
            li_sandbox_result res;
            int rc = li_sandbox_run(argv_s, &caps, 15, audit, &res);
            unlink(tmpbin);
            if (rc != 0 || res.denied || res.timed_out ||
                res.term_signal != 0 || res.exit_code != 0) {
                fprintf(stderr,
                        "error LI-PERM-0001: build script denied or failed "
                        "(exit=%d signal=%d denied=%d timeout=%d)\n",
                        res.exit_code, res.term_signal, res.denied ? 1 : 0,
                        res.timed_out ? 1 : 0);
                return 1;
            }
        }
        if (m.has_lib) {
            char libpath[2048];
            snprintf(libpath, sizeof(libpath), "%s/%s", dir, m.lib_path);
            char *libsrc = NULL;
            size_t liblen = 0;
            if (!li_tool_read_file(libpath, &libsrc, &liblen)) {
                fprintf(stderr, "error LI-MANIFEST-0004: cannot read lib\n");
                return 1;
            }
            char tmplib[256];
            snprintf(tmplib, sizeof(tmplib), "/tmp/li_libcheck_%d.li",
                     (int)getpid());
            FILE *lf = fopen(tmplib, "wb");
            if (lf == NULL) {
                free(libsrc);
                fprintf(stderr, "error LI-MANIFEST-0004: cannot stage lib\n");
                return 1;
            }
            fwrite(libsrc, 1, liblen, lf);
            fputs("\n@entry(main)\npub fn __li_pkg_check_main() -> i32 { return 0; }\n", lf);
            fclose(lf);
            free(libsrc);
            int crc = self_build(tmplib, NULL, true);
            unlink(tmplib);
            if (crc != 0) {
                fprintf(stderr, "error: library check failed\n");
                return 1;
            }
        }
        /* 中文：写出构建来源证明。 */
        char hex[65];
        hash_package_tree(dir, hex);
        char lockhex[65] = "";
        char lockpath[2048];
        snprintf(lockpath, sizeof(lockpath), "%s/li.lock", dir);
        sha256_file_hex(lockpath, lockhex);
        char tdh[80];
        target_desc_hash(tdh);
        char perms[256];
        perm_summary(&m, false, perms, sizeof(perms));
        sbuf prov;
        sb_init(&prov);
        sb_addf(&prov,
                "{\"package\":\"%s\",\"version\":\"%s\",\"target\":\"x86_64-unknown-linux-gnu\","
                "\"target-desc-hash\":\"%s\",\"source-checksum\":\"sha256:%s\","
                "\"lock-checksum\":\"sha256:%s\",\"permissions\":[%s],"
                "\"profile\":\"release\"}\n",
                m.name, m.version, tdh, hex, lockhex, perms);
        char provpath[2048];
        snprintf(provpath, sizeof(provpath), "%s/target/provenance.json", dir);
        if (!write_file_mkdirs(provpath, prov.data, prov.len)) {
            sb_free(&prov);
            fprintf(stderr, "error LI-LOCK-0001: cannot write provenance\n");
            return 1;
        }
        sb_free(&prov);
        printf("built: %s %s\n", m.name, m.version);
        return 0;
    }
    fprintf(stderr, "unknown pkg subcommand: %s\n", sub);
    return 2;
}

static void meta_sig_message(const char *name, const char *version,
                             const char *checksum, char *out, size_t cap)
{
    fmt_buf(out, cap, "li-pkg-v1:%s:%s:%s", name, version, checksum);
}

int li_cmd_publish(int argc, char **argv)
{
    const char *dir = NULL;
    const char *index_dir = NULL;
    const char *keyfile = NULL;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--index") == 0 && i + 1 < argc) {
            index_dir = argv[++i];
        } else if (strcmp(argv[i], "--key") == 0 && i + 1 < argc) {
            keyfile = argv[++i];
        } else if (argv[i][0] != '-') {
            dir = argv[i];
        }
    }
    if (dir == NULL || index_dir == NULL || keyfile == NULL) {
        fprintf(stderr, "usage: li publish <pkgdir> --index <dir> --key <keyfile>\n");
        return 2;
    }
    manifest m;
    mf_diag diag;
    memset(&diag, 0, sizeof(diag));
    if (!parse_manifest_dir(dir, &m, &diag)) {
        print_diag(dir, &diag);
        return 1;
    }
    char code[24] = "";
    char msg[256] = "";
    if (!verify_lock_content(dir, &m, index_dir, code, msg)) {
        fprintf(stderr, "error %s: publish requires valid signed li.lock (%s)\n",
                code, msg);
        return 1;
    }
    uint8_t seed[32];
    uint8_t pk[32];
    if (!load_seed(keyfile, seed) || !li_ed25519_pubkey(seed, pk)) {
        fprintf(stderr, "error LI-LOCK-0003: invalid signing key\n");
        return 1;
    }
    char pkhex[65];
    li_hex_encode(pk, 32, pkhex);
    sbuf ar;
    if (!build_archive(dir, keyfile, true, &ar, code, msg)) {
        fprintf(stderr, "error %s: %s\n", code, msg);
        return 1;
    }
    char hex[65];
    sha256_bytes_hex(ar.data, ar.len, hex);
    char checksum[80];
    snprintf(checksum, sizeof(checksum), "sha256:%s", hex);
    char store_dir[1600];
    snprintf(store_dir, sizeof(store_dir), "%s/store", index_dir);
    li_mkdir(index_dir);
    li_mkdir(store_dir);
    char archive_name[256];
    snprintf(archive_name, sizeof(archive_name), "store/%s.liar", hex);
    char archive_path[2048];
    snprintf(archive_path, sizeof(archive_path), "%s/%s", index_dir,
             archive_name);
    if (!write_file_mkdirs(archive_path, ar.data, ar.len)) {
        fprintf(stderr, "error LI-LOCK-0001: cannot write index store\n");
        sb_free(&ar);
        return 1;
    }
    sb_free(&ar);
    char sigmsg[256];
    meta_sig_message(m.name, m.version, checksum, sigmsg, sizeof(sigmsg));
    uint8_t sig[64];
    if (!li_ed25519_sign(seed, sigmsg, strlen(sigmsg), sig)) {
        fprintf(stderr, "error LI-LOCK-0003: signing failed\n");
        return 1;
    }
    char sighex[129];
    li_hex_encode(sig, 64, sighex);
    sbuf meta;
    sb_init(&meta);
    sb_addf(&meta, "name = \"%s\"\nversion = \"%s\"\n", m.name, m.version);
    sb_addf(&meta, "checksum = \"%s\"\narchive = \"%s\"\n", checksum,
            archive_name);
    sb_addf(&meta, "public-key = \"%s\"\n", pkhex);
    if (m.description[0]) sb_addf(&meta, "description = \"%s\"\n", m.description);
    if (m.description_zh[0])
        sb_addf(&meta, "description-zh = \"%s\"\n", m.description_zh);
    sb_addf(&meta, "signature = \"%s\"\n", sighex);
    char metapath[2048];
    snprintf(metapath, sizeof(metapath), "%s/packages/%s/%s.toml", index_dir,
             m.name, m.version);
    if (!write_file_mkdirs(metapath, meta.data, meta.len)) {
        fprintf(stderr, "error LI-LOCK-0001: cannot write index metadata\n");
        sb_free(&meta);
        return 1;
    }
    printf("published: %s %s (%s)\n", m.name, m.version, checksum);
    sb_free(&meta);
    return 0;
}

static bool find_latest_meta(const char *index_dir, const char *name,
                             char *out, size_t cap)
{
    char dir[1600];
    snprintf(dir, sizeof(dir), "%s/packages/%s", index_dir, name);
    DIR *d = opendir(dir);
    if (d == NULL) return false;
    struct dirent *ent;
    char best[256] = "";
    while ((ent = readdir(d)) != NULL) {
        size_t l = strlen(ent->d_name);
        if (l < 6 || strcmp(ent->d_name + l - 5, ".toml") != 0) continue;
        if (strcmp(ent->d_name, best) > 0) {
            snprintf(best, sizeof(best), "%s", ent->d_name);
        }
    }
    closedir(d);
    if (best[0] == '\0') return false;
    snprintf(out, cap, "%s/%s", dir, best);
    return true;
}

int li_cmd_install(int argc, char **argv)
{
    const char *spec = NULL;
    const char *index_dir = NULL;
    const char *store_dir = NULL;
    bool offline = false;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--index") == 0 && i + 1 < argc) {
            index_dir = argv[++i];
        } else if (strcmp(argv[i], "--store") == 0 && i + 1 < argc) {
            store_dir = argv[++i];
        } else if (strcmp(argv[i], "--offline") == 0) {
            offline = true;
        } else if (argv[i][0] != '-') {
            spec = argv[i];
        }
    }
    if (spec == NULL || index_dir == NULL || store_dir == NULL) {
        fprintf(stderr,
                "usage: li install <name>[@<version>] --index <dir> --store <dir> [--offline]\n");
        return 2;
    }
    if (strncmp(index_dir, "http://", 7) == 0 ||
        strncmp(index_dir, "https://", 8) == 0) {
        fprintf(stderr,
                "error LI-PERM-0001: network %sindex is not available%s\n",
                offline ? "(offline) " : "", "");
        return 1;
    }
    char name[128];
    char version[64] = "";
    const char *at = strchr(spec, '@');
    if (at != NULL) {
        size_t nl = (size_t)(at - spec);
        if (nl >= sizeof(name)) nl = sizeof(name) - 1;
        memcpy(name, spec, nl);
        name[nl] = '\0';
        snprintf(version, sizeof(version), "%s", at + 1);
    } else {
        snprintf(name, sizeof(name), "%s", spec);
    }
    if (!name_ok(name)) {
        fprintf(stderr, "error LI-MANIFEST-0003: invalid package name\n");
        return 1;
    }
    char metapath[2048];
    if (version[0] != '\0') {
        snprintf(metapath, sizeof(metapath), "%s/packages/%s/%s.toml",
                 index_dir, name, version);
    } else if (!find_latest_meta(index_dir, name, metapath,
                                 sizeof(metapath))) {
        fprintf(stderr, "error LI-LOCK-0001: package not found in index\n");
        return 1;
    }
    char *meta = li_tool_read_file_c(metapath);
    if (meta == NULL) {
        fprintf(stderr, "error LI-LOCK-0001: package metadata missing\n");
        return 1;
    }
    char mname[128], mver[64], msum[128], marchive[512], mpk[128], msig[256];
    if (!extract_meta_field(meta, "name", mname, sizeof(mname)) ||
        !extract_meta_field(meta, "version", mver, sizeof(mver)) ||
        !extract_meta_field(meta, "checksum", msum, sizeof(msum)) ||
        !extract_meta_field(meta, "archive", marchive, sizeof(marchive)) ||
        !extract_meta_field(meta, "public-key", mpk, sizeof(mpk)) ||
        !extract_meta_field(meta, "signature", msig, sizeof(msig))) {
        free(meta);
        fprintf(stderr, "error LI-LOCK-0001: incomplete index metadata\n");
        return 1;
    }
    free(meta);
    uint8_t pk[32];
    uint8_t sig[64];
    if (strlen(mpk) < 64 || !li_hex_decode(mpk, pk, 32) ||
        strlen(msig) != 128 || !li_hex_decode(msig, sig, 64)) {
        fprintf(stderr, "error LI-LOCK-0003: invalid metadata key or signature\n");
        return 1;
    }
    char sigmsg[256];
    meta_sig_message(mname, mver, msum, sigmsg, sizeof(sigmsg));
    if (!li_ed25519_verify(pk, sigmsg, strlen(sigmsg), sig)) {
        fprintf(stderr, "error LI-LOCK-0003: metadata signature verification failed\n");
        return 1;
    }
    char archive_path[2048];
    snprintf(archive_path, sizeof(archive_path), "%s/%s", index_dir, marchive);
    char hex[65];
    if (!sha256_file_hex(archive_path, hex)) {
        fprintf(stderr, "error LI-LOCK-0001: cannot read package archive\n");
        return 1;
    }
    char want[80];
    snprintf(want, sizeof(want), "sha256:%s", hex);
    if (strcmp(want, msum) != 0) {
        fprintf(stderr, "error LI-LOCK-0003: package checksum mismatch\n");
        return 1;
    }
    char objdir[2048];
    snprintf(objdir, sizeof(objdir), "%s/objects", store_dir);
    li_mkdir(store_dir);
    li_mkdir(objdir);
    char objpath[2048];
    fmt_buf(objpath, sizeof(objpath), "%s/%s", objdir, hex);
    char *arcode = NULL;
    size_t arlen = 0;
    if (!li_tool_read_file(archive_path, &arcode, &arlen) ||
        !write_file_mkdirs(objpath, arcode, arlen)) {
        free(arcode);
        fprintf(stderr, "error LI-LOCK-0001: cannot store package object\n");
        return 1;
    }
    free(arcode);
    char dest[2048];
    snprintf(dest, sizeof(dest), "%s/packages/%s/%s", store_dir, mname, mver);
    char code[24] = "";
    char msg[256] = "";
    if (!extract_archive_to(archive_path, dest, pk, code, msg)) {
        fprintf(stderr, "error %s: %s\n", code, msg);
        return 1;
    }
    printf("installed: %s %s -> %s\n", mname, mver, dest);
    return 0;
}

int li_cmd_keygen(int argc, char **argv)
{
    const char *prefix = NULL;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            prefix = argv[++i];
        }
    }
    if (prefix == NULL) {
        fprintf(stderr, "usage: li keygen --out <prefix>\n");
        return 2;
    }
    uint8_t seed[32];
    int fd = open("/dev/urandom", O_RDONLY);
    bool got = false;
    if (fd >= 0) {
        ssize_t r = read(fd, seed, 32);
        close(fd);
        got = r == 32;
    }
    if (!got) {
        fprintf(stderr, "error LI-LOCK-0003: cannot obtain secure random seed\n");
        return 1;
    }
    uint8_t pk[32];
    if (!li_ed25519_pubkey(seed, pk)) {
        fprintf(stderr, "error LI-LOCK-0003: key derivation failed\n");
        return 1;
    }
    char seedhex[65];
    char pkhex[65];
    li_hex_encode(seed, 32, seedhex);
    li_hex_encode(pk, 32, pkhex);
    char keypath[1024];
    char pubpath[1024];
    snprintf(keypath, sizeof(keypath), "%s.key", prefix);
    snprintf(pubpath, sizeof(pubpath), "%s.pub", prefix);
    sbuf sb;
    sb_init(&sb);
    sb_addf(&sb, "%s\n", seedhex);
    if (!write_file_mkdirs(keypath, sb.data, sb.len)) {
        sb_free(&sb);
        fprintf(stderr, "error LI-LOCK-0001: cannot write key file\n");
        return 1;
    }
#ifdef _WIN32
    _chmod(keypath, 0600);
#else
    chmod(keypath, 0600);
#endif
    sb_free(&sb);
    sb_init(&sb);
    sb_addf(&sb, "%s\n", pkhex);
    if (!write_file_mkdirs(pubpath, sb.data, sb.len)) {
        sb_free(&sb);
        fprintf(stderr, "error LI-LOCK-0001: cannot write public key file\n");
        return 1;
    }
    sb_free(&sb);
    printf("keygen: %s\npublic-key: %s\n", keypath, pkhex);
    return 0;
}
