/* 中文：非虚拟机能力沙箱接口（seccomp-BPF + 资源上限 + 审计）。 */
/* English: Non-VM capability sandbox interface (seccomp-BPF + resource limits + audit). */
#ifndef LI_SANDBOX_H
#define LI_SANDBOX_H

#include <stdbool.h>
#include <stddef.h>

/* 中文：能力集合；未授予的能力在沙箱内由 seccomp 过滤器拒绝并触发 LI-PERM-0001。 */
/* English: Capability set; ungranted capabilities are rejected by the seccomp filter and surface as LI-PERM-0001. */
typedef struct {
    bool read;      /* 中文：读取文件。 / English: read files. */
    bool write;     /* 中文：写入/创建文件。 / English: write/create files. */
    bool exec;      /* 中文：创建子进程/执行程序。 / English: spawn processes/exec programs. */
    bool network;   /* 中文：网络套接字。 / English: network sockets. */
    bool env;       /* 中文：继承环境变量。 / English: inherit environment variables. */
} li_sandbox_caps;

typedef struct {
    bool timed_out;      /* 中文：超时被终止。 / English: terminated by timeout. */
    bool denied;         /* 中文：被 seccomp 拒绝（SIGSYS）。 / English: rejected by seccomp (SIGSYS). */
    int exit_code;       /* 中文：正常退出码。 / English: normal exit code. */
    int term_signal;     /* 中文：终止信号（0 为正常退出）。 / English: terminating signal (0 for normal exit). */
} li_sandbox_result;

/* 中文：在能力沙箱中运行 argv；返回 0 表示策略/执行本身成功（子进程结果写入 out）。 */
/* English: Run argv inside the capability sandbox; returns 0 on launcher success (child outcome in out). */
int li_sandbox_run(char *const argv[], const li_sandbox_caps *caps,
                   unsigned timeout_sec, const char *audit_path,
                   li_sandbox_result *out);

/* 中文：解析逗号分隔的能力列表（read,write,exec,network,env 或 none）；未知名称返回 false。 */
/* English: Parse comma-separated capability list (read,write,exec,network,env or none); false on unknown names. */
bool li_sandbox_caps_parse(const char *text, li_sandbox_caps *out);

/* 中文：把能力集合格式化为逗号分隔文本（写入 buf）。 */
/* English: Format capabilities as comma-separated text into buf. */
void li_sandbox_caps_format(const li_sandbox_caps *caps, char *buf, size_t cap);

#endif
