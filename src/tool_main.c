/* 中文：独立工具可执行文件入口（li-fmt/li-lint/li-doc/li-lsp/li-dap），复用同一命令实现。 */
/* English: Standalone tool executable entry (li-fmt/li-lint/li-doc/li-lsp/li-dap) reusing the same command implementations. */
#include "li/tools.h"

#include <stdio.h>
#include <string.h>

#ifndef LI_TOOL_CMD
#define LI_TOOL_CMD "fmt"
#endif

static int tool_usage(void)
{
    fprintf(stderr,
            "用法 / Usage: " LI_TOOL_CMD " [options] <args>\n"
            "说明 / Note: 与 `li " LI_TOOL_CMD "` 等价 / equivalent to `li " LI_TOOL_CMD "`\n");
    return 2;
}

int main(int argc, char **argv)
{
    if (argc >= 2 && (strcmp(argv[1], "--help") == 0 ||
                      strcmp(argv[1], "-h") == 0)) {
        return tool_usage();
    }
    if (strcmp(LI_TOOL_CMD, "fmt") == 0) {
        return li_cmd_fmt(argc - 1, argv + 1);
    }
    if (strcmp(LI_TOOL_CMD, "lint") == 0) {
        return li_cmd_lint(argc - 1, argv + 1);
    }
    if (strcmp(LI_TOOL_CMD, "doc") == 0) {
        return li_cmd_doc(argc - 1, argv + 1);
    }
    if (strcmp(LI_TOOL_CMD, "lsp") == 0) {
        return li_cmd_lsp(argc - 1, argv + 1);
    }
    if (strcmp(LI_TOOL_CMD, "dap") == 0) {
        return li_cmd_dap(argc - 1, argv + 1);
    }
    return tool_usage();
}
