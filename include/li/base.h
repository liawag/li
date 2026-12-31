/* 中文：li 编译器基础库头文件：区域分配器、可增长缓冲区与字符串视图。 */
/* English: li compiler foundation header: arena allocator, growable buffer, and string view. */
#ifndef LI_BASE_H
#define LI_BASE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* 中文：区域分配器；所有分配随区域一次性释放，不单独 free。 */
/* English: Arena allocator; all allocations are released with the arena, never freed individually. */
typedef struct li_arena_block li_arena_block;

typedef struct {
    li_arena_block *head;
    size_t block_size;
} li_arena;

/* 中文：初始化区域；block_size 为 0 时使用默认块大小。失败返回 false。 */
/* English: Initialize an arena; block_size 0 selects the default block size. Returns false on failure. */
bool li_arena_init(li_arena *arena, size_t block_size);

/* 中文：在区域内分配 size 字节并按 align 对齐；失败返回 NULL。 */
/* English: Allocate size bytes in the arena with alignment align; returns NULL on failure. */
void *li_arena_alloc(li_arena *arena, size_t size, size_t align);

/* 中文：分配并清零 count * size 字节；乘法溢出或失败返回 NULL。 */
/* English: Allocate and zero count * size bytes; returns NULL on overflow or failure. */
void *li_arena_calloc(li_arena *arena, size_t count, size_t size, size_t align);

/* 中文：复制 n 字节并追加 NUL 终止符；失败返回 NULL。 */
/* English: Copy n bytes and append a NUL terminator; returns NULL on failure. */
char *li_arena_strndup(li_arena *arena, const char *s, size_t n);

/* 中文：释放区域的全部内存块并将区域重置为空。 */
/* English: Free all arena blocks and reset the arena to empty. */
void li_arena_destroy(li_arena *arena);

/* 中文：可增长字节缓冲区；oom 标志在任一次扩容失败后保持为 true。 */
/* English: Growable byte buffer; the oom flag stays true after any failed growth. */
typedef struct {
    uint8_t *data;
    size_t len;
    size_t cap;
    bool oom;
} li_buf;

void li_buf_init(li_buf *buf);
bool li_buf_reserve(li_buf *buf, size_t extra);
bool li_buf_append(li_buf *buf, const void *data, size_t len);
bool li_buf_append_byte(li_buf *buf, uint8_t byte);
void li_buf_free(li_buf *buf);

/* 中文：非拥有字符串视图。 */
/* English: Non-owning string view. */
typedef struct {
    const char *data;
    size_t len;
} li_strview;

li_strview li_sv(const char *s);
li_strview li_sv_n(const char *s, size_t len);
bool li_sv_eq(li_strview a, li_strview b);
int li_sv_cmp(li_strview a, li_strview b);

#endif /* LI_BASE_H */
