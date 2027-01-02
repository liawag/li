# li 架构摘要

简体中文 | [English](ARCHITECTURE.md)

完整架构文档见 [`docs/architecture/README.zh-CN.md`](docs/architecture/README.zh-CN.md)。本摘要列出主要边界。

## 编译管线

源码（UTF-8）-> 词法器（`src/lexer.c`）-> 语法器/AST（`src/parser.c`）-> 语义分析与借用检查（`src/sema.c`、`src/type.c`）-> 类型化 IR（`src/ir.c`）-> 内联与优化（`src/inline.c`、`src/opt.c`）-> 目标代码生成（`src/codegen_*.c`）-> LIOBJ1 对象（`src/object.c`）-> 静态链接器（`src/linker.c`）-> 原生镜像。

## 交付物

- `li` 与独立工具 `li-fmt`、`li-lint`、`li-doc`、`li-lsp`、`li-dap`。
- x86_64、aarch64、riscv64、armv7 与 thumbv7em 原生后端；各后端运行时对象与 C/POSIX 兼容对象（`src/runtime_c_x86_64.c`）。
- 仅用于测试的解释器 `li_interp`，不属于交付运行时。

## 边界

| 边界 | 文档 |
|---|---|
| 语言语义 | [`docs/specification/language/README.zh-CN.md`](docs/specification/language/README.zh-CN.md) |
| 目标格式与链接 | [`docs/specification/linker/README.zh-CN.md`](docs/specification/linker/README.zh-CN.md) |
| C ABI 与 FFI | [`docs/specification/language/08-ffi.zh-CN.md`](docs/specification/language/08-ffi.zh-CN.md) |
| C/POSIX 兼容 | [`docs/specification/stdlib/README.zh-CN.md`](docs/specification/stdlib/README.zh-CN.md) |
| 权限与沙箱 | [`docs/specification/permissions/README.zh-CN.md`](docs/specification/permissions/README.zh-CN.md) |
| 诊断与错误码 | [`docs/specification/diagnostics/README.zh-CN.md`](docs/specification/diagnostics/README.zh-CN.md) |
| 当前实现边界 | [`docs/architecture/README.zh-CN.md`](docs/architecture/README.zh-CN.md#6-当前实现边界) |

架构决策记录在 [`docs/adr/`](docs/adr/README.zh-CN.md)。
