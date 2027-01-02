#ifndef _WIN32
#define _GNU_SOURCE
#endif
/* 中文：工具链公共辅助（文件 IO、前端运行、诊断收集）。 */
/* English: Shared toolchain helpers (file IO, frontend run, diagnostic collection). */
#include "li/tools.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

bool li_tool_read_file(const char *path, char **data, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return false;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return false;
    }
    long size = ftell(f);
    if (size < 0) {
        fclose(f);
        return false;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return false;
    }
    char *buf = (char *)malloc((size_t)size + 1);
    if (buf == NULL) {
        fclose(f);
        return false;
    }
    size_t got = fread(buf, 1, (size_t)size, f);
    fclose(f);
    if (got != (size_t)size) {
        free(buf);
        return false;
    }
    buf[got] = '\0';
    *data = buf;
    if (len != NULL) {
        *len = got;
    }
    return true;
}

char *li_tool_read_file_c(const char *path)
{
    char *data = NULL;
    size_t len = 0;
    if (!li_tool_read_file(path, &data, &len)) {
        return NULL;
    }
    return data;
}

bool li_tool_write_file(const char *path, const void *data, size_t len)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        return false;
    }
    bool ok = fwrite(data, 1, len, f) == len;
    if (fclose(f) != 0) {
        ok = false;
    }
    return ok;
}

char *li_realpath(const char *path, char *resolved)
{
    if (path == NULL || resolved == NULL) {
        return NULL;
    }
#ifdef _WIN32
    return _fullpath(resolved, path, 4096);
#else
    return realpath(path, resolved);
#endif
}
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

double li_monotonic_ms(void)
{
#ifdef _WIN32
    return (double)clock() * 1000.0 / (double)CLOCKS_PER_SEC;
#else
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0.0;
    }
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
#endif
}
