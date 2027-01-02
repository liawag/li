# li Architecture Summary

English | [简体中文](ARCHITECTURE.zh-CN.md)

The full architecture documentation is in [`docs/architecture/README.md`](docs/architecture/README.md). This summary lists the main boundaries.

## Pipeline

Source (UTF-8) -> lexer (`src/lexer.c`) -> parser/AST (`src/parser.c`) -> semantic analysis and borrow checks (`src/sema.c`, `src/type.c`) -> typed IR (`src/ir.c`) -> inliner and optimizer (`src/inline.c`, `src/opt.c`) -> target code generator (`src/codegen_*.c`) -> LIOBJ1 object (`src/object.c`) -> static linker (`src/linker.c`) -> native image.

## Deliverables

- `li` and standalone tools `li-fmt`, `li-lint`, `li-doc`, `li-lsp`, `li-dap`.
- Native backends for x86_64, aarch64, riscv64, armv7, and thumbv7em; runtime objects for each backend plus a C/POSIX compatibility object (`src/runtime_c_x86_64.c`).
- Test-only interpreter `li_interp`; it is not part of the delivered runtime.

## Boundaries

| Boundary | Document |
|---|---|
| Language semantics | [`docs/specification/language/README.md`](docs/specification/language/README.md) |
| Object format and linking | [`docs/specification/linker/README.md`](docs/specification/linker/README.md) |
| C ABI and FFI | [`docs/specification/language/08-ffi.en.md`](docs/specification/language/08-ffi.en.md) |
| C/POSIX compatibility | [`docs/specification/stdlib/README.md`](docs/specification/stdlib/README.md) |
| Permissions and sandbox | [`docs/specification/permissions/README.md`](docs/specification/permissions/README.md) |
| Diagnostics and error codes | [`docs/specification/diagnostics/README.md`](docs/specification/diagnostics/README.md) |
| Current implementation boundary | [`docs/architecture/README.md`](docs/architecture/README.md#6-current-implementation-boundary) |

Architectural decisions are recorded in [`docs/adr/`](docs/adr/README.md).
