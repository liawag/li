---
title: C 标准库与 POSIX 兼容层规范
document_id: LI-SPEC-STDLIB-001
status: frozen
milestone: M7
spec_version: 0.8.0
normative: true
language: zh-CN
---

# C 标准库与 POSIX 兼容层规范

简体中文 | [English](README.md)

## 1. 目的与非目标

本文档（`LI-SPEC-STDLIB-001`）规定 li 0.8.0 的 C 标准库兼容接口与 POSIX 兼容层。兼容层以自研机器码运行时对象（`src/runtime_c_x86_64.c`）实现，通过 08 FFI 的 `extern "C"` 边界向 li 程序提供 C ABI 符号；它**不得**依赖宿主 libc、系统链接器或系统 C 编译器。本文档是门禁 §9 第 1 项所称“08 FFI 与标准库规范”的标准库部分。

- 兼容层运行时对象的生成、链接与符号规则。
- 已纳入本版的 C 标准库函数集合、参数/返回约定与可观察语义。
- 已纳入本版的 POSIX 兼容接口集合、错误码约定与进程/文件语义。
- 与 08 FFI 边界（ABI、接口描述、诊断）的衔接。

- 不规定 C 头文件文本或其预处理、宏、内联函数；li 不提供 C 预处理器。
- 不承诺与宿主 libc 二进制兼容、不承诺加载 `.so`/`.dll` 动态库。
- 不规定 M8 之后的 li 标准库 API 包（core/alloc/std 的 li 源码接口）。

- **REQ-STDLIB-01**：本文的规范性要求是 §3–§8 中带 `REQ-`、`ERR-`、`BENCH-` 编号的条目；示例与“说明（非规范）”不构成额外要求。
- **REQ-STDLIB-02**：本文不得被解释为授予超出 §6 所列的权限；与其他规范冲突时按[术语表](../glossary/README.zh-CN.md) §2.2 的归属划分处理。

## 2. 术语引用

### 2.1 规范用语与术语

本文档遵循 `AGENTS.md` R9 的 RFC 2119 用语：**必须 / MUST**、**不得 / MUST NOT**、**应该 / SHOULD**、**可以 / MAY**。标注“说明（非规范）”的段落不引入新要求。

### 2.2 相关规范

- [08-ffi.md](../language/08-ffi.zh-CN.md)：ABI、FFI 安全类型、接口描述、展开边界与 `LI-FFI-*` 诊断。
- [diagnostics/codes.md](../diagnostics/codes.zh-CN.md)：稳定错误码注册表。
- [targets/README.md](../targets/README.zh-CN.md)：目标能力与 Tier 约束。
- [linker/README.md](../linker/README.zh-CN.md)：对象格式与确定性链接规则。
- [gates/README.md](../gates/README.zh-CN.md)：M7 门禁 §9。

## 3. 接口契约

本章是本文的接口契约。每个小节对应一条编号条款 `REQ-STDLIB-NN`，条款编号与英文版逐一对应；小节内的表格、代码块与规则列表同属该条款。

### 3.1 兼容层模型（REQ-STDLIB-10，原 §1）

- 兼容层由一组 C ABI 全局函数符号组成；li 程序通过 `extern "C"` 声明并以 `@link_name` 或默认同名导入这些符号。
- 兼容层函数**必须**遵循目标 C ABI（当前为 x86_64 System V AMD64），参数与返回值为整数/布尔/指针类别，按 08 FFI §2、§5 传递。
- 兼容层函数**必须**只依赖 Linux 系统调用与运行时自身的私有全局页；**不得**调用宿主 libc 或动态加载器。
- 目标必须为 `x86_64-unknown-linux-gnu`（ELF64 静态镜像）；其它目标上的 C 标准库/POSIX 兼容层在本版未实现（`LI-FFI-0001`）。
- 兼容层对象**必须**仅在程序包含 FFI 声明或导出（`extern` 块或 `@export`）时由 `li build` 附加链接；无 FFI 的程序**不得**因兼容层而增大或改变产物。
- 同一编译单元中用户导出符号与兼容层符号同名时，按链接器规范（确定性顺序）处理；用户导出名**应该**避免使用本规范第 3、4 节的符号名。

### 3.2 运行时对象与生成路径约束（REQ-STDLIB-11，原 §2）

- 运行时对象**必须**由自研 x86_64 机器码发射器生成 LIOBJ1 对象并参与自研链接，不得调用系统汇编器、链接器或 C 编译器。
- 运行时对象**必须**在目标程序使用 `errno` 时提供线程安全的进程级错误码存储（当前实现为私有全局页中的 errno 槽），系统调用封装在失败时**必须**返回 `-1` 并设置 `errno` 为对应 Linux 错误码。
- `rand`/`srand` 的状态由运行时私有页保存；`srand(seed)` 后**必须**可重复产生同一序列，`rand()` 返回值**必须**为非负且不大于 `RAND_MAX`（本版 `RAND_MAX` 为 `2147483647`）。
- 堆分配**必须**来自运行时自身向内核申请的匿名内存；`malloc`/`calloc`/`realloc` 返回的指针**必须**满足至少 16 字节对齐；`free` 在本版**可以**为空操作，其内存仅需在进程退出时回收。
- 运行时对象**不得**依赖启动顺序以外的外部初始化；`srand` 未调用时 `rand()` **必须**具有确定性的初始状态。
- 空 `PATH` 环境下 `li build` **必须**仍能生成含兼容层调用的可执行文件。

### 3.3 C 标准库兼容接口（REQ-STDLIB-12，原 §3）

以下函数**必须**按 C 标准（ISO/IEC 9899）对应函数的整数/字符串/内存语义工作，除本规范另有说明外不设置 `errno`（`malloc` 失败除外：返回空指针）。本版仅承诺以下集合：

| 头文件组 | 函数 | 语义要点 |
|---|---|---|
| `<stdlib.h>` | `abs`、`labs`、`llabs` | 返回整数绝对值；32 位参数/返回 |
| `<stdlib.h>` | `atoi` | 跳过前导空白，解析可选符号与十进制数字，溢出行为为实现定义 |
| `<stdlib.h>` | `srand`、`rand` | 确定性伪随机序列；状态私有于运行时 |
| `<stdlib.h>` | `malloc`、`calloc`、`realloc`、`free` | 对齐堆块；`calloc` 清零；`realloc` 保留 `min(old,new)` 字节；`free` 可为空操作 |
| `<stdlib.h>` | `qsort` | 按 C ABI 回调比较函数排序连续数组，使用插入排序；比较器通过函数指针调用 |
| `<stdlib.h>` | `exit`、`_exit` | 以给定状态调用 `exit_group` 终止进程，不运行 atexit 处理器 |
| `<string.h>` | `memchr`、`memcmp`、`memcpy`、`memmove`、`memset` | 字节操作；`memmove` 支持重叠区域 |
| `<string.h>` | `strlen`、`strcmp`、`strncmp` | 以 NUL 结尾字符串的长度与比较 |
| `<string.h>` | `strcpy`、`strncpy`、`strcat`、`strncat` | 复制与拼接；`strncpy` 按标准补零 |
| `<string.h>` | `strchr`、`strrchr`、`strstr` | 字符/子串查找，未命中返回空指针 |
| `<string.h>` | `strdup` | 分配并复制字符串；失败返回空指针 |
| `<stdio.h>` | `printf`、`sprintf`、`snprintf` | 见下段格式化规则 |
| `<stdio.h>` | `puts`、`putchar` | 写标准输出并追加换行/单字节；返回非负或 EOF |
| `<stdlib.h>` | `atol`、`atoll`、`strtol`、`strtoll`、`strtoul`、`strtoull`、`bsearch`、`abort` | 64 位长整数解析（支持 2..36 进制、`endptr`、溢出置 `ERANGE` 返回饱和值）；二分查找；`abort` 以 134 终止进程 |
| `<string.h>` | `strnlen` | 受限长度字符串长度（POSIX/安全扩展） |
| `<unistd.h>`/`<sys/stat.h>` | `access`、`dup2`、`fsync`、`ftruncate`、`getcwd`、`chdir`、`rename`、`mkdir`、`rmdir` | 文件与目录系统调用封装，失败返回 `-1` 并置 `errno` |

- 格式化函数**必须**支持转换：`%s`、`%c`、`%d`、`%i`、`%u`、`%x`、`%X`、`%o`，长度修饰 `l`、`ll`、`z`，以及宽度零填充（如 `%05d`）；变参按顺序读取，参数个数不足或类型不匹配为未定义行为（与 C 一致）。
- `snprintf` **必须**最多写入 `size - 1` 个字符并补 NUL，返回本应写入的字符数（不含 NUL）；`sprintf` **必须**写入完整结果并补 NUL。
- 本版**不**支持浮点转换（`%f`/`%e`/`%g`）、`%p`、`%n`、字段精度与位置参数；依赖这些转换的程序行为未定义，绑定**不得**声明支持。
- `free` 为空的实现**必须**在文档与绑定安全契约中声明，以明确进程生命周期内的内存占用语义。

### 3.4 POSIX 兼容接口（REQ-STDLIB-13，原 §4）

以下接口**必须**按 POSIX.1-2017 对应函数语义工作（在 Linux x86_64 系统调用语义范围内），失败时返回 `-1`（`syscall` 返回负错误码除外见下）并设置 `errno`：

| 头文件组 | 函数 | 语义要点 |
|---|---|---|
| `<unistd.h>` | `read`、`write` | 字节读写；返回值与短读/短写语义同 POSIX |
| `<fcntl.h>` | `open` | 接收 Linux `O_*` 标志数值与可选 `mode`；返回文件描述符 |
| `<unistd.h>` | `close` | 关闭描述符；错误置 `errno` |
| `<unistd.h>` | `lseek` | `whence` 为 0/1/2 对应 `SEEK_SET/CUR/END` |
| `<unistd.h>` | `unlink`、`isatty` | 删除路径、检测终端 |
| `<unistd.h>` | `pipe` | 向 `int[2]` 写入读写端描述符 |
| `<unistd.h>` | `dup`、`fork` | 复制描述符、派生子进程（子进程返回 0，父进程返回子 PID） |
| `<unistd.h>` | `getpid`、`getppid`、`getuid`、`geteuid`、`getgid`、`getegid`、`getpagesize` | 查询进程/用户/组标识与页大小（Linux x86_64 为 4096） |
| `<unistd.h>` | `syscall` | 以给定系统调用号与至多 6 个参数直接执行系统调用；成功返回内核返回值，失败返回 `-errno`（C 库 `syscall` 惯例） |
| `<errno.h>` | `__errno_location` | 返回指向当前 `errno` 槽的指针 |

- `open`、`read` 等系统调用封装**必须**把 Linux 返回的 `-errno` 转换为 `-1` 并写入 `errno`；`fork` 失败同样返回 `-1`。
- 进程/用户标识与 `getpagesize` 由内核查询或架构常量给出，**不得**依赖宿主 libc。
- 本版**不**提供 `FILE*` 流接口（`fopen`/`fread`/`fprintf` 等）、目录遍历（`opendir`）、`stat`/`fstat`、套接字、线程与信号接口；需要这些接口的绑定**必须**等待后续版本。
- 所有路径参数与缓冲区**不得**跨越 li 语义的借用边界；调用者负责满足 08 FFI 安全契约（缓冲区长度、可写性、NUL 结尾）。

### 3.5 限制与未包含范围（REQ-STDLIB-14，原 §6）

- 语言前端当前支持的函数返回/参数类型以整数、布尔与单位为主；结构体、联合体、变长数组、浮点与 li 源码级裸指针声明尚未进入前端，因此以下 08 FFI 条款在本版**无法**由 li 源码触发，标记为未验证：`LI-FFI-0005`（未定长结构体）、`LI-FFI-0007`（`@repr(packed)` 未对齐引用）、`LI-FFI-0009`（内联汇编未知约束）。
- 兼容层当前仅覆盖第 3、4 节列出的符号；未列出的 C/POSIX 符号在本版未实现，不得声称兼容。绑定使用未列出符号时会在链接阶段因未定义符号失败。
- 非 `x86_64-unknown-linux-gnu` 目标的 C ABI 与兼容层未实现；Windows/Darwin/裸机目标不链接兼容层对象。
- `free` 不回收内存、`qsort` 为插入排序、`rand` 的算法序列属于实现细节；它们不承诺性能或与某宿主 libc 的序列一致。
- C 标准符合性测试仅覆盖第 3、4 节定义的行为子集与 08 FFI 边界；完整 C 标准测试套件（如浮点、locale、宽字符、线程）未运行，标记为未验证。

## 4. 流程

本章描述使用本规格的操作流程，不新增语义规则。

1. 按目标与构建档位选择 C/POSIX 兼容层符号集合。
2. 在链接阶段解析兼容符号并检查未定义符号。
3. 按 §2 约束生成运行时对象与生成路径。
4. 按 §7 运行兼容性测试并记录结果。

- **REQ-STDLIB-40**：实现**必须**按上述流程顺序执行本规格；任一步失败不得产出被验收的构建产物。

## 5. 错误码

- **ERR-STDLIB-01**：本文列出的错误行为**必须**以 §5 所示或[错误码注册表](../diagnostics/codes.zh-CN.md)登记的稳定错误码报告；未登记错误码不得出现在发布构建中。

### 5.1 FFI 调用约定与错误码（ERR-STDLIB-01，原 §5）

- 兼容层符号名**必须**与本节函数名完全一致，且为 ASCII；通过 `@link_name` 重命名后按重命名后的符号解析。
- 兼容层与 li 之间的参数/返回类型**必须**满足 08 FFI §4 的 FFI 安全类型规则；本版 li 源级常用 `i32`/`bool`/`()`，指针类型在 ABI 层为机器字（64 位）。
- 函数指针（如 `qsort` 的比较器）**必须**按 C ABI 调用；比较器返回值按 32 位有符号整数解释。
- 接口描述（`li ffi-desc`）**必须**把 `extern "C"` 声明记录为 `import`、`@export` 记录为 `export`，并包含 ABI、参数/返回布局、端序、展开边界与链接类别；`--ffi-check` 不一致时**必须**报 `LI-FFI-0008`。
- 兼容层调用遵循 08 FFI 诊断：不支持的 ABI/目标报 `LI-FFI-0001`，不安全类型报 `LI-FFI-0003`，布局溢出报 `LI-FFI-0006`，动态链接请求报 `LI-FFI-0010`，展开边界违规报 `LI-FFI-0020`。
- 兼容层不提供异常/展开边界转换；从兼容层返回 li 侧后，错误通过返回值与 `errno` 表达。

## 6. 权限

本模块不定义运行时能力，也不新增权限种类。

- **REQ-STDLIB-60**：本文条款不得被解释为授予文件、网络、进程或环境变量访问权限；权限授予、声明与强制以[权限模型](../permissions/README.zh-CN.md)为准。

## 7. 量化指标

| 指标 | 目标 | 测量方法 | 样本量 | 口径 | 回退条件 |
|---|---|---|---|---|---|
| 成对条款与标题 | 中英条款 ID 集合相等，标题深度序列一致 | 运行 §9 中的检查脚本 | 全量文档 | 精确计数，缺失即失败 | 任一不一致即门禁失败 |
| 错误码引用 | 正文引用的错误码均在注册表登记 | 运行 §9 中的检查脚本 | 全量错误码 | 精确计数 | 存在未登记码即门禁失败 |
| 性能阈值 | 本文不设数值性能阈值 | 由[基准规范](../benchmarks/README.zh-CN.md)的 `BENCH-*` 条款给出 | 按基准规范 | 按基准规范 | 未实测不得声称通过 |

兼容层按 M7 实测子集验证，完整符号表逐项核对未执行（TBD：缺完整符号清单基线，解除条件为产出与规范清单逐项比对的脚本）。

- **BENCH-STDLIB-01**：本文条款数 10 条、契约小节 5 节，中英两侧数量**必须**相等；测量方法为 §9 的脚本计数，样本为全量文档，回退条件为计数不等即失败。

## 8. 兼容版本

- 本文档冻结于 M0（`spec_version: 0.1.0`，状态 `frozen`）；语义变更只能由新 edition 引入，并至少提前一个 edition 给出废弃警告。
- 错误码与错误行为在 1.0.0 前保持稳定；新增或改变错误码**必须**更新[错误码注册表](../diagnostics/codes.zh-CN.md)并保持中英成对。
- **REQ-STDLIB-80**：版本变化**必须**按[门禁规范](../gates/README.zh-CN.md)记录证据；未在目标矩阵声明的目标不得被声称为已支持。

## 9. 验收用例

| 用例 | 类型 | 测试 | 通过标准 |
|---|---|---|---|
| AC-STDLIB-01 | 自动化脚本 | 运行本节检查脚本比较中英两侧条款 ID、验收用例 ID 与标题深度序列 | 输出 `ok=True` |
| AC-STDLIB-02 | 明确测试项 | 兼容层符号表与 §3、§4 的接口清单一致；未定义符号在链接期报错 | 用例全部通过，无未预期失败 |
| AC-STDLIB-03 | 自动化脚本 | 检查正文所有错误码均在注册表登记 | 未登记错误码 0 个 |

### 9.1 验证关注点

- 运行时自测入口 `li_c_test_core`、`li_c_test_strings`、`li_c_test_mem`、`li_c_test_alloc`、`li_c_test_printf`、`li_c_test_posix`、`li_c_test_qsort` **必须**返回 0 表示通过，非零表示失败点编号；`tests/ffi/ffi_core.li` 在 x86_64 Linux 上实际运行并以退出码 42 表示全部通过。
- 跨语言 C ABI 符合性由 `tests/ffi/ffi_cabi.li` 验证（0/1/6/8 参数、栈参数、bool 边界、导出/导入同名），黄金向量见 `tests/ffi/c_abi_vectors.txt`，参考实现见 `tests/ffi/c_oracle.c`（仅测试期宿主 C 编译器构建，不进入生成路径）。
- 展开边界由 `tests/ffi/ffi_unwind.li` 验证 `@abort_on_unwind` 导出函数的 C ABI 调用。
- 诊断由 `tests/cases/ffi_err_*.li` 与 `tests/test_ffi.c` 验证；接口描述与哈希校验由 `tests/ffi` 套件验证。
- 符合性证据**必须**在 `docs/{zh-CN,en}/m7.md` 与 `笔记.md` 中区分“已验证”与“未验证”。

### 9.2 验收检查脚本

```sh
python3 - <<'PY'
import re, sys
en = open('docs/stdlib/README.md', encoding='utf-8').read()
zh = open('docs/stdlib/README.zh-CN.md', encoding='utf-8').read()
def ids(t, p):
    return sorted(set(re.findall(p + r'-\d+', t)))
def heads(t):
    d, f = [], False
    for l in t.splitlines():
        if l.startswith('```'):
            f = not f
            continue
        if not f:
            m = re.match(r'^(#{1,6})\s', l)
            if m:
                d.append(len(m.group(1)))
    return d
rc = 'REQ-STDLIB'
ac = 'AC-STDLIB'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 10
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
