/* 中文：命令行编译进度显示：在终端中单行刷新百分比，非终端重定向时逐阶段输出。 */
/* English: Command-line compile progress display: refreshes a percentage on one line in a terminal and prints one line per stage when redirected. */
#ifndef LI_PROGRESS_H
#define LI_PROGRESS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

/* 中文：进度状态；由调用方在栈上初始化，不拥有输出流。 */
/* English: Progress state; initialized on the caller's stack and does not own the output stream. */
typedef struct {
    FILE *stream;       /* 中文：进度输出流（通常为 stderr）。 / English: progress output stream (usually stderr). */
    bool enabled;       /* 中文：是否启用进度输出。 / English: whether progress output is enabled. */
    bool tty;           /* 中文：输出流是否为交互式终端。 / English: whether the output stream is an interactive terminal. */
    bool zh;            /* 中文：是否选择中文阶段文本。 / English: whether to select Chinese stage text. */
    bool dirty;         /* 中文：终端中是否已有一行未换行的进度。 / English: whether a terminal progress line is still open. */
    size_t line_bytes;  /* 中文：终端当前行已输出的字节数，用于覆盖残余字符。 / English: bytes written on the current terminal line, used to overwrite leftovers. */
} li_progress;

/* 中文：初始化进度状态；tty 为 true 时在同一行用回车刷新，否则每阶段输出一行。 */
/* English: Initialize progress state; when tty is true, refresh one line with carriage return, otherwise print one line per stage. */
void li_progress_init(li_progress *progress, FILE *stream, bool enabled,
                      bool tty, bool zh);

/* 中文：报告一个阶段进度（百分比 0..100），按初始化时的语言选择中文或英文文本。 */
/* English: Report a stage progress (0..100 percent), selecting Chinese or English text as configured at initialization. */
void li_progress_step(li_progress *progress, unsigned percent,
                      const char *zh_text, const char *en_text);

/* 中文：终端模式下结束当前进度行，使后续诊断从新行开始；非终端模式无操作。 */
/* English: End the current terminal progress line so later diagnostics start on a new line; no-op in non-terminal mode. */
void li_progress_break(li_progress *progress);

/* 中文：立即停止进度输出并结束未完成的终端行（用于错误路径）。 */
/* English: Stop progress output immediately and close any open terminal line (for error paths). */
void li_progress_stop(li_progress *progress);

/* 中文：输出 100% 完成阶段并停止进度输出。 */
/* English: Emit the 100% completion stage and stop progress output. */
void li_progress_finish(li_progress *progress, const char *zh_text,
                        const char *en_text);

#endif /* LI_PROGRESS_H */
