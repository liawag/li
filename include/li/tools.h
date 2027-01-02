/* 中文：M8–M10 工具链命令接口（格式、lint、文档、LSP、DAP、双语检查、沙箱、清单/包管理）。 */
/* English: M8–M10 toolchain command interfaces (fmt, lint, doc, LSP, DAP, bilingual check, sandbox, manifest/package management). */
#ifndef LI_TOOLS_H
#define LI_TOOLS_H

#include <stdbool.h>
#include <stddef.h>

/* 中文：工具公共辅助。 */
/* English: Shared tool helpers. */
bool li_tool_read_file(const char *path, char **data, size_t *len);
char *li_tool_read_file_c(const char *path);
bool li_tool_write_file(const char *path, const void *data, size_t len);

/* 中文：跨平台目录创建与实路径解析（POSIX / Windows）。 */
/* English: Cross-platform directory creation and real-path resolution (POSIX / Windows). */
#ifdef _WIN32
#include <direct.h>
#define li_mkdir(path) _mkdir(path)
#else
#include <sys/stat.h>
#define li_mkdir(path) mkdir((path), 0755)
#endif
char *li_realpath(const char *path, char *resolved);
double li_monotonic_ms(void);

/* 中文：内存内格式化 li 源码；失败时 err 写入原因（含诊断码）。 */
/* English: Format li source in memory; on failure err receives the reason (including diagnostic code). */
bool li_fmt_source(const char *src, size_t len, char **out, size_t *out_len,
                   char *err, size_t err_cap);

/* 中文：命令入口（返回进程退出码）。 */
/* English: Command entries (return process exit code). */
int li_cmd_fmt(int argc, char **argv);
int li_cmd_lint(int argc, char **argv);
int li_cmd_doc(int argc, char **argv);
int li_cmd_lsp(int argc, char **argv);
int li_cmd_dap(int argc, char **argv);
int li_cmd_bilingual_check(int argc, char **argv);
int li_cmd_sandbox(int argc, char **argv);

/* 中文：M8/M9 清单、锁文件与包管理命令。 */
/* English: M8/M9 manifest, lockfile, and package management commands. */
int li_cmd_manifest(int argc, char **argv);
int li_cmd_lock(int argc, char **argv);
int li_cmd_update(int argc, char **argv);
int li_cmd_pkg(int argc, char **argv);
int li_cmd_publish(int argc, char **argv);
int li_cmd_install(int argc, char **argv);
int li_cmd_keygen(int argc, char **argv);
int li_cmd_site(int argc, char **argv);
int li_cmd_audit(int argc, char **argv);

/* 中文：CLI 帮助文本（中英双语，供 --help 与 bilingual-check 共用）。 */
/* English: CLI help text (bilingual, shared by --help and bilingual-check). */
const char *li_cli_help_text(void);

#endif
