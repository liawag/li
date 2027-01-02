/* 中文：增量编译缓存实现：二进制缓存格式的读写与校验，全部有界解析，损坏即拒绝。
 * English: Incremental-compile cache implementation: binary cache format read/write
 * and validation, fully bounded parsing, reject on any corruption. */
#include "li/cache.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LI_CACHE_MAGIC "LIINC"

/* 中文：小端写入辅助。 / English: little-endian write helpers. */
static void put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void put_u32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++) {
        p[i] = (uint8_t)((v >> (8 * i)) & 0xFFu);
    }
}

static void put_u64(uint8_t *p, uint64_t v)
{
    for (int i = 0; i < 8; i++) {
        p[i] = (uint8_t)((v >> (8 * i)) & 0xFFu);
    }
}

static uint16_t get_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t get_u32(const uint8_t *p)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) {
        v |= (uint32_t)p[i] << (8 * i);
    }
    return v;
}

static uint64_t get_u64(const uint8_t *p)
{
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) {
        v |= (uint64_t)p[i] << (8 * i);
    }
    return v;
}

uint64_t li_fnv1a64(const uint8_t *data, size_t len)
{
    uint64_t h = (uint64_t)0xcbf29ce484222325ULL;
    for (size_t i = 0; i < len; i++) {
        h ^= (uint64_t)data[i];
        h *= (uint64_t)0x100000001b3ULL;
    }
    return h;
}

/* 中文：把标量字段按小端混入哈希，保证跨平台确定性。 */
/* English: Mix scalar fields into the hash little-endian for cross-platform determinism. */
static void hash_u64(uint64_t *h, uint64_t v)
{
    uint8_t b[8];
    put_u64(b, v);
    *h = li_fnv1a64(b, sizeof(b)) ^ (*h * (uint64_t)0x100000001b3ULL);
}

uint64_t li_hash_ir_function(const li_ir_function *fn)
{
    uint64_t h = (uint64_t)0xcbf29ce484222325ULL;
    if (fn == NULL) {
        return h;
    }
    hash_u64(&h, (uint64_t)fn->temp_count);
    hash_u64(&h, (uint64_t)fn->label_count);
    hash_u64(&h, (uint64_t)fn->insn_count);
    if (fn->return_type != NULL) {
        hash_u64(&h, (uint64_t)fn->return_type->kind);
    } else {
        hash_u64(&h, (uint64_t)UINT32_MAX);
    }
    for (size_t i = 0; i < fn->insn_count; i++) {
        const li_ir_insn *in = &fn->insns[i];
        hash_u64(&h, (uint64_t)in->op);
        hash_u64(&h, (uint64_t)(int64_t)in->dst);
        hash_u64(&h, (uint64_t)(int64_t)in->src1);
        hash_u64(&h, (uint64_t)(int64_t)in->src2);
        hash_u64(&h, (uint64_t)in->imm);
        hash_u64(&h, in->fimm);
        hash_u64(&h, (uint64_t)in->flags);
        hash_u64(&h, (uint64_t)in->arg_count);
        hash_u64(&h, (uint64_t)in->callee_len);
        if (in->callee != NULL && in->callee_len != 0) {
            h = li_fnv1a64((const uint8_t *)in->callee, in->callee_len) ^
                (h * (uint64_t)0x100000001b3ULL);
        }
        for (uint16_t a = 0; a < in->arg_count; a++) {
            hash_u64(&h, (uint64_t)(int64_t)in->args[a]);
        }
    }
    return h;
}

/* 中文：有界读取整个文件。 / English: read a whole file with bounds. */
static bool read_whole_file(const char *path, uint8_t **data, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return false;
    }
    size_t cap = 4096;
    size_t n = 0;
    uint8_t *buf = (uint8_t *)malloc(cap);
    if (buf == NULL) {
        fclose(f);
        return false;
    }
    for (;;) {
        if (n == cap) {
            if (cap > (size_t)-1 / 2) {
                free(buf);
                fclose(f);
                return false;
            }
            cap *= 2;
            uint8_t *nb = (uint8_t *)realloc(buf, cap);
            if (nb == NULL) {
                free(buf);
                fclose(f);
                return false;
            }
            buf = nb;
        }
        size_t r = fread(buf + n, 1, cap - n, f);
        n += r;
        if (r == 0) {
            break;
        }
    }
    bool ok = ferror(f) == 0;
    fclose(f);
    if (!ok) {
        free(buf);
        return false;
    }
    *data = buf;
    *len = n;
    return true;
}

void li_cache_free(li_cache *cache)
{
    if (cache == NULL) {
        return;
    }
    free(cache->data);
    free(cache->entries);
    free(cache->buckets);
    memset(cache, 0, sizeof(*cache));
}

bool li_cache_load(const char *path, li_cache *out)
{
    if (path == NULL || out == NULL) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    uint8_t *data = NULL;
    size_t len = 0;
    if (!read_whole_file(path, &data, &len)) {
        return false;
    }
    /* 中文：头布局：magic(5) + fmt(2) + options_hash(8) + source_hash(8) +
     *      image_len(8) + image + entry_count(4) + entries。 */
    /* English: header layout: magic(5) + fmt(2) + options_hash(8) +
     *      source_hash(8) + image_len(8) + image + entry_count(4) + entries. */
    size_t header = 5u + 2u + 8u + 8u + 8u + 4u;
    if (len < header || memcmp(data, LI_CACHE_MAGIC, 5) != 0) {
        free(data);
        return false;
    }
    uint16_t fmt = get_u16(data + 5);
    if (fmt != LI_CACHE_FORMAT_VERSION) {
        free(data);
        return false;
    }
    size_t pos = 7;
    out->options_hash = get_u64(data + pos);
    pos += 8;
    out->source_hash = get_u64(data + pos);
    pos += 8;
    uint64_t image_len = get_u64(data + pos);
    pos += 8;
    if (image_len > len - pos) {
        free(data);
        return false;
    }
    out->image = data + pos;
    out->image_len = (size_t)image_len;
    pos += (size_t)image_len;
    uint32_t entry_count = get_u32(data + pos);
    pos += 4;
    if (entry_count > len - pos) {
        free(data);
        return false;
    }
    out->entries = (li_cache_entry *)calloc(entry_count, sizeof(li_cache_entry));
    if (out->entries == NULL && entry_count != 0) {
        free(data);
        memset(out, 0, sizeof(*out));
        return false;
    }
    for (uint32_t i = 0; i < entry_count; i++) {
        if (len - pos < 2) {
            goto corrupt;
        }
        uint16_t name_len = get_u16(data + pos);
        pos += 2;
        if (name_len == 0 || len - pos < (size_t)name_len + 16u) {
            goto corrupt;
        }
        const char *name = (const char *)data + pos;
        bool nul_ok = memchr(name, '\0', name_len) == NULL;
        pos += name_len;
        uint64_t ir_hash = get_u64(data + pos);
        pos += 8;
        uint64_t blob_len = get_u64(data + pos);
        pos += 8;
        if (blob_len > len - pos || !nul_ok) {
            goto corrupt;
        }
        out->entries[i].name = name;
        out->entries[i].name_len = name_len;
        out->entries[i].ir_hash = ir_hash;
        out->entries[i].blob = data + pos;
        out->entries[i].blob_len = (size_t)blob_len;
        pos += (size_t)blob_len;
    }
    /* 中文：按名字哈希建开放寻址索引，查找 O(1)，避免大项目 O(n²) 线性扫描。 */
    /* English: build an open-addressing index by name hash for O(1) lookup, avoiding O(n^2) scans on large projects. */
    if (entry_count != 0) {
        /* 中文：桶数取 2 的幂（向上取整且至少 2 倍条目数），否则位掩码会破坏线性探测遍历性。 */
        /* English: round the bucket count up to a power of two (at least 2x entries); otherwise the bitmask breaks linear-probe coverage. */
        size_t bucket_count = 16;
        while (bucket_count < entry_count * 2u) {
            bucket_count <<= 1;
        }
        size_t *buckets = (size_t *)malloc(bucket_count * sizeof(size_t));
        if (buckets == NULL) {
            goto corrupt;
        }
        for (size_t i = 0; i < bucket_count; i++) {
            buckets[i] = (size_t)-1;
        }
        for (uint32_t i = 0; i < entry_count; i++) {
            uint64_t nh = li_fnv1a64((const uint8_t *)out->entries[i].name,
                                     out->entries[i].name_len);
            size_t slot = (size_t)nh & (bucket_count - 1u);
            while (buckets[slot] != (size_t)-1) {
                slot = (slot + 1u) & (bucket_count - 1u);
            }
            buckets[slot] = i;
        }
        out->buckets = buckets;
        out->bucket_count = bucket_count;
    }
    out->data = data;
    out->len = len;
    out->entry_count = entry_count;
    return true;

corrupt:
    free(out->entries);
    free(data);
    memset(out, 0, sizeof(*out));
    return false;
}

bool li_cache_find(const li_cache *cache, const char *name, size_t name_len,
                   uint64_t ir_hash, li_object *out)
{
    if (cache == NULL || name == NULL || out == NULL ||
        cache->buckets == NULL || name_len == 0) {
        return false;
    }
    uint64_t nh = li_fnv1a64((const uint8_t *)name, name_len);
    size_t slot = (size_t)nh & (cache->bucket_count - 1u);
    for (size_t probe = 0; probe < cache->bucket_count; probe++) {
        size_t idx = cache->buckets[slot];
        if (idx == (size_t)-1) {
            return false;
        }
        const li_cache_entry *e = &cache->entries[idx];
        if (e->name_len == name_len && memcmp(e->name, name, name_len) == 0) {
            if (e->ir_hash != ir_hash) {
                return false;
            }
            return li_object_decode(e->blob, e->blob_len, out);
        }
        slot = (slot + 1u) & (cache->bucket_count - 1u);
    }
    return false;
}

bool li_cache_save(const char *path, uint64_t source_hash,
                   uint64_t options_hash, const uint8_t *image,
                   size_t image_len, const li_ir_module *module,
                   const li_object *objects)
{
    if (path == NULL || (module != NULL && module->fn_count != 0 &&
                         objects == NULL)) {
        return false;
    }
    size_t entry_count = module != NULL ? module->fn_count : 0;
    /* 中文：计算总大小。 / English: compute the total size. */
    size_t total = 5u + 2u + 8u + 8u + 8u + image_len + 4u;
    for (size_t i = 0; i < entry_count; i++) {
        const li_object *obj = &objects[i];
        li_buf blob;
        if (!li_object_encode(obj, &blob)) {
            return false;
        }
        total += 2u + module->fns[i].name_len + 8u + 8u + blob.len;
        li_buf_free(&blob);
    }
    uint8_t *buf = (uint8_t *)malloc(total);
    if (buf == NULL) {
        return false;
    }
    size_t pos = 0;
    memcpy(buf + pos, LI_CACHE_MAGIC, 5);
    pos += 5;
    put_u16(buf + pos, LI_CACHE_FORMAT_VERSION);
    pos += 2;
    put_u64(buf + pos, options_hash);
    pos += 8;
    put_u64(buf + pos, source_hash);
    pos += 8;
    put_u64(buf + pos, (uint64_t)image_len);
    pos += 8;
    if (image_len != 0) {
        memcpy(buf + pos, image, image_len);
        pos += image_len;
    }
    put_u32(buf + pos, (uint32_t)entry_count);
    pos += 4;
    bool ok = true;
    for (size_t i = 0; i < entry_count && ok; i++) {
        const li_object *obj = &objects[i];
        const li_ir_function *fn = &module->fns[i];
        li_buf blob;
        if (!li_object_encode(obj, &blob)) {
            ok = false;
            break;
        }
        if (fn->name_len == 0 || fn->name_len > UINT16_MAX ||
            memchr(fn->name, '\0', fn->name_len) != NULL) {
            li_buf_free(&blob);
            ok = false;
            break;
        }
        put_u16(buf + pos, (uint16_t)fn->name_len);
        pos += 2;
        memcpy(buf + pos, fn->name, fn->name_len);
        pos += fn->name_len;
        put_u64(buf + pos, li_hash_ir_function(fn));
        pos += 8;
        put_u64(buf + pos, (uint64_t)blob.len);
        pos += 8;
        if (blob.len != 0) {
            memcpy(buf + pos, blob.data, blob.len);
            pos += blob.len;
        }
        li_buf_free(&blob);
    }
    if (!ok || pos != total) {
        free(buf);
        return false;
    }
    /* 中文：临时文件 + rename 原子替换。 / English: temp file plus atomic rename. */
    char *tmp = (char *)malloc(strlen(path) + 8);
    if (tmp == NULL) {
        free(buf);
        return false;
    }
    sprintf(tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    bool wrote = false;
    if (f != NULL) {
        wrote = fwrite(buf, 1, total, f) == total;
        if (fclose(f) != 0) {
            wrote = false;
        }
    }
    if (!wrote || rename(tmp, path) != 0) {
        remove(tmp);
        free(tmp);
        free(buf);
        return false;
    }
    free(tmp);
    free(buf);
    return true;
}
