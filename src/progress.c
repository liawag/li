/* 中文：命令行编译进度显示实现。 */
/* English: Command-line compile progress display implementation. */
#include "li/progress.h"

#include <string.h>

void li_progress_init(li_progress *progress, FILE *stream, bool enabled,
                      bool tty, bool zh)
{
    if (progress == NULL) {
        return;
    }
    progress->stream = stream;
    progress->enabled = enabled && stream != NULL;
    progress->tty = tty;
    progress->zh = zh;
    progress->dirty = false;
    progress->line_bytes = 0;
}

void li_progress_step(li_progress *progress, unsigned percent,
                      const char *zh_text, const char *en_text)
{
    if (progress == NULL || !progress->enabled || progress->stream == NULL) {
        return;
    }
    if (percent > 100) {
        percent = 100;
    }
    const char *label = progress->zh ? zh_text : en_text;
    if (label == NULL) {
        label = "";
    }
    if (progress->tty) {
        /* 中文：终端中回车回到行首并用空格覆盖上一阶段更长的残余文本。 */
        /* English: In a terminal, return to column 0 and overwrite any longer leftover text from the previous stage with spaces. */
        char prefix[16];
        int prefix_len = snprintf(prefix, sizeof(prefix), "[%3u%%] ", percent);
        if (prefix_len < 0) {
            return;
        }
        size_t label_len = strlen(label);
        size_t width = (size_t)prefix_len + label_len;
        fputs("\r", progress->stream);
        fputs(prefix, progress->stream);
        fputs(label, progress->stream);
        if (width < progress->line_bytes) {
            for (size_t i = width; i < progress->line_bytes; i++) {
                fputc(' ', progress->stream);
            }
        }
        fflush(progress->stream);
        progress->line_bytes = width;
        progress->dirty = true;
    } else {
        fprintf(progress->stream, "[%3u%%] %s\n", percent, label);
        fflush(progress->stream);
    }
}

void li_progress_break(li_progress *progress)
{
    if (progress == NULL || !progress->enabled || progress->stream == NULL) {
        return;
    }
    if (progress->tty && progress->dirty) {
        fputc('\n', progress->stream);
        fflush(progress->stream);
        progress->dirty = false;
        progress->line_bytes = 0;
    }
}

void li_progress_stop(li_progress *progress)
{
    if (progress == NULL || !progress->enabled) {
        return;
    }
    li_progress_break(progress);
    progress->enabled = false;
    progress->dirty = false;
    progress->line_bytes = 0;
}

void li_progress_finish(li_progress *progress, const char *zh_text,
                        const char *en_text)
{
    if (progress == NULL || !progress->enabled) {
        return;
    }
    li_progress_step(progress, 100, zh_text, en_text);
    li_progress_break(progress);
    progress->enabled = false;
    progress->dirty = false;
    progress->line_bytes = 0;
}
