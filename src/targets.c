/* 中文：机器可读目标描述实现：内置生成表与查询。
 * English: Machine-readable target description implementation: built-in generated table and lookups. */
#include "li/targets.h"

#include <string.h>

#include "li/base.h"
#include "target_table.gen.h"

/* 中文：li_target 表与 li_fnv1a64 可能在 cache.c 等处已有定义；此处只提供 targets.h 声明的接口。 */
/* English: li_target table and li_fnv1a64 may be defined elsewhere; this file only provides the targets.h interface. */

size_t li_target_count(void)
{
    return LI_TARGET_DB_COUNT;
}

const li_target_desc *li_target_at(size_t index)
{
    if (index >= LI_TARGET_DB_COUNT) {
        return NULL;
    }
    return &LI_TARGET_DB[index];
}

const li_target_desc *li_target_find(const char *triple, size_t triple_len)
{
    if (triple == NULL || triple_len == 0) {
        return NULL;
    }
    for (size_t i = 0; i < LI_TARGET_DB_COUNT; i++) {
        const li_target_desc *t = &LI_TARGET_DB[i];
        size_t len = strlen(t->triple);
        if (len == triple_len && memcmp(t->triple, triple, len) == 0) {
            return t;
        }
    }
    return NULL;
}

const li_target_desc *li_target_default(void)
{
    return li_target_find("x86_64-unknown-linux-gnu",
                          sizeof("x86_64-unknown-linux-gnu") - 1u);
}
