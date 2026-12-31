# li

**简体中文版：[README.zh-CN.md](README.zh-CN.md)** · English edition (this file)

**li** (Chinese name "李", rarely used in practice) is a general-purpose language for systems, remote, CLI, servers, Web, embedded, real-time, scientific computing, AI, scripting, DSLs, automation, and every other computing domain. Its compiler, backend, object format, linker, startup code, and minimal runtime are all built from scratch, emitting native binaries directly; the official libraries are written in li.

> Current status: **M0 (specification freeze) in progress**, version 0.1.0. No usable compiler yet.

## Core Properties

- Rust-style ownership and borrow checking by default on a zero-cost path; the safe subset is fully defined with no undefined behavior; `unsafe` is explicit, auditable, and countable.
- Explicit optional memory modes: GC, RC, arena, manual; crossing mode boundaries requires explicit conversion.
- Full bilingualism: Chinese and English keywords, standard library APIs, errors, documentation, and toolchain are equivalent; mixed Chinese-English source is legal; one shared AST/IR.
- Self-built IR, optimizer, native backends, common intermediate object format, and linker; cross-compile all Tier targets from any single platform; no LLVM/GCC/Clang code generation.
- Complete C standard library + POSIX compatibility layer (B3, a dedicated milestone at M7).
- Decentralized-by-default package management: content addressing, pluggable indexes, default-on signature verification, offline builds.
- Capability-based permissions, deny by default; untrusted code runs in non-VM sandboxes; virtual machines are strictly forbidden and every program is compiled directly to native binaries by the self-built backend.
- Self-built toolchain compatible with LSP/DAP: `li`, `li-lsp`, `li-dap`, `li-fmt`, `li-lint`, `li-doc`.

## Milestones

| Milestone | Version | Content |
|---|---|---|
| M0 | 0.1.0 | Specification freeze: language, bilingual, domains, tiers, benchmarks, diagnostics, manifest/lockfile, permissions, gates |
| M1 | 0.2.0 | Self-built C foundation library; lexer/parser/AST; unified AST/IR entry |
| M2 | 0.3.0 | Type system, ownership/borrow checking, optional memory modes |
| M3 | 0.4.0 | Self-built IR + interpreter/bytecode, semantic smoke tests across all domains |
| M4 | 0.5.0 | First native backend x86_64: codegen, object format, linker, startup code, minimal runtime |
| M5 | 0.6.0 | Optimizer; performance targets met (high-spec benchmark host) |
| M6 | 0.7.0 | Multi-architecture and all-target cross-compilation from one platform |
| M7 | 0.8.0 | Complete C standard library + POSIX compatibility layer (B3) |
| M8 | 0.9.0 | Standard library + FFI + official libraries for all domains; toolchain |
| M9 | 0.10.0 | Package management and ecosystem |
| M10 | 1.0.0 | Final acceptance |

Exit gates for each milestone are in [`spec/en/gates/README.md`](spec/en/gates/README.md).

## Documentation Map

| Document | Purpose |
|---|---|
| [`AGENTS.md`](AGENTS.md) | Working rules (binding) |
| [`笔记.md`](笔记.md) | Live notes, decision log, progress |
| [`docs/en/README.md`](docs/en/README.md) | M0 milestone record and freeze checklist |
| [`spec/en/README.md`](spec/en/README.md) | Master index of specifications (all M0 specs) |

Chinese editions live under `spec/zh-CN/` and `docs/zh-CN/` with the same relative paths as the English trees.

## Repository Layout

```
spec/        Normative specifications (language, bilingual, domains, targets, benchmarks, diagnostics, manifest, permissions, gates, glossary)
docs/zh-CN/  Documentation and milestone records; docs/en/ mirrors it in English
src/ include/  Compiler body (C11/C17, from M1)
libs/        Official libraries (written in li, from M8; layout libs/<category>/<subcategory>/<package>/li.toml + src/)
tools/       li-lsp, li-dap, li-fmt, li-lint, li-doc (from M8)
tests/       Tests; benchmarks/ benchmarks; scripts/ repository scripts
```

## Building

M0 has no executable artifacts. From M1 on, the compiler body is built as C11/C17. The current M1 pilot builds `li` and unit tests with `./scripts/build.sh` and runs end-to-end tests with `./tests/run_tests.sh`; the pilot covers only AArch64 Linux and an `i32`/`bool`/`()` subset.

## License

- Compiler and core toolchain: Apache-2.0 (see [`LICENSE`](LICENSE)).
- Standard library: permissive (Apache-2.0 OR MIT, dual-licensed).
- Commercial layer: separately licensed; pricing undecided.

Package signing and supply-chain auditing are never paywalled.

## Contributing

Read `AGENTS.md` and `笔记.md` first. Every documentation change must update the paired Chinese and English files at the same relative path.
