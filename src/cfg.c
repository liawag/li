/* 中文：@cfg 谓词求值（LI-SPEC-LANG-110 §1–§6）。只读显式构建配置与目标描述，
 *      不读取宿主环境、时间、随机数或网络；目标特性名按规范命名空间校验。
 * English: @cfg predicate evaluation (LI-SPEC-LANG-110 §1–§6). Reads only the
 *      explicit build configuration and target description; never host
 *      environment, time, randomness, or network. Feature names are checked
 *      against the normative namespace. */
#include "li/cfg.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *s;
    size_t len;
    size_t pos;
    const li_cfg_config *cfg;
    li_cfg_diag *err;
    bool failed;
} pred_parser;

static const char *const known_features[] = {
    "threads",
    "atomic.8", "atomic.16", "atomic.32", "atomic.64", "atomic.128",
    "atomic.fence",
    "float.f16", "float.f32", "float.f64", "float.f128",
    "simd.64", "simd.128", "simd.256", "simd.512",
    "unwind", "alloc", "std", "os", "bare_metal", "uefi"
};

bool li_cfg_known_target_feature(const char *name, size_t len)
{
    for (size_t i = 0; i < sizeof(known_features) / sizeof(known_features[0]);
         i++) {
        if (strlen(known_features[i]) == len &&
            memcmp(known_features[i], name, len) == 0) {
            return true;
        }
    }
    return false;
}

static void cfg_fail(pred_parser *p, const char *code, const char *fmt, ...)
{
    if (p->failed) {
        return;
    }
    p->failed = true;
    if (p->err == NULL) {
        return;
    }
    snprintf(p->err->code, sizeof(p->err->code), "%s", code);
    p->err->line = 0;
    p->err->col = 0;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(p->err->message, sizeof(p->err->message), fmt, ap);
    va_end(ap);
}

/* 中文：判断目标是否声明了某个规范特性。targets.json 的范围简写（如
 *      "atomic.8..64"、"float.f32/f64"）在此展开为规范 §1 的原子特性名。 */
/* English: Whether the target declares a normative feature. Range shorthands in
 *      targets.json (e.g. "atomic.8..64", "float.f32/f64") are expanded here
 *      into the atomic §1 feature names. */
static bool target_has_feature(const li_target_desc *t, const char *name,
                               size_t len)
{
    if (t == NULL) {
        return false;
    }
    static const int atomic_widths[] = { 8, 16, 32, 64, 128 };
    for (size_t i = 0; i < t->feature_count; i++) {
        const char *f = t->features[i];
        /* 中文：公共前缀取第一段到第一个 '.'（含），用于 "float.f32/f64"、
         *      "simd.64/128/256" 这类共享前缀的简写。 */
        /* English: common prefix up to and including the first '.' of the first
         *      segment, used by shorthands like "float.f32/f64" and "simd.64/128/256". */
        char base[32];
        size_t baselen = 0;
        const char *first_dot = strchr(f, '.');
        if (first_dot != NULL) {
            baselen = (size_t)(first_dot - f) + 1;
            if (baselen >= sizeof(base)) {
                continue;
            }
            memcpy(base, f, baselen);
            base[baselen] = '\0';
        }
        const char *seg = f;
        bool first_seg = true;
        while (seg != NULL) {
            const char *slash = strchr(seg, '/');
            size_t seglen = slash != NULL ? (size_t)(slash - seg)
                                          : strlen(seg);
            const char *dots = NULL;
            for (size_t k = 0; k + 1 < seglen; k++) {
                if (seg[k] == '.' && seg[k + 1] == '.') {
                    dots = seg + k;
                    break;
                }
            }
            if (dots != NULL) {
                /* 中文：范围简写 "atomic.8..64"：prefix 为 ".." 前最后一个 '.' 及之前。 */
                /* English: range shorthand "atomic.8..64": prefix ends at the last '.' before "..". */
                char prefix[24];
                size_t plen = (size_t)(dots - seg);
                while (plen > 0 && seg[plen - 1] != '.') {
                    plen--;
                }
                if (plen == 0 || plen >= sizeof(prefix)) {
                    continue;
                }
                memcpy(prefix, seg, plen);
                prefix[plen] = '\0';
                int lo = atoi(seg + plen);
                int hi = atoi(dots + 2);
                for (size_t w = 0;
                     w < sizeof(atomic_widths) / sizeof(atomic_widths[0]);
                     w++) {
                    char buf[24];
                    int n = snprintf(buf, sizeof(buf), "%s%d", prefix,
                                     atomic_widths[w]);
                    if (atomic_widths[w] >= lo && atomic_widths[w] <= hi &&
                        (size_t)n == len && memcmp(name, buf, len) == 0) {
                        return true;
                    }
                }
            } else {
                char full[64];
                int n;
                if (first_seg) {
                    n = snprintf(full, sizeof(full), "%.*s", (int)seglen, seg);
                } else {
                    n = snprintf(full, sizeof(full), "%s%.*s", base,
                                 (int)seglen, seg);
                }
                if ((size_t)n == len && memcmp(name, full, len) == 0) {
                    return true;
                }
            }
            first_seg = false;
            seg = slash != NULL ? slash + 1 : NULL;
        }
    }
    return false;
}

static void skip_space(pred_parser *p)
{
    while (p->pos < p->len &&
           (p->s[p->pos] == ' ' || p->s[p->pos] == '\t' ||
            p->s[p->pos] == '\n' || p->s[p->pos] == '\r')) {
        p->pos++;
    }
}

static bool eat_char(pred_parser *p, char c)
{
    skip_space(p);
    if (p->pos < p->len && p->s[p->pos] == c) {
        p->pos++;
        return true;
    }
    return false;
}

static bool parse_ident(pred_parser *p, const char **out, size_t *out_len)
{
    skip_space(p);
    size_t start = p->pos;
    while (p->pos < p->len) {
        unsigned char c = (unsigned char)p->s[p->pos];
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                  (c >= '0' && c <= '9') || c == '_' || c == '.';
        if (!ok) {
            break;
        }
        p->pos++;
    }
    if (p->pos == start) {
        cfg_fail(p, "LI-CFG-0001", "expected identifier in @cfg predicate");
        return false;
    }
    *out = p->s + start;
    *out_len = p->pos - start;
    return true;
}

static bool parse_string(pred_parser *p, const char **out, size_t *out_len)
{
    if (!eat_char(p, '"')) {
        cfg_fail(p, "LI-CFG-0001", "expected string literal in @cfg predicate");
        return false;
    }
    size_t start = p->pos;
    while (p->pos < p->len && p->s[p->pos] != '"') {
        p->pos++;
    }
    if (p->pos >= p->len) {
        cfg_fail(p, "LI-CFG-0001", "unterminated string literal in @cfg");
        return false;
    }
    *out = p->s + start;
    *out_len = p->pos - start;
    p->pos++;
    return true;
}

/* 中文：递归下降解析谓词并返回值；语法/参数错误填 LI-CFG-0001/0002/0004。 */
/* English: Recursive-descent predicate parser returning its value; syntax or
 *      argument errors set LI-CFG-0001/0002/0004. */
static bool parse_pred_value(pred_parser *p)
{
    skip_space(p);
    if (eat_char(p, '(')) {
        bool v = parse_pred_value(p);
        if (p->failed) {
            return false;
        }
        if (!eat_char(p, ')')) {
            cfg_fail(p, "LI-CFG-0001", "expected ')' in @cfg predicate");
            return false;
        }
        return v;
    }
    const char *name;
    size_t nlen;
    if (!parse_ident(p, &name, &nlen)) {
        return false;
    }
    skip_space(p);
    if (p->pos < p->len && p->s[p->pos] == '(') {
        /* 中文：函数调用形式（all / any / not / target_has）。 */
        /* English: call form (all / any / not / target_has). */
        p->pos++;
        if (nlen == 3 && memcmp(name, "all", 3) == 0) {
            bool result = true;
            if (eat_char(p, ')')) {
                return true;
            }
            for (;;) {
                bool sub = parse_pred_value(p);
                if (p->failed) {
                    return false;
                }
                if (!sub) {
                    result = false;
                }
                if (eat_char(p, ')')) {
                    return result;
                }
                if (!eat_char(p, ',')) {
                    cfg_fail(p, "LI-CFG-0001",
                             "expected ',' or ')' in all()");
                    return false;
                }
            }
        }
        if (nlen == 3 && memcmp(name, "any", 3) == 0) {
            bool result = false;
            if (eat_char(p, ')')) {
                return false;
            }
            for (;;) {
                bool sub = parse_pred_value(p);
                if (p->failed) {
                    return false;
                }
                if (sub) {
                    result = true;
                }
                if (eat_char(p, ')')) {
                    return result;
                }
                if (!eat_char(p, ',')) {
                    cfg_fail(p, "LI-CFG-0001",
                             "expected ',' or ')' in any()");
                    return false;
                }
            }
        }
        if (nlen == 3 && memcmp(name, "not", 3) == 0) {
            bool sub = parse_pred_value(p);
            if (p->failed) {
                return false;
            }
            if (!eat_char(p, ')')) {
                cfg_fail(p, "LI-CFG-0001", "expected ')' after not()");
                return false;
            }
            return !sub;
        }
        if (nlen == 10 && memcmp(name, "target_has", 10) == 0) {
            const char *fname;
            size_t flen;
            if (!parse_string(p, &fname, &flen)) {
                return false;
            }
            if (!eat_char(p, ')')) {
                cfg_fail(p, "LI-CFG-0001", "expected ')' after target_has");
                return false;
            }
            if (!li_cfg_known_target_feature(fname, flen)) {
                cfg_fail(p, "LI-CFG-0001", "unknown target feature '%.*s'",
                         (int)flen, fname);
                return false;
            }
            return target_has_feature(p->cfg->target, fname, flen);
        }
        cfg_fail(p, "LI-CFG-0001", "unknown @cfg predicate '%.*s'",
                 (int)nlen, name);
        return false;
    }
    if (!eat_char(p, '=')) {
        cfg_fail(p, "LI-CFG-0001", "expected '=' after @cfg key '%.*s'",
                 (int)nlen, name);
        return false;
    }
    const char *val;
    size_t vlen;
    if (!parse_string(p, &val, &vlen)) {
        return false;
    }
    const li_cfg_config *c = p->cfg;
    const li_target_desc *t = c->target;
    if (t == NULL) {
        cfg_fail(p, "LI-CFG-0004", "missing target description");
        return false;
    }
#define KEY(s) (nlen == strlen(s) && memcmp(name, s, nlen) == 0)
#define VAL(s) (vlen == strlen(s) && memcmp(val, s, vlen) == 0)
    if (KEY("feature")) {
        for (size_t i = 0; i < c->feature_count; i++) {
            if (strlen(c->features[i]) == vlen &&
                memcmp(c->features[i], val, vlen) == 0) {
                return true;
            }
        }
        cfg_fail(p, "LI-CFG-0002", "undeclared package feature '%.*s'",
                 (int)vlen, val);
        return false;
    }
    if (KEY("target_os") || KEY("target_env") || KEY("target_abi") ||
        KEY("target_arch") || KEY("target_endian") ||
        KEY("target_pointer_width") || KEY("target_vendor") ||
        KEY("target_family")) {
        const char *actual = NULL;
        if (KEY("target_os")) {
            actual = t->os_family;
        } else if (KEY("target_env") || KEY("target_abi")) {
            actual = t->abi;
        } else if (KEY("target_arch")) {
            actual = t->arch;
        } else if (KEY("target_endian")) {
            actual = t->endianness;
            if (!VAL("little") && !VAL("big")) {
                cfg_fail(p, "LI-CFG-0001", "invalid target_endian '%.*s'",
                         (int)vlen, val);
                return false;
            }
        } else if (KEY("target_pointer_width")) {
            if (!VAL("16") && !VAL("32") && !VAL("64") && !VAL("128")) {
                cfg_fail(p, "LI-CFG-0001",
                         "invalid target_pointer_width '%.*s'", (int)vlen, val);
                return false;
            }
            return (vlen == 2 && val[0] == '6' && val[1] == '4' &&
                    t->pointer_width == 64) ||
                   (vlen == 2 && val[0] == '3' && val[1] == '2' &&
                    t->pointer_width == 32);
        } else if (KEY("target_vendor")) {
            const char *dash = strchr(t->triple, '-');
            if (dash != NULL) {
                const char *next = strchr(dash + 1, '-');
                if (next != NULL) {
                    size_t vlen2 = (size_t)(next - (dash + 1));
                    return vlen2 == vlen &&
                           memcmp(dash + 1, val, vlen) == 0;
                }
            }
            return false;
        } else { /* target_family */
            if (strcmp(t->os_family, "linux") == 0 ||
                strcmp(t->os_family, "darwin") == 0 ||
                strcmp(t->os_family, "freebsd") == 0 ||
                strcmp(t->os_family, "netbsd") == 0) {
                actual = "unix";
            } else if (strcmp(t->os_family, "windows") == 0) {
                actual = "windows";
            } else {
                actual = "none";
            }
        }
        if (actual == NULL) {
            return false;
        }
        return strlen(actual) == vlen && memcmp(actual, val, vlen) == 0;
    }
    if (KEY("panic")) {
        if (!VAL("abort") && !VAL("unwind")) {
            cfg_fail(p, "LI-CFG-0001", "invalid panic policy '%.*s'",
                     (int)vlen, val);
            return false;
        }
        bool bare_metal = target_has_feature(t, "bare_metal", 10);
        if (bare_metal) {
            /* 中文：裸机目标强制 panic=abort（LI-TARGET-0003）。 */
            /* English: bare-metal targets force panic=abort (LI-TARGET-0003). */
            return VAL("abort");
        }
        const char *policy = c->panic != NULL ? c->panic : "unwind";
        return strlen(policy) == vlen && memcmp(policy, val, vlen) == 0;
    }
    if (KEY("unwind")) {
        if (!VAL("true") && !VAL("false")) {
            cfg_fail(p, "LI-CFG-0001", "invalid unwind value '%.*s'",
                     (int)vlen, val);
            return false;
        }
        bool bare_metal = target_has_feature(t, "bare_metal", 10);
        bool want_unwind = !bare_metal &&
                           (c->panic == NULL || strcmp(c->panic, "unwind") == 0) &&
                           target_has_feature(t, "unwind", 6);
        return VAL("true") == want_unwind;
    }
    if (KEY("profile")) {
        if (!VAL("debug") && !VAL("release") && !VAL("aggressive")) {
            cfg_fail(p, "LI-CFG-0001", "invalid profile '%.*s'",
                     (int)vlen, val);
            return false;
        }
        const char *prof = c->profile != NULL ? c->profile : "debug";
        return strlen(prof) == vlen && memcmp(prof, val, vlen) == 0;
    }
    if (KEY("test") || KEY("proc_macro")) {
        if (!VAL("true") && !VAL("false")) {
            cfg_fail(p, "LI-CFG-0001", "invalid boolean value '%.*s'",
                     (int)vlen, val);
            return false;
        }
        bool actual = KEY("test") ? c->test : c->proc_macro;
        return VAL("true") == actual;
    }
#undef KEY
#undef VAL
    cfg_fail(p, "LI-CFG-0001", "unknown @cfg predicate '%.*s'",
             (int)nlen, name);
    return false;
}

int li_cfg_eval(const char *pred, size_t len, const li_cfg_config *cfg,
                li_cfg_diag *err)
{
    if (err != NULL) {
        memset(err, 0, sizeof(*err));
    }
    if (pred == NULL || cfg == NULL || cfg->target == NULL) {
        if (err != NULL) {
            snprintf(err->code, sizeof(err->code), "LI-CFG-0004");
            snprintf(err->message, sizeof(err->message),
                     "missing target description for @cfg");
        }
        return -1;
    }
    pred_parser p;
    memset(&p, 0, sizeof(p));
    p.s = pred;
    p.len = len;
    p.cfg = cfg;
    p.err = err;
    bool ok = parse_pred_value(&p);
    if (p.failed) {
        return -1;
    }
    skip_space(&p);
    if (p.pos != p.len) {
        if (err != NULL) {
            snprintf(err->code, sizeof(err->code), "LI-CFG-0001");
            snprintf(err->message, sizeof(err->message),
                     "unexpected trailing characters in @cfg predicate");
        }
        return -1;
    }
    return ok ? 1 : 0;
}

bool li_cfg_validate_target(const li_cfg_config *cfg, char *err, size_t err_cap)
{
    if (cfg == NULL || cfg->target == NULL) {
        snprintf(err, err_cap, "LI-CFG-0004: unknown target description");
        return false;
    }
    const li_target_desc *t = cfg->target;
    if (t->arch == NULL || t->os_family == NULL || t->abi == NULL ||
        t->endianness == NULL || t->object_format == NULL ||
        t->executable_format == NULL || t->entry_symbol == NULL ||
        t->backend == NULL || t->triple == NULL) {
        snprintf(err, err_cap,
                 "LI-CFG-0004: incomplete target description for '%s'",
                 t->triple != NULL ? t->triple : "(null)");
        return false;
    }
    if (target_has_feature(t, "bare_metal", 10)) {
        if (cfg->panic != NULL && strcmp(cfg->panic, "unwind") == 0) {
            snprintf(err, err_cap,
                     "LI-TARGET-0003: bare-metal target '%s' forces panic=abort",
                     t->triple);
            return false;
        }
        if (target_has_feature(t, "unwind", 6) ||
            target_has_feature(t, "std", 3)) {
            snprintf(err, err_cap,
                     "LI-CFG-0004: bare-metal target '%s' cannot declare unwind/std",
                     t->triple);
            return false;
        }
    }
    if (target_has_feature(t, "unwind", 6) &&
        !target_has_feature(t, "alloc", 5)) {
        snprintf(err, err_cap,
                 "LI-CFG-0004: target '%s' declares unwind without alloc",
                 t->triple);
        return false;
    }
    return true;
}
