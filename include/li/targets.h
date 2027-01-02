/* 中文：机器可读目标描述（M6）：三元组查询、默认目标、描述哈希。
 *      目标表由 scripts/gen_targets.py 从冻结的 targets/targets.json 生成，
 *      编译器自身不读取外部文件；哈希进入增量编译缓存键（规格 targets §3.4）。
 * English: Machine-readable target descriptions (M6): triple lookup, default
 *      target, and description hashes. The table is generated from the frozen
 *      targets/targets.json by scripts/gen_targets.py; the compiler itself reads
 *      no external files. The hash enters the incremental-compile cache key
 *      (targets spec §3.4). */
#ifndef LI_TARGETS_H
#define LI_TARGETS_H

#include "li/base.h"

#include <stddef.h>
#include <stdint.h>

/* 中文：目标描述（与 targets/targets.json 字段一一对应）。 */
/* English: Target description (one-to-one with targets/targets.json fields). */
typedef struct {
    const char *triple;
    int tier;               /* 中文：1/2/3，见 Tier 矩阵。 / English: 1/2/3 per the Tier matrix. */
    const char *arch;
    int pointer_width;      /* 中文：32 或 64。 / English: 32 or 64. */
    const char *endianness; /* 中文："little" 或 "big"。 / English: "little" or "big". */
    const char *os_family;
    const char *abi;
    const char *object_format;
    const char *executable_format;
    const char *entry_symbol;
    const char *backend;    /* 中文："x86_64"/"aarch64"/.../"none"。 / English: "x86_64"/"aarch64"/.../"none". */
    const char *verification;
    const char **features;
    size_t feature_count;
    uint64_t description_hash; /* 中文：FNV-1a 64，规范化字段串（scripts/gen_targets.py 同式）。 / English: FNV-1a 64 over the canonical field string (same formula as scripts/gen_targets.py). */
} li_target_desc;

/* 中文：返回目标数据库条目数。 / English: Return the number of target-database entries. */
size_t li_target_count(void);

/* 中文：按三元组精确查找；未找到返回 NULL。 / English: Exact lookup by triple; NULL when missing. */
const li_target_desc *li_target_find(const char *triple, size_t triple_len);

/* 中文：默认目标（宿主目标 x86_64-unknown-linux-gnu，M4 起固定）。 */
/* English: Default target (host target x86_64-unknown-linux-gnu, fixed since M4). */
const li_target_desc *li_target_default(void);

/* 中文：按下标取条目；越界返回 NULL。 / English: Entry by index; NULL when out of range. */
const li_target_desc *li_target_at(size_t index);

/* 中文：对任意字节串计算 FNV-1a 64（目标描述哈希与缓存键共用）。 */
/* English: FNV-1a 64 over arbitrary bytes (shared by target-hash and cache keys). */
uint64_t li_fnv1a64(const uint8_t *data, size_t len);

#endif /* LI_TARGETS_H */
