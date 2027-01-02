/* 中文：命令行编译进度显示单元测试：终端单行刷新、非终端逐行输出、双语与错误路径停止。 */
/* English: Unit tests for command-line compile progress display: terminal single-line refresh, non-terminal line output, bilingual text, and stopping on error paths. */
#include "li/progress.h"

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

/* 中文：把临时流从头读入缓冲区，返回以 NUL 结尾的文本。 */
/* English: Read a temporary stream from the beginning into a buffer, returning NUL-terminated text. */
static void read_stream(FILE *stream, char *buf, size_t cap)
{
    CHECK(fflush(stream) == 0);
    CHECK(fseek(stream, 0, SEEK_SET) == 0);
    size_t n = fread(buf, 1, cap - 1, stream);
    buf[n] = '\0';
}

static void test_disabled_is_silent(void)
{
    tests_run++;
    FILE *stream = tmpfile();
    CHECK(stream != NULL);
    if (stream == NULL) {
        return;
    }
    li_progress progress;
    li_progress_init(&progress, stream, false, false, false);
    li_progress_step(&progress, 10, "读取", "reading");
    li_progress_break(&progress);
    li_progress_finish(&progress, "完成", "done");
    char buf[256];
    read_stream(stream, buf, sizeof(buf));
    CHECK(strcmp(buf, "") == 0);
    fclose(stream);
}

static void test_non_tty_english(void)
{
    tests_run++;
    FILE *stream = tmpfile();
    CHECK(stream != NULL);
    if (stream == NULL) {
        return;
    }
    li_progress progress;
    li_progress_init(&progress, stream, true, false, false);
    li_progress_step(&progress, 0, "读取源码", "reading source");
    li_progress_step(&progress, 30, "语法分析", "parsing");
    li_progress_finish(&progress, "完成", "done");
    char buf[512];
    read_stream(stream, buf, sizeof(buf));
    CHECK(strcmp(buf,
                 "[  0%] reading source\n[ 30%] parsing\n[100%] done\n") ==
          0);
    fclose(stream);
}

static void test_non_tty_chinese_and_clamp(void)
{
    tests_run++;
    FILE *stream = tmpfile();
    CHECK(stream != NULL);
    if (stream == NULL) {
        return;
    }
    li_progress progress;
    li_progress_init(&progress, stream, true, false, true);
    li_progress_step(&progress, 5, "词法分析", "lexing");
    li_progress_step(&progress, 150, "写入输出", "writing output");
    li_progress_finish(&progress, "完成", "done");
    char buf[512];
    read_stream(stream, buf, sizeof(buf));
    CHECK(strcmp(buf, "[  5%] 词法分析\n[100%] 写入输出\n[100%] 完成\n") ==
          0);
    fclose(stream);
}

static void test_tty_refresh_and_overwrite(void)
{
    tests_run++;
    FILE *stream = tmpfile();
    CHECK(stream != NULL);
    if (stream == NULL) {
        return;
    }
    li_progress progress;
    li_progress_init(&progress, stream, true, true, false);
    li_progress_step(&progress, 0, "读取源码", "reading source");
    li_progress_step(&progress, 50, "优化", "optimizing");
    li_progress_break(&progress);
    li_progress_step(&progress, 80, "链接", "linking");
    li_progress_finish(&progress, "完成", "done");
    char buf[512];
    read_stream(stream, buf, sizeof(buf));
    CHECK(strcmp(buf,
                 "\r[  0%] reading source\r[ 50%] optimizing    \n"
                 "\r[ 80%] linking\r[100%] done   \n") == 0);
    fclose(stream);
}

static void test_stop_closes_terminal_line(void)
{
    tests_run++;
    FILE *stream = tmpfile();
    CHECK(stream != NULL);
    if (stream == NULL) {
        return;
    }
    li_progress progress;
    li_progress_init(&progress, stream, true, true, false);
    li_progress_step(&progress, 10, "读取", "reading");
    li_progress_stop(&progress);
    li_progress_step(&progress, 90, "优化", "optimizing");
    li_progress_finish(&progress, "完成", "done");
    char buf[256];
    read_stream(stream, buf, sizeof(buf));
    CHECK(strcmp(buf, "\r[ 10%] reading\n") == 0);
    fclose(stream);
}

static void test_stop_suppresses_later_non_tty_output(void)
{
    tests_run++;
    FILE *stream = tmpfile();
    CHECK(stream != NULL);
    if (stream == NULL) {
        return;
    }
    li_progress progress;
    li_progress_init(&progress, stream, true, false, false);
    li_progress_step(&progress, 12, "词法", "lexing");
    li_progress_stop(&progress);
    li_progress_step(&progress, 90, "优化", "optimizing");
    li_progress_finish(&progress, "完成", "done");
    char buf[256];
    read_stream(stream, buf, sizeof(buf));
    CHECK(strcmp(buf, "[ 12%] lexing\n") == 0);
    fclose(stream);
}

static void test_null_progress_is_safe(void)
{
    tests_run++;
    /* 中文：空指针进度状态在未启用进度时不得崩溃。 */
    /* English: A NULL progress state must not crash when progress is not in use. */
    li_progress_step(NULL, 50, "优化", "optimizing");
    li_progress_break(NULL);
    li_progress_stop(NULL);
    li_progress_finish(NULL, "完成", "done");
    li_progress_init(NULL, stderr, true, false, false);
}

int main(void)
{
    test_disabled_is_silent();
    test_non_tty_english();
    test_non_tty_chinese_and_clamp();
    test_tty_refresh_and_overwrite();
    test_stop_closes_terminal_line();
    test_stop_suppresses_later_non_tty_output();
    test_null_progress_is_safe();
    printf("test_progress: %d tests, %d failed\n", tests_run, tests_failed);
    return tests_failed == 0 ? 0 : 1;
}
