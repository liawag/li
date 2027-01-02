# Architecture

English | [简体中文](README.zh-CN.md)

## 1. Purpose and Scope

This document maps the implementation in `src/` and `include/li/` to the contracts in the [specification](../specification/README.md). It describes module boundaries, the compilation pipeline, data flow, and the current implementation boundary. Normative behavior is defined by the specifications; this document does not create new requirements.

## 2. Layer and Module Map

| Area | Primary source files | Responsibility |
|---|---|---|
| Base library and utilities | `src/base.c`, `src/tools_common.c`, `include/li/base.h`, `include/li/tools.h` | Allocation helpers, buffers, paths, monotonic clock, shared tool helpers |
| Targets and configuration | `src/targets.c`, `src/cfg.c`, `include/li/targets.h`, `include/li/cfg.h`, `targets/targets.json` | Target descriptions, triple parsing, features, `@cfg` evaluation |
| Lexer | `src/lexer.c`, `src/unicode_xid.inc`, `include/li/lexer.h` | UTF-8 decoding, tokens, identifiers, keywords, literals |
| Parser and AST | `src/parser.c`, `src/ast_dump.c`, `include/li/ast.h`, `include/li/parser.h` | Grammar, AST construction, diagnostics |
| Semantics | `src/sema.c`, `src/type.c`, `include/li/sema.h` | Name resolution, type checking, ownership/borrow checks |
| IR | `src/ir.c`, `include/li/ir.h` | Typed IR construction and validation |
| Interpreter (test-only) | `src/ir_interp.c`, `src/interp_main.c`, `include/li/interp.h` | Semantic smoke execution; not part of the delivered runtime |
| Optimizer | `src/opt.c`, `src/inline.c`, `include/li/opt.h`, `include/li/inline.h` | Constant folding, simplification, inlining, x86_64 strength reduction |
| Native backends | `src/codegen_x86_64.c`, `src/codegen_aarch64.c`, `src/codegen_riscv64.c`, `src/codegen_armv7.c`, `src/codegen_thumbv7em.c` | Per-target instruction selection and object emission |
| Runtime objects | `src/runtime_x86_64.c`, `src/runtime_aarch64.c`, `src/runtime_riscv64.c`, `src/runtime_armv7.c`, `src/runtime_thumbv7em.c`, `src/runtime_c_x86_64.c` | Entry startup, panic/allocator helpers, C/POSIX compatibility symbols |
| Object and linker | `src/object.c`, `src/linker.c`, `include/li/object.h`, `include/li/linker.h` | LIOBJ1 object model, symbol resolution, relocations, output image writing |
| FFI | `src/ffi.c`, `include/li/ffi.h` | Symbol mangling, FFI validation, interface descriptions |
| Incremental build | `src/cache.c`, `src/progress.c`, `include/li/cache.h`, `include/li/progress.h` | Query/build cache keys and progress reporting |
| Diagnostics | `src/main.c`, `include/li/ast.h` | Error rendering, exit codes, bilingual messages used by `li check`/`li build` |
| Toolchain | `src/fmt.c`, `src/lint.c`, `src/doc.c`, `src/lsp.c`, `src/dap.c`, `src/protocol.c`, `src/tool_main.c` | Formatter, linter, doc generator, LSP/DAP servers, standalone entry points |
| Documentation tools | `src/site.c`, `src/bilingual_check.c` | Bilingual site generation/checking and repository bilingual checks |
| Package management | `src/manifest.c`, `src/audit.c` | Manifest/lockfile parsing, package build/publish/install, audit |
| Crypto | `src/crypto.c`, `include/li/crypto.h` | SHA-256, SHA-512, Ed25519 |
| Sandbox | `src/sandbox.c`, `include/li/sandbox.h` | Capability sandbox using seccomp-BPF on x86_64 Linux |
| CLI | `src/main.c` | Command dispatch, `check`/`build` pipelines, version output |

## 3. Compilation Pipeline

The `li build` path in `src/main.c` runs the following stages:

1. **Configuration**: parse `--target`, `--cfg-feature`, `--profile`, `--panic`, `--test`, `--proc-macro`; resolve the target description and features through `src/targets.c` and `src/cfg.c`.
2. **Front end**: lex `src/lexer.c`, parse to AST `src/parser.c`, then name/type/borrow analysis `src/sema.c`/`src/type.c`. Each stage reports stable `LI-*` diagnostic codes and does not write artifacts on failure.
3. **IR and optimization**: lower to IR in `src/ir.c`; `src/inline.c` performs function inlining; `src/opt.c` runs the optimizer.
4. **Code generation**: the selected backend emits an object representation using the shared object model. The x86_64 backend is the primary native path; aarch64, riscv64, armv7, and thumbv7em are used for cross-target builds.
5. **Linking**: `src/linker.c` resolves symbols, applies relocations, links the target runtime object and startup code, and writes the output image (ELF64/ELF32, PE32+, or Mach-O depending on target).
6. **Caching and progress**: `src/cache.c` stores content-addressed compile results; `src/progress.c` emits progress steps when enabled.

## 4. Data Flow and Interface Contracts

- **Source to AST**: UTF-8 source is decoded to tokens; identifiers are NFC-normalized during lexing; Chinese and English keywords map to the same token kinds.
- **AST to IR**: semantic analysis attaches resolved symbols and types; ownership and borrow checks run before IR construction. Diagnostics use `LI-*` codes registered in the [error-code registry](../specification/diagnostics/codes.en.md).
- **IR to object**: code generators consume the typed IR and produce target object records. The LIOBJ1 object contract, symbol naming, relocation model, and output layouts are defined in the [linker specification](../specification/linker/README.md).
- **ABI boundary**: C ABI declarations, `@export`, `@link_name`, interface descriptions, and unwind behavior follow [08 FFI and ABI](../specification/language/08-ffi.en.md) and the [C library/POSIX specification](../specification/stdlib/README.md).
- **Tool boundaries**: `li check`, `li build`, `li fmt`, `li lint`, `li doc`, `li lsp`, `li dap`, `li bilingual-check`, `li sandbox`, manifest/package commands, `li site`, and `li audit` are dispatched in `src/main.c` or `src/tool_main.c`; their IO capability declarations are listed in the [permission model](../specification/permissions/README.md).

## 5. ABI and Memory Model References

- Language-level memory and ownership rules: [04 Memory model](../specification/language/04-memory.en.md).
- C ABI, FFI-safe types, symbol naming, and unwind boundary: [08 FFI and ABI](../specification/language/08-ffi.en.md).
- Object format, relocations, and output image layout: [linker specification](../specification/linker/README.md).
- Runtime symbol set and C/POSIX compatibility behavior: [stdlib specification](../specification/stdlib/README.md).
- Permission and sandbox boundary: [permission model](../specification/permissions/README.md) and [ADR-0002](../adr/0002-capability-sandbox.en.md).

## 6. Current Implementation Boundary

The specification covers a broader language surface than the current compiler. Verified by the repository test suites:

- The compiler supports `i32`/`bool`/`()`/`f32`/`f64`, functions, `let`/`if`/`while`/`return`, modules, `extern`/`@export`/`@link_name`/`@link`/`@abort_on_unwind`, `@bilingual`, and bilingual doc comments. `f32`/`f64` arithmetic, comparisons, parameters, and returns are implemented on x86_64 Linux and in the test-only interpreter. Structs with scalar fields (`i32`/`bool`/`f32`/`f64`) are implemented for local variables, struct literals, and field reads/writes on x86_64 Linux; fixed-size scalar arrays are implemented for local array literals and constant-index reads/writes. Struct parameters/returns, nested structs, dynamic indexing, strings, and generics are not implemented in the current compiler.
- Native code generation and linking are exercised on x86_64 Linux; aarch64, riscv64, armv7, and thumbv7em have backends used for cross-target format/smoke checks. Tier 2/3 targets are not all run-tested on real hardware.
- The C library/POSIX compatibility object implements the symbol lists in [stdlib §3–§4](../specification/stdlib/README.md); other interfaces, including `FILE*` streams, are not implemented.
- The capability sandbox uses seccomp-BPF and is available only on x86_64 Linux; other hosts report an error instead of degrading silently.
- Package management uses local or content-addressed index directories; remote HTTP/Git transport and full semantic-version resolution are not implemented. Crypto primitives are self-built and have not undergone side-channel review.
- The official packages under `libs/` are minimal compilable interface packages that validate manifest, test, doc, and audit contracts; they are not complete domain algorithm libraries.

Unimplemented items listed above are tracked as `TBD` in the relevant specification or as `unverified` in release evidence; they are not claimed as implemented.
