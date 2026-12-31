/* 中文：li 编译器基础库实现。 */
/* English: Implementation of the li compiler foundation library. */
#include "li/base.h"

#include <stdalign.h>
#include <stdlib.h>
#include <string.h>

#define LI_ARENA_DEFAULT_BLOCK (64u * 1024u)

/* 中文：区域内存块；data 紧跟块头并按 max_align_t 对齐。 */
/* English: Arena block; data follows the header and is max_align_t aligned. */
struct li_arena_block {
    li_arena_block *next;
    size_t cap;
    size_t used;
    max_align_t align_anchor;
    unsigned char data[];
};

/* 中文：检查是否为 2 的幂且非零。 */
/* English: Check for a non-zero power of two. */
static bool is_power_of_two(size_t value)
{
    return value != 0 && (value & (value - 1)) == 0;
}

bool li_arena_init(li_arena *arena, size_t block_size)
{
    if (arena == NULL) {
        return false;
    }
    arena->head = NULL;
    arena->block_size = block_size == 0 ? LI_ARENA_DEFAULT_BLOCK : block_size;
    return true;
}

static li_arena_block *arena_new_block(li_arena *arena, size_t min_cap)
{
    size_t cap = arena->block_size;
    if (cap < min_cap) {
        cap = min_cap;
    }
    if (cap > SIZE_MAX - sizeof(li_arena_block)) {
        return NULL;
    }
    li_arena_block *block = (li_arena_block *)malloc(sizeof(li_arena_block) + cap);
    if (block == NULL) {
        return NULL;
    }
    block->next = arena->head;
    block->cap = cap;
    block->used = 0;
    arena->head = block;
    return block;
}

void *li_arena_alloc(li_arena *arena, size_t size, size_t align)
{
    if (arena == NULL || !is_power_of_two(align) || align > alignof(max_align_t)) {
        return NULL;
    }
    if (size == 0) {
        size = 1;
    }
    if (size > SIZE_MAX - (align - 1)) {
        return NULL;
    }

    li_arena_block *block = arena->head;
    size_t offset = 0;
    if (block != NULL) {
        offset = (block->used + (align - 1)) & ~(align - 1);
        if (offset < block->used || offset > block->cap || size > block->cap - offset) {
            block = NULL;
        }
    }
    if (block == NULL) {
        if (arena_new_block(arena, size + (align - 1)) == NULL) {
            return NULL;
        }
        block = arena->head;
        offset = 0;
    }
    block->used = offset + size;
    return (void *)(block->data + offset);
}

void *li_arena_calloc(li_arena *arena, size_t count, size_t size, size_t align)
{
    if (size != 0 && count > SIZE_MAX / size) {
        return NULL;
    }
    size_t total = count * size;
    void *ptr = li_arena_alloc(arena, total, align);
    if (ptr != NULL) {
        memset(ptr, 0, total);
    }
    return ptr;
}

char *li_arena_strndup(li_arena *arena, const char *s, size_t n)
{
    if (s == NULL || n == SIZE_MAX) {
        return NULL;
    }
    char *copy = (char *)li_arena_alloc(arena, n + 1, alignof(char));
    if (copy == NULL) {
        return NULL;
    }
    if (n != 0) {
        memcpy(copy, s, n);
    }
    copy[n] = '\0';
    return copy;
}

void li_arena_destroy(li_arena *arena)
{
    if (arena == NULL) {
        return;
    }
    li_arena_block *block = arena->head;
    while (block != NULL) {
        li_arena_block *next = block->next;
        free(block);
        block = next;
    }
    arena->head = NULL;
}

void li_buf_init(li_buf *buf)
{
    if (buf != NULL) {
        buf->data = NULL;
        buf->len = 0;
        buf->cap = 0;
        buf->oom = false;
    }
}

bool li_buf_reserve(li_buf *buf, size_t extra)
{
    if (buf == NULL || buf->oom) {
        return false;
    }
    if (extra > SIZE_MAX - buf->len) {
        buf->oom = true;
        return false;
    }
    size_t need = buf->len + extra;
    if (need <= buf->cap) {
        return true;
    }

    size_t new_cap = buf->cap == 0 ? 16 : buf->cap;
    while (new_cap < need) {
        if (new_cap > SIZE_MAX / 2) {
            new_cap = need;
            break;
        }
        new_cap *= 2;
    }
    uint8_t *grown = (uint8_t *)realloc(buf->data, new_cap);
    if (grown == NULL) {
        buf->oom = true;
        return false;
    }
    buf->data = grown;
    buf->cap = new_cap;
    return true;
}

bool li_buf_append(li_buf *buf, const void *data, size_t len)
{
    if (buf == NULL || buf->oom) {
        return false;
    }
    if (len == 0) {
        return true;
    }
    if (data == NULL) {
        return false;
    }
    if (!li_buf_reserve(buf, len)) {
        return false;
    }
    memcpy(buf->data + buf->len, data, len);
    buf->len += len;
    return true;
}

bool li_buf_append_byte(li_buf *buf, uint8_t byte)
{
    if (!li_buf_reserve(buf, 1)) {
        return false;
    }
    buf->data[buf->len++] = byte;
    return true;
}

void li_buf_free(li_buf *buf)
{
    if (buf == NULL) {
        return;
    }
    free(buf->data);
    buf->data = NULL;
    buf->len = 0;
    buf->cap = 0;
    buf->oom = false;
}

li_strview li_sv(const char *s)
{
    li_strview view;
    view.data = s;
    view.len = s == NULL ? 0 : strlen(s);
    return view;
}

li_strview li_sv_n(const char *s, size_t len)
{
    li_strview view;
    view.data = s;
    view.len = len;
    return view;
}

bool li_sv_eq(li_strview a, li_strview b)
{
    if (a.len != b.len) {
        return false;
    }
    if (a.len == 0) {
        return true;
    }
    return memcmp(a.data, b.data, a.len) == 0;
}

int li_sv_cmp(li_strview a, li_strview b)
{
    size_t n = a.len < b.len ? a.len : b.len;
    if (n != 0) {
        int cmp = memcmp(a.data, b.data, n);
        if (cmp != 0) {
            return cmp;
        }
    }
    if (a.len < b.len) {
        return -1;
    }
    if (a.len > b.len) {
        return 1;
    }
    return 0;
}
