/* 中文：JSON-RPC/DAP 帧与 JSON 读取辅助实现。 */
/* English: JSON-RPC/DAP framing and JSON reader helpers. */
#include "li/protocol.h"

#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

char *li_proto_read_message(FILE *in, size_t *len_out)
{
    size_t content_length = 0;
    char line[256];
    bool saw_header = false;
    for (;;) {
        if (fgets(line, sizeof(line), in) == NULL) {
            return NULL;
        }
        if (strcmp(line, "\r\n") == 0 || strcmp(line, "\n") == 0) {
            if (saw_header) {
                break;
            }
            continue;
        }
        saw_header = true;
        if (strncmp(line, "Content-Length:", 15) == 0) {
            long v = strtol(line + 15, NULL, 10);
            if (v > 0) {
                content_length = (size_t)v;
            }
        }
    }
    if (content_length == 0) {
        return NULL;
    }
    char *body = (char *)malloc(content_length + 1);
    if (body == NULL) {
        return NULL;
    }
    size_t got = fread(body, 1, content_length, in);
    body[got] = '\0';
    if (got != content_length) {
        free(body);
        return NULL;
    }
    if (len_out != NULL) {
        *len_out = got;
    }
    return body;
}

bool li_proto_write_message(FILE *out, const char *json, size_t len)
{
    if (fprintf(out, "Content-Length: %zu\r\n\r\n", len) < 0) {
        return false;
    }
    if (fwrite(json, 1, len, out) != len) {
        return false;
    }
    fflush(out);
    return true;
}

void li_json_escape(const char *s, size_t len, char *out, size_t cap)
{
    size_t j = 0;
    if (cap == 0) {
        return;
    }
    for (size_t i = 0; i < len && j + 7 < cap; i++) {
        unsigned char c = (unsigned char)s[i];
        switch (c) {
        case '"': out[j++] = '\\'; out[j++] = '"'; break;
        case '\\': out[j++] = '\\'; out[j++] = '\\'; break;
        case '\n': out[j++] = '\\'; out[j++] = 'n'; break;
        case '\r': out[j++] = '\\'; out[j++] = 'r'; break;
        case '\t': out[j++] = '\\'; out[j++] = 't'; break;
        case '\b': out[j++] = '\\'; out[j++] = 'b'; break;
        case '\f': out[j++] = '\\'; out[j++] = 'f'; break;
        default:
            if (c < 0x20) {
                j += (size_t)snprintf(out + j, cap - j, "\\u%04x", c);
            } else {
                out[j++] = (char)c;
            }
            break;
        }
    }
    out[j] = '\0';
}

static const char *find_key(const char *json, const char *key)
{
    char pattern[128];
    size_t klen = strlen(key);
    if (klen + 3 >= sizeof(pattern)) {
        return NULL;
    }
    pattern[0] = '"';
    memcpy(pattern + 1, key, klen);
    pattern[klen + 1] = '"';
    pattern[klen + 2] = '\0';
    const char *p = json;
    while ((p = strstr(p, pattern)) != NULL) {
        const char *q = p + klen + 2;
        while (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r') {
            q++;
        }
        if (*q == ':') {
            q++;
            while (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r') {
                q++;
            }
            return q;
        }
        p += klen + 2;
    }
    return NULL;
}

static int hex_val(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool li_json_get_string(const char *json, const char *key, char *out,
                        size_t cap)
{
    if (json == NULL || key == NULL || out == NULL || cap == 0) {
        return false;
    }
    const char *q = find_key(json, key);
    if (q == NULL || *q != '"') {
        return false;
    }
    q++;
    size_t j = 0;
    while (*q != '\0' && *q != '"') {
        unsigned char c = (unsigned char)*q++;
        if (c == '\\') {
            char e = *q++;
            switch (e) {
            case '"': c = '"'; break;
            case '\\': c = '\\'; break;
            case '/': c = '/'; break;
            case 'n': c = '\n'; break;
            case 'r': c = '\r'; break;
            case 't': c = '\t'; break;
            case 'b': c = '\b'; break;
            case 'f': c = '\f'; break;
            case 'u': {
                int h0 = hex_val(q[0]);
                int h1 = hex_val(q[1]);
                int h2 = hex_val(q[2]);
                int h3 = hex_val(q[3]);
                if (h0 < 0 || h1 < 0 || h2 < 0 || h3 < 0) {
                    return false;
                }
                q += 4;
                uint32_t cp = (uint32_t)((h0 << 12) | (h1 << 8) | (h2 << 4) | h3);
                if (cp < 0x80) {
                    c = (unsigned char)cp;
                } else if (cp < 0x800) {
                    if (j + 2 >= cap) break;
                    out[j++] = (char)(0xC0 | (cp >> 6));
                    c = (unsigned char)(0x80 | (cp & 0x3F));
                } else {
                    if (j + 3 >= cap) break;
                    out[j++] = (char)(0xE0 | (cp >> 12));
                    out[j++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                    c = (unsigned char)(0x80 | (cp & 0x3F));
                }
                break;
            }
            default: c = (unsigned char)e; break;
            }
        }
        if (j + 1 >= cap) {
            return false;
        }
        out[j++] = (char)c;
    }
    if (*q != '"') {
        return false;
    }
    out[j] = '\0';
    return true;
}

bool li_json_get_int(const char *json, const char *key, long *out)
{
    if (out == NULL) {
        return false;
    }
    const char *q = find_key(json, key);
    if (q == NULL) {
        return false;
    }
    char *end = NULL;
    long v = strtol(q, &end, 10);
    if (end == q) {
        return false;
    }
    *out = v;
    return true;
}

bool li_json_get_id(const char *json, char *out, size_t cap)
{
    if (cap == 0) {
        return false;
    }
    const char *q = find_key(json, "id");
    if (q == NULL) {
        return false;
    }
    size_t j = 0;
    if (*q == '"') {
        if (j + 1 < cap) out[j++] = *q;
        q++;
        while (*q != '"' && *q != '\0' && j + 2 < cap) {
            if (*q == '\\' && q[1] != '\0') {
                out[j++] = *q++;
            }
            out[j++] = *q++;
        }
        if (*q == '"' && j + 1 < cap) {
            out[j++] = '"';
            q++;
        }
    } else {
        while ((*q == '-' || isdigit((unsigned char)*q)) && j + 1 < cap) {
            out[j++] = *q++;
        }
    }
    out[j] = '\0';
    return j > 0;
}
