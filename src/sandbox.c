/* 中文：非虚拟机能力沙箱实现：fork + rlimit + seccomp-BPF + 审计日志。 */
/* English: Non-VM capability sandbox: fork + rlimit + seccomp-BPF + audit log. */
#define _GNU_SOURCE
#include "li/sandbox.h"
#include "li/tools.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__linux__) && defined(__x86_64__)
#include <errno.h>
#include <fcntl.h>
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifndef SECCOMP_RET_TRAP
#define SECCOMP_RET_TRAP 0x00030000U
#endif
#ifndef SECCOMP_RET_ALLOW
#define SECCOMP_RET_ALLOW 0x7fff0000U
#endif

/* 中文：执行 execve 的跳板页：seccomp 只允许指令指针落在该页内的 execve，
 * 因此沙箱内的目标程序在 exec 之后无法再次 execve。 */
/* English: execve trampoline page: seccomp allows execve only when the instruction
 * pointer lies inside this page, so the target cannot execve again after launch. */
#define LI_SB_TRAMPOLINE 0x600000000000ULL
#define LI_SB_PAGE 4096ULL

enum { BPF_MAX = 512 };

typedef struct {
    struct sock_filter ins[BPF_MAX];
    int n;
    int label[128];
    int label_count;
    int fix_idx[256];
    int fix_label[256];
    int fix_kind[256]; /* 0=jt, 1=jf, 2=k(JA) */
    int fix_count;
} bpf_b;

static int bpf_label(bpf_b *b)
{
    if (b->label_count >= 128) {
        return 0;
    }
    b->label[b->label_count] = -1;
    return b->label_count++;
}

static void bpf_emit(bpf_b *b, uint16_t code, uint8_t jt, uint8_t jf,
                     uint32_t k)
{
    if (b->n >= BPF_MAX) {
        return;
    }
    b->ins[b->n].code = code;
    b->ins[b->n].jt = jt;
    b->ins[b->n].jf = jf;
    b->ins[b->n].k = k;
    b->n++;
}

static void bpf_bind(bpf_b *b, int label)
{
    if (label < 0 || label >= b->label_count) {
        return;
    }
    b->label[label] = b->n;
}

static void bpf_add_fix(bpf_b *b, int idx, int label, int kind)
{
    if (b->fix_count >= 256 || idx < 0 || idx >= BPF_MAX) {
        return;
    }
    b->fix_idx[b->fix_count] = idx;
    b->fix_label[b->fix_count] = label;
    b->fix_kind[b->fix_count] = kind;
    b->fix_count++;
}

static void bpf_fixup(bpf_b *b)
{
    for (int i = 0; i < b->fix_count; i++) {
        int idx = b->fix_idx[i];
        int target = b->label[b->fix_label[i]];
        if (idx < 0 || idx >= b->n || target < 0) {
            continue;
        }
        int rel = target - idx - 1;
        if (rel < 0 || rel > 255) {
            continue;
        }
        if (b->fix_kind[i] == 0) {
            b->ins[idx].jt = (uint8_t)rel;
        } else if (b->fix_kind[i] == 1) {
            b->ins[idx].jf = (uint8_t)rel;
        } else {
            b->ins[idx].k = (uint32_t)rel;
        }
    }
}

static void bpf_load(bpf_b *b, uint32_t offset)
{
    bpf_emit(b, BPF_LD | BPF_W | BPF_ABS, 0, 0, offset);
}

static void bpf_ret(bpf_b *b, uint32_t action)
{
    bpf_emit(b, BPF_RET | BPF_K, 0, 0, action);
}

static void bpf_and(bpf_b *b, uint32_t mask)
{
    bpf_emit(b, BPF_ALU | BPF_AND | BPF_K, 0, 0, mask);
}

static void bpf_jmp_always(bpf_b *b, int label)
{
    int idx = b->n;
    bpf_emit(b, BPF_JMP | BPF_JA, 0, 0, 0);
    bpf_add_fix(b, idx, label, 2);
}

/* 中文：发射条件跳转：条件成立跳 label（use_jt=true）或条件不成立跳 label。 */
/* English: Emit a conditional jump to label on true (use_jt=true) or on false. */
static void bpf_jcc(bpf_b *b, uint16_t code, uint32_t k, int label,
                    bool use_jt)
{
    int idx = b->n;
    bpf_emit(b, (uint16_t)(BPF_JMP | code | BPF_K), 0, 0, k);
    bpf_add_fix(b, idx, label, use_jt ? 0 : 1);
}

static void bpf_build(bpf_b *b, const li_sandbox_caps *caps)
{
    memset(b, 0, sizeof(*b));
    int allow = bpf_label(b);
    int trap = bpf_label(b);
    int after_arch = bpf_label(b);
    int openat_blk = bpf_label(b);
    int open_blk = bpf_label(b);
    int after_open = bpf_label(b);
    int exec_blk = bpf_label(b);
    int exec_hi_ok = bpf_label(b);
    int exec_lo_ok = bpf_label(b);

    /* 架构检查：非 x86_64 一律视为违规。 */
    bpf_load(b, 4);
    bpf_jcc(b, BPF_JEQ, AUDIT_ARCH_X86_64, after_arch, true);
    bpf_ret(b, SECCOMP_RET_TRAP);
    bpf_bind(b, after_arch);

    /* 先收集需要拒绝的系统调用号，再统一加载一次 nr 并逐个比较。 */
    static const uint32_t always_deny[] = {
        101, 155, 161, 165, 166, 169, 175, 176, 246, 272,
        298, 308, 313, 321, 323,
    };
    static const uint32_t net_nrs[] = {
        41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 53, 54, 55, 288,
    };
    static const uint32_t spawn_nrs[] = {56, 57, 58, 322, 435};
    bpf_load(b, 0);
    for (size_t i = 0; i < sizeof(always_deny) / sizeof(always_deny[0]); i++) {
        int idx = b->n;
        bpf_emit(b, BPF_JMP | BPF_JEQ | BPF_K, 0, 1, always_deny[i]);
        (void)idx;
        bpf_ret(b, SECCOMP_RET_TRAP);
    }
    if (!caps->network) {
        for (size_t i = 0; i < sizeof(net_nrs) / sizeof(net_nrs[0]); i++) {
            bpf_emit(b, BPF_JMP | BPF_JEQ | BPF_K, 0, 1, net_nrs[i]);
            bpf_ret(b, SECCOMP_RET_TRAP);
        }
    }
    if (!caps->exec) {
        for (size_t i = 0; i < sizeof(spawn_nrs) / sizeof(spawn_nrs[0]); i++) {
            bpf_emit(b, BPF_JMP | BPF_JEQ | BPF_K, 0, 1, spawn_nrs[i]);
            bpf_ret(b, SECCOMP_RET_TRAP);
        }
    }

    /* open/openat 规则：A 仍为 nr。 */
    if (!caps->read && !caps->write) {
        static const uint32_t open_nrs[] = {2, 257, 437};
        for (size_t i = 0; i < sizeof(open_nrs) / sizeof(open_nrs[0]); i++) {
            bpf_emit(b, BPF_JMP | BPF_JEQ | BPF_K, 0, 1, open_nrs[i]);
            bpf_ret(b, SECCOMP_RET_TRAP);
        }
    } else if (caps->read && !caps->write) {
        uint32_t mask = 1u | 2u | 64u | 512u | 1024u;
        bpf_jcc(b, BPF_JEQ, 257, openat_blk, true);
        bpf_jcc(b, BPF_JEQ, 2, open_blk, true);
        bpf_jcc(b, BPF_JEQ, 437, trap, true);
        bpf_jmp_always(b, after_open);
        bpf_bind(b, openat_blk);
        bpf_load(b, 32);
        bpf_and(b, mask);
        bpf_jcc(b, BPF_JEQ, 0, allow, true);
        bpf_ret(b, SECCOMP_RET_TRAP);
        bpf_bind(b, open_blk);
        bpf_load(b, 24);
        bpf_and(b, mask);
        bpf_jcc(b, BPF_JEQ, 0, allow, true);
        bpf_ret(b, SECCOMP_RET_TRAP);
        bpf_bind(b, after_open);
        bpf_load(b, 0);
    } else if (!caps->read && caps->write) {
        bpf_jcc(b, BPF_JEQ, 257, openat_blk, true);
        bpf_jcc(b, BPF_JEQ, 2, open_blk, true);
        bpf_jcc(b, BPF_JEQ, 437, trap, true);
        bpf_jmp_always(b, after_open);
        bpf_bind(b, openat_blk);
        bpf_load(b, 32);
        bpf_and(b, 3);
        bpf_jcc(b, BPF_JEQ, 1, allow, true);
        bpf_ret(b, SECCOMP_RET_TRAP);
        bpf_bind(b, open_blk);
        bpf_load(b, 24);
        bpf_and(b, 3);
        bpf_jcc(b, BPF_JEQ, 1, allow, true);
        bpf_ret(b, SECCOMP_RET_TRAP);
        bpf_bind(b, after_open);
        bpf_load(b, 0);
    }

    /* execve 规则最后处理（会破坏 A，不再需要 nr）。 */
    if (!caps->exec) {
        bpf_jcc(b, BPF_JEQ, 59, exec_blk, true);
        bpf_jmp_always(b, allow);
        bpf_bind(b, exec_blk);
        /* 仅允许 IP 位于跳板页内的 execve；目标程序自身无法满足该条件。 */
        bpf_load(b, 12);
        bpf_jcc(b, BPF_JEQ, (uint32_t)(LI_SB_TRAMPOLINE >> 32), exec_hi_ok,
                true);
        bpf_ret(b, SECCOMP_RET_TRAP);
        bpf_bind(b, exec_hi_ok);
        bpf_load(b, 8);
        uint32_t lo = (uint32_t)(LI_SB_TRAMPOLINE & 0xFFFFFFFFu);
        uint32_t hi = lo + (uint32_t)LI_SB_PAGE;
        bpf_jcc(b, BPF_JGE, lo, exec_lo_ok, true);
        bpf_ret(b, SECCOMP_RET_TRAP);
        bpf_bind(b, exec_lo_ok);
        bpf_jcc(b, BPF_JGE, hi, trap, true);
        bpf_ret(b, SECCOMP_RET_ALLOW);
    }

    bpf_jmp_always(b, allow);
    bpf_bind(b, allow);
    bpf_ret(b, SECCOMP_RET_ALLOW);
    bpf_bind(b, trap);
    bpf_ret(b, SECCOMP_RET_TRAP);
    bpf_fixup(b);
}

#endif /* __linux__ && __x86_64__ */

bool li_sandbox_caps_parse(const char *text, li_sandbox_caps *out)
{
    memset(out, 0, sizeof(*out));
    if (text == NULL || *text == '\0' || strcmp(text, "none") == 0) {
        return true;
    }
    const char *p = text;
    while (*p != '\0') {
        const char *start = p;
        while (*p != '\0' && *p != ',') {
            p++;
        }
        size_t len = (size_t)(p - start);
        if (len == 4 && memcmp(start, "read", 4) == 0) {
            out->read = true;
        } else if (len == 5 && memcmp(start, "write", 5) == 0) {
            out->write = true;
        } else if (len == 4 && memcmp(start, "exec", 4) == 0) {
            out->exec = true;
        } else if (len == 7 && memcmp(start, "network", 7) == 0) {
            out->network = true;
        } else if (len == 3 && memcmp(start, "env", 3) == 0) {
            out->env = true;
        } else if (!(len == 4 && memcmp(start, "none", 4) == 0)) {
            return false;
        }
        if (*p == ',') {
            p++;
        }
    }
    return true;
}

void li_sandbox_caps_format(const li_sandbox_caps *caps, char *buf, size_t cap)
{
    char tmp[128];
    tmp[0] = '\0';
    if (caps->read) strcat(tmp, "read,");
    if (caps->write) strcat(tmp, "write,");
    if (caps->exec) strcat(tmp, "exec,");
    if (caps->network) strcat(tmp, "network,");
    if (caps->env) strcat(tmp, "env,");
    if (tmp[0] == '\0') {
        snprintf(buf, cap, "none");
        return;
    }
    tmp[strlen(tmp) - 1] = '\0';
    snprintf(buf, cap, "%s", tmp);
}

#if defined(__linux__) && defined(__x86_64__)

static void audit_append(const char *path, char *const argv[],
                         const li_sandbox_caps *caps,
                         const li_sandbox_result *res)
{
    if (path == NULL || *path == '\0') {
        return;
    }
    FILE *f = fopen(path, "ab");
    if (f == NULL) {
        return;
    }
    char capbuf[128];
    li_sandbox_caps_format(caps, capbuf, sizeof(capbuf));
    fprintf(f, "{\"event\":\"sandbox\",\"caps\":\"%s\",\"argv\":[", capbuf);
    for (size_t i = 0; argv[i] != NULL; i++) {
        fprintf(f, "%s\"", i == 0 ? "" : ",");
        for (const char *c = argv[i]; *c != '\0'; c++) {
            if (*c == '"' || *c == '\\') {
                fputc('\\', f);
            }
            fputc(*c, f);
        }
        fputc('"', f);
    }
    fprintf(f, "],\"exit\":%d,\"signal\":%d,\"denied\":%s,\"timeout\":%s}\n",
            res->exit_code, res->term_signal,
            res->denied ? "true" : "false",
            res->timed_out ? "true" : "false");
    fclose(f);
}

int li_sandbox_run(char *const argv[], const li_sandbox_caps *caps,
                   unsigned timeout_sec, const char *audit_path,
                   li_sandbox_result *out)
{
    if (argv == NULL || argv[0] == NULL || caps == NULL || out == NULL) {
        return -1;
    }
    memset(out, 0, sizeof(*out));
    if (timeout_sec == 0) {
        timeout_sec = 10;
    }
    bpf_b *b = (bpf_b *)malloc(sizeof(*b));
    if (b == NULL) {
        return -1;
    }
    bpf_build(b, caps);

    pid_t pid = fork();
    if (pid < 0) {
        free(b);
        return -1;
    }
    if (pid == 0) {
        /* 中文：子进程设置资源上限并安装 seccomp 过滤器后经跳板页 execve 目标。 */
        /* English: Child sets resource limits, installs the seccomp filter, and execve's the target via the trampoline page. */
        /* 中文：先映射跳板页再收紧 RLIMIT_AS，避免调用方（如 sanitizer 运行时）已占用的大地址空间阻塞映射。 */
        void *page = mmap((void *)(uintptr_t)LI_SB_TRAMPOLINE, LI_SB_PAGE,
                          PROT_READ | PROT_WRITE | PROT_EXEC,
                          MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
        if (page == (void *)(uintptr_t)LI_SB_TRAMPOLINE) {
            /* mov rax, 59; syscall; ret */
            unsigned char code[10] = {0x48, 0xc7, 0xc0, 0x3b, 0x00,
                                      0x00, 0x00, 0x0f, 0x05, 0xc3};
            memcpy(page, code, sizeof(code));
        } else {
            _exit(125);
        }
        struct rlimit rl;
        rl.rlim_cur = rl.rlim_max = 256ull * 1024ull * 1024ull;
        (void)setrlimit(RLIMIT_AS, &rl);
        rl.rlim_cur = rl.rlim_max = (rlim_t)timeout_sec + 1;
        (void)setrlimit(RLIMIT_CPU, &rl);
        rl.rlim_cur = rl.rlim_max = 8ull * 1024ull * 1024ull;
        (void)setrlimit(RLIMIT_FSIZE, &rl);
        rl.rlim_cur = rl.rlim_max = 64;
        (void)setrlimit(RLIMIT_NOFILE, &rl);
        if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0) {
            _exit(125);
        }
        struct sock_fprog prog;
        prog.len = (unsigned short)b->n;
        prog.filter = b->ins;
        if (prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &prog) != 0) {
            _exit(125);
        }
        char *empty_env[] = {"PATH=/nonexistent", NULL};
        char **envp = caps->env ? environ : empty_env;
        long (*tramp)(const char *, char *const[], char *const[]) =
            (long (*)(const char *, char *const[], char *const[]))(
                uintptr_t)LI_SB_TRAMPOLINE;
        tramp(argv[0], argv, envp);
        _exit(127);
    }
    free(b);

    struct timespec start;
    clock_gettime(CLOCK_MONOTONIC, &start);
    int status = 0;
    for (;;) {
        pid_t r = waitpid(pid, &status, WNOHANG);
        if (r == pid) {
            break;
        }
        if (r < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC, &now);
        long elapsed = now.tv_sec - start.tv_sec;
        if (elapsed >= (long)timeout_sec) {
            kill(pid, SIGKILL);
            waitpid(pid, &status, 0);
            out->timed_out = true;
            out->term_signal = SIGKILL;
            audit_append(audit_path, argv, caps, out);
            return 0;
        }
        struct timespec ts = {0, 2000000};
        nanosleep(&ts, NULL);
    }
    if (WIFEXITED(status)) {
        out->exit_code = WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
        out->term_signal = WTERMSIG(status);
        if (out->term_signal == SIGSYS) {
            out->denied = true;
        }
    }
    audit_append(audit_path, argv, caps, out);
    return 0;
}


#else
int li_sandbox_run(char *const argv[], const li_sandbox_caps *caps,
                   unsigned timeout_sec, const char *audit_path,
                   li_sandbox_result *out)
{
    (void)argv;
    (void)caps;
    (void)timeout_sec;
    (void)audit_path;
    if (out != NULL) {
        memset(out, 0, sizeof(*out));
    }
    return -1;
}
#endif /* __linux__ && __x86_64__ */

int li_cmd_sandbox(int argc, char **argv)
{
    if (argc < 2 || strcmp(argv[0], "run") != 0) {
        fprintf(stderr,
                "用法 / Usage: li sandbox run [--allow read,write,exec,network,env] "
                "[--timeout <sec>] [--audit <file>] -- <cmd> [args...]\n");
        return 2;
    }
    li_sandbox_caps caps;
    memset(&caps, 0, sizeof(caps));
    unsigned timeout = 10;
    const char *audit = NULL;
    int i = 1;
    while (i < argc) {
        if (strcmp(argv[i], "--allow") == 0 && i + 1 < argc) {
            if (!li_sandbox_caps_parse(argv[i + 1], &caps)) {
                fprintf(stderr, "LI-PERM-0001: unknown capability '%s'\n",
                        argv[i + 1]);
                return 2;
            }
            i += 2;
        } else if (strcmp(argv[i], "--timeout") == 0 && i + 1 < argc) {
            timeout = (unsigned)strtoul(argv[i + 1], NULL, 10);
            i += 2;
        } else if (strcmp(argv[i], "--audit") == 0 && i + 1 < argc) {
            audit = argv[i + 1];
            i += 2;
        } else if (strcmp(argv[i], "--") == 0) {
            i++;
            break;
        } else {
            fprintf(stderr, "LI-PERM-0001: unexpected sandbox argument '%s'\n",
                    argv[i]);
            return 2;
        }
    }
    if (i >= argc) {
        fprintf(stderr, "LI-PERM-0001: missing command after '--'\n");
        return 2;
    }
    li_sandbox_result res;
    if (li_sandbox_run(argv + i, &caps, timeout, audit, &res) != 0) {
        fprintf(stderr, "LI-PERM-0001: sandbox launcher failed\n");
        return 1;
    }
    if (res.timed_out) {
        fprintf(stderr, "LI-PERM-0001: sandbox timed out after %us\n", timeout);
        return 124;
    }
    if (res.denied) {
        fprintf(stderr,
                "LI-PERM-0001: capability denied in sandbox (signal SIGSYS)\n");
        return 1;
    }
    if (res.term_signal != 0) {
        return 128 + res.term_signal;
    }
    return res.exit_code;
}
