/* 中文：测试用分配失败注入库：通过 LI_ALLOC_FAIL_AT 指定第 N 次分配返回 NULL。 */
/* English: Test-only allocation failure injector: LI_ALLOC_FAIL_AT makes the Nth allocation return NULL. */
#define _GNU_SOURCE
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

extern void *__libc_malloc(size_t size);
extern void *__libc_calloc(size_t count, size_t size);
extern void *__libc_realloc(void *ptr, size_t size);

static long fail_at = -1;
static long alloc_count = 0;
static int initialized = 0;

static void alloc_init(void)
{
    if (initialized) return;
    initialized = 1;
    const char *env = getenv("LI_ALLOC_FAIL_AT");
    if (env != NULL && *env != '\0') {
        char *end = NULL;
        long value = strtol(env, &end, 10);
        if (end != env && value > 0) {
            fail_at = value;
        }
    }
}

static int should_fail(void)
{
    alloc_init();
    if (fail_at <= 0) return 0;
    alloc_count++;
    return alloc_count == fail_at;
}

void *malloc(size_t size)
{
    if (should_fail()) return NULL;
    return __libc_malloc(size);
}

void *calloc(size_t count, size_t size)
{
    if (should_fail()) return NULL;
    return __libc_calloc(count, size);
}

void *realloc(void *ptr, size_t size)
{
    if (should_fail()) return NULL;
    return __libc_realloc(ptr, size);
}
