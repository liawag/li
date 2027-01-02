/* 中文：li build 增量编译缓存：以“优化后 IR 哈希”为键复用按函数生成的 LIOBJ1 对象，
 *      并保存最终映像支持源码未变时的整图快速路径。缓存文件写在输出文件同目录
 *      （<output>.liinc），属于 fs.write 输出目录能力范围；损坏或缺席时静默回退冷编译。
 * English: Incremental-compile cache for li build: reuses per-function LIOBJ1 objects
 *      keyed by the optimized-IR hash, and stores the final image for a whole-image
 *      fast path when the source is unchanged. The cache file lives next to the output
 *      (<output>.liinc) within the fs.write output-directory scope; a corrupt or
 *      missing cache silently falls back to a cold compile. */
#ifndef LI_CACHE_H
#define LI_CACHE_H

#include "li/base.h"
#include "li/ir.h"
#include "li/object.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LI_CACHE_FORMAT_VERSION 1

typedef struct {
    const char *name; /* 中文：指向缓存缓冲区的函数名（NUL 结尾）。 / English: function name pointing into the cache buffer (NUL-terminated). */
    size_t name_len;
    uint64_t ir_hash;
    const uint8_t *blob; /* 中文：LIOBJ1 编码字节。 / English: LIOBJ1 encoded bytes. */
    size_t blob_len;
} li_cache_entry;

typedef struct {
    uint8_t *data; /* 中文：整个缓存文件的字节（拥有）。 / English: whole cache-file bytes (owned). */
    size_t len;
    uint64_t source_hash;
    uint64_t options_hash;
    const uint8_t *image; /* 中文：缓存的最终 ELF 映像（指向 data 内部）。 / English: cached final ELF image (points into data). */
    size_t image_len;
    li_cache_entry *entries; /* 中文：指向 data 内部的条目数组。 / English: entry array pointing into data. */
    size_t entry_count;
    size_t *buckets; /* 中文：按名字哈希的开放寻址索引（拥有）。 / English: open-addressing index by name hash (owned). */
    size_t bucket_count;
} li_cache;

/* 中文：FNV-1a 64 位哈希。 */
/* English: FNV-1a 64-bit hash. */
uint64_t li_fnv1a64(const uint8_t *data, size_t len);

/* 中文：对单个优化后 IR 函数计算确定性哈希（不含函数名；名字由条目键单独匹配）。 */
/* English: Compute a deterministic hash for one optimized IR function (name excluded; the name is matched separately as the entry key). */
uint64_t li_hash_ir_function(const li_ir_function *fn);

/* 中文：读取缓存文件；文件缺席、损坏或不完整时返回 false（调用方按冷编译继续）。 */
/* English: Load a cache file; returns false when absent, corrupt, or truncated (the caller continues with a cold compile). */
bool li_cache_load(const char *path, li_cache *out);

/* 中文：按函数名与 IR 哈希查找并解码缓存对象；未命中返回 false。 */
/* English: Look up and decode a cached object by function name and IR hash; returns false on a miss. */
bool li_cache_find(const li_cache *cache, const char *name, size_t name_len,
                   uint64_t ir_hash, li_object *out);

/* 中文：原子写出缓存文件（临时文件加重命名）；objects 为 NULL 时只保存整图。 */
/* English: Write the cache file atomically (temp file plus rename); when objects is NULL only the image is saved. */
bool li_cache_save(const char *path, uint64_t source_hash,
                   uint64_t options_hash, const uint8_t *image,
                   size_t image_len, const li_ir_module *module,
                   const li_object *objects);

/* 中文：释放缓存内存。 */
/* English: Free cache memory. */
void li_cache_free(li_cache *cache);

#endif /* LI_CACHE_H */
