# 架构

简体中文 | [English](README.md)

## 1. 目的与范围

本文档把 `src/` 与 `include/li/` 中的实现映射到[规范](../specification/README.zh-CN.md)中的契约，描述模块边界、编译管线、数据流与当前实现边界。规范行为以规范文档为准；本文档不新增要求。

## 2. 分层与模块映射

| 领域 | 主要源文件 | 职责 |
|---|---|---|
| 基础库与工具 | `src/base.c`、`src/tools_common.c`、`include/li/base.h`、`include/li/tools.h` | 分配辅助、缓冲区、路径、单调时钟、共享工具函数 |
| 目标与配置 | `src/targets.c`、`src/cfg.c`、`include/li/targets.h`、`include/li/cfg.h`、`targets/targets.json` | 目标描述、三元组解析、特性、`@cfg` 求值 |
| 词法 | `src/lexer.c`、`src/unicode_xid.inc`、`include/li/lexer.h` | UTF-8 解码、记号、标识符、关键字、字面量 |
| 语法与 AST | `src/parser.c`、`src/ast_dump.c`、`include/li/ast.h`、`include/li/parser.h` | 文法、AST 构建、诊断 |
| 语义 | `src/sema.c`、`src/type.c`、`include/li/sema.h` | 名字解析、类型检查、所有权/借用检查 |
| IR | `src/ir.c`、`include/li/ir.h` | 类型化 IR 构建与校验 |
| 解释器（仅测试） | `src/ir_interp.c`、`src/interp_main.c`、`include/li/interp.h` | 语义冒烟执行；不属于交付运行时 |
| 优化器 | `src/opt.c`、`src/inline.c`、`include/li/opt.h`、`include/li/inline.h` | 常量折叠、化简、内联、x86_64 强度削减 |
| 原生后端 | `src/codegen_x86_64.c`、`src/codegen_aarch64.c`、`src/codegen_riscv64.c`、`src/codegen_armv7.c`、`src/codegen_thumbv7em.c` | 各目标指令选择与对象生成 |
| 运行时对象 | `src/runtime_x86_64.c`、`src/runtime_aarch64.c`、`src/runtime_riscv64.c`、`src/runtime_armv7.c`、`src/runtime_thumbv7em.c`、`src/runtime_c_x86_64.c` | 入口启动、panic/分配器辅助、C/POSIX 兼容符号 |
| 目标文件与链接器 | `src/object.c`、`src/linker.c`、`include/li/object.h`、`include/li/linker.h` | LIOBJ1 对象模型、符号解析、重定位、输出镜像写出 |
| FFI | `src/ffi.c`、`include/li/ffi.h` | 符号修饰、FFI 校验、接口描述 |
| 增量构建 | `src/cache.c`、`src/progress.c`、`include/li/cache.h`、`include/li/progress.h` | 查询/构建缓存键与进度报告 |
| 诊断 | `src/main.c`、`include/li/ast.h` | `li check`/`li build` 的错误渲染、退出码、双语消息 |
| 工具链 | `src/fmt.c`、`src/lint.c`、`src/doc.c`、`src/lsp.c`、`src/dap.c`、`src/protocol.c`、`src/tool_main.c` | 格式化、lint、文档生成、LSP/DAP 服务、独立入口 |
| 文档工具 | `src/site.c`、`src/bilingual_check.c` | 双语站点生成/检查与仓库双语检查 |
| 包管理 | `src/manifest.c`、`src/audit.c` | 清单/锁文件解析、包构建/发布/安装、审计 |
| 密码学 | `src/crypto.c`、`include/li/crypto.h` | SHA-256、SHA-512、Ed25519 |
| 沙箱 | `src/sandbox.c`、`include/li/sandbox.h` | x86_64 Linux 上基于 seccomp-BPF 的能力沙箱 |
| CLI | `src/main.c` | 命令分发、`check`/`build` 管线、版本输出 |

## 3. 编译管线

`src/main.c` 中的 `li build` 路径依次执行：

1. **配置**：解析 `--target`、`--cfg-feature`、`--profile`、`--panic`、`--test`、`--proc-macro`；通过 `src/targets.c` 与 `src/cfg.c` 解析目标描述与特性。
2. **前端**：`src/lexer.c` 词法分析，`src/parser.c` 解析为 AST，`src/sema.c`/`src/type.c` 做名字、类型与借用分析。各阶段报告稳定 `LI-*` 诊断码，失败时不写出产物。
3. **IR 与优化**：`src/ir.c` 下沉到 IR；`src/inline.c` 执行函数内联；`src/opt.c` 运行优化器。
4. **代码生成**：所选后端使用共享对象模型生成目标对象表示。x86_64 后端是主要原生路径；aarch64、riscv64、armv7 与 thumbv7em 用于交叉目标构建。
5. **链接**：`src/linker.c` 解析符号、应用重定位、链接目标运行时对象与启动代码，并按目标写出输出镜像（ELF64/ELF32、PE32+ 或 Mach-O）。
6. **缓存与进度**：`src/cache.c` 保存内容寻址的编译结果；`src/progress.c` 在启用时输出进度步骤。

## 4. 数据流与接口契约

- **源码到 AST**：UTF-8 源码解码为记号；标识符在词法阶段做 NFC 规范化；中英文关键字映射到相同记号种类。
- **AST 到 IR**：语义分析附加解析后的符号与类型；所有权与借用检查在 IR 构建前完成。诊断使用[错误码注册表](../specification/diagnostics/codes.zh-CN.md)中登记的 `LI-*` 码。
- **IR 到对象**：代码生成器消费类型化 IR 并生成目标对象记录。LIOBJ1 对象契约、符号命名、重定位模型与输出布局由[链接器规范](../specification/linker/README.zh-CN.md)定义。
- **ABI 边界**：C ABI 声明、`@export`、`@link_name`、接口描述与展开行为遵循 [08 FFI 与 ABI](../specification/language/08-ffi.zh-CN.md)与 [C 标准库/POSIX 规范](../specification/stdlib/README.zh-CN.md)。
- **工具边界**：`li check`、`li build`、`li fmt`、`li lint`、`li doc`、`li lsp`、`li dap`、`li bilingual-check`、`li sandbox`、清单/包管理命令、`li site` 与 `li audit` 由 `src/main.c` 或 `src/tool_main.c` 分发；其 IO 能力声明见[权限模型](../specification/permissions/README.zh-CN.md)。

## 5. ABI 与内存模型引用

- 语言级内存与所有权规则：[04 内存模型](../specification/language/04-memory.zh-CN.md)。
- C ABI、FFI 安全类型、符号命名与展开边界：[08 FFI 与 ABI](../specification/language/08-ffi.zh-CN.md)。
- 目标格式、重定位与输出镜像布局：[链接器规范](../specification/linker/README.zh-CN.md)。
- 运行时符号集与 C/POSIX 兼容行为：[标准库规范](../specification/stdlib/README.zh-CN.md)。
- 权限与沙箱边界：[权限模型](../specification/permissions/README.zh-CN.md)与 [ADR-0002](../adr/0002-capability-sandbox.zh-CN.md)。

## 6. 当前实现边界

规范覆盖的语言表面大于当前编译器。以下由仓库测试套件验证：

- 编译器支持 `i32`/`bool`/`()`/`f32`/`f64`、函数、`let`/`if`/`while`/`return`、模块、`extern`/`@export`/`@link_name`/`@link`/`@abort_on_unwind`、`@bilingual` 与双语文档注释。`f32`/`f64` 算术、比较、参数与返回值已在 x86_64 Linux 与测试用解释器中实现。带标量字段（`i32`/`bool`/`f32`/`f64`）的结构体已在 x86_64 Linux 上支持局部变量、结构体字面量与字段读写；定长标量数组已支持局部数组字面量与常量下标读写。结构体参数/返回值、嵌套结构体、动态下标、字符串与泛型尚未在当前编译器中实现。
- 原生代码生成与链接在 x86_64 Linux 上经过测试；aarch64、riscv64、armv7 与 thumbv7em 具备用于交叉目标格式/冒烟检查的后端。Tier 2/3 目标尚未全部在真实硬件上运行测试。
- C 标准库/POSIX 兼容对象实现了[标准库规范 §3–§4](../specification/stdlib/README.zh-CN.md)中的符号清单；其他接口（含 `FILE*` 流）未实现。
- 能力沙箱使用 seccomp-BPF，仅在 x86_64 Linux 可用；其他宿主报告错误而非静默降级。
- 包管理使用本地或内容寻址索引目录；未实现远程 HTTP/Git 传输与完整语义化版本求解。密码学原语为自研，未经过侧信道审查。
- `libs/` 下的官方库包是可编译的最小接口包，用于验证清单、测试、文档与审计契约，不是完整的领域算法库。

上述未实现项在对应规范中记为 `TBD`，或在发布证据中记为 `unverified`；不声称已实现。
