/* 中文：基础库单元测试：区域分配器、缓冲区、字符串视图与失败路径。 */
/* English: Foundation library unit tests: arena allocator, buffer, string view, and failure paths. */
#include "li/base.h"

#include <stdalign.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int tests_run = 0;
static int tests_failed = 0;

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
            tests_failed++;                                                    \
        }                                                                      \
    } while (0)

static void test_arena_basic(void)
{
    tests_run++;
    li_arena arena;
    CHECK(li_arena_init(&arena, 64));
    int *a = (int *)li_arena_alloc(&arena, sizeof(int), _Alignof(int));
    CHECK(a != NULL);
    *a = 42;
    unsigned char *b = (unsigned char *)li_arena_alloc(&arena, 3, 1);
    CHECK(b != NULL);
    memset(b, 0xAB, 3);
    /* 中文：跨多个区块分配后旧指针仍有效。 */
    /* English: Old pointers stay valid after allocations span multiple blocks. */
    for (int i = 0; i < 200; i++) {
        void *p = li_arena_alloc(&arena, 16, _Alignof(max_align_t));
        CHECK(p != NULL);
        CHECK(((uintptr_t)p % _Alignof(max_align_t)) == 0);
    }
    int *c = (int *)li_arena_alloc(&arena, sizeof(int), _Alignof(int));
    CHECK(c != NULL);
    CHECK(*a == 42);
    CHECK(b[0] == 0xAB && b[2] == 0xAB);
    li_arena_destroy(&arena);
    CHECK(arena.head == NULL);
}

static void test_arena_calloc_and_strings(void)
{
    tests_run++;
    li_arena arena;
    CHECK(li_arena_init(&arena, 0));
    int *z = (int *)li_arena_calloc(&arena, 16, sizeof(int), _Alignof(int));
    CHECK(z != NULL);
    for (int i = 0; i < 16; i++) {
        CHECK(z[i] == 0);
    }
    CHECK(li_arena_calloc(&arena, SIZE_MAX, 2, _Alignof(int)) == NULL);
    CHECK(li_arena_alloc(&arena, SIZE_MAX, 1) == NULL);
    CHECK(li_arena_alloc(&arena, 8, 3) == NULL);
    char *s = li_arena_strndup(&arena, "hello world", 5);
    CHECK(s != NULL);
    CHECK(strcmp(s, "hello") == 0);
    li_arena_destroy(&arena);
}

static void test_buffer(void)
{
    tests_run++;
    li_buf b;
    li_buf_init(&b);
    for (int i = 0; i < 100; i++) {
        CHECK(li_buf_append_byte(&b, (uint8_t)('a' + (i % 26))));
    }
    CHECK(b.len == 100);
    CHECK(b.cap >= 100);
    CHECK(li_buf_append(&b, "XYZ", 3));
    CHECK(b.len == 103);
    CHECK(memcmp(b.data + 100, "XYZ", 3) == 0);
    CHECK(li_buf_reserve(&b, SIZE_MAX) == false);
    CHECK(b.oom);
    CHECK(li_buf_append_byte(&b, '!') == false);
    li_buf_free(&b);
    CHECK(b.data == NULL && b.len == 0 && b.cap == 0 && !b.oom);

    tests_run++;
    li_buf c;
    li_buf_init(&c);
    CHECK(li_buf_append(&c, "", 0));
    CHECK(li_buf_append(&c, NULL, 1) == false);
    CHECK(li_buf_append(&c, "ok", 2));
    CHECK(c.len == 2);
    li_buf_free(&c);
}

static void test_strview(void)
{
    tests_run++;
    li_strview a = li_sv("abc");
    li_strview b = li_sv_n("abcdef", 3);
    CHECK(a.len == 3 && b.len == 3);
    CHECK(li_sv_eq(a, b));
    CHECK(li_sv_cmp(a, li_sv("abd")) < 0);
    CHECK(li_sv_cmp(a, li_sv("abb")) > 0);
    CHECK(li_sv_cmp(a, b) == 0);
    CHECK(li_sv_eq(li_sv(""), li_sv_n("xyz", 0)));
}

int main(void)
{
    test_arena_basic();
    test_arena_calloc_and_strings();
    test_buffer();
    test_strview();
    printf("%d tests, %d failed\n", tests_run, tests_failed);
    return tests_failed == 0 ? 0 : 1;
}
