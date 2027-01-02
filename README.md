# li

**Simplified Chinese edition: [README.zh-CN.md](README.zh-CN.md)** · English edition (this file)

> **Current status**: **M0** (specification freeze, 0.1.0), **M1** (basic compiler frontend, 0.2.0), **M2** (type system and ownership, 0.3.0), **M3** (self-built IR and all-domain semantic smoke tests, 0.4.0), **M4** (first native backend x86_64, 0.5.0), and **M5** (optimizer and performance, 0.6.0, tag `v0.6.0`) are complete. On the 4-core/8GB M5 benchmark host (native x86_64, 4 cores via `taskset`) the measured gates are: 1M-line cold compile 1.4–1.9 s with ~447 MB peak RSS (≤5 s / ≤0.5GB), incremental compile p95 85.36 ms over 20 modifications of a 60,000-line project (<100 ms), and the 4-kernel performance protocol reaches a C/li geometric-mean speed ratio of 1.188 versus C `-O3` (gate >1.00, each item ≥0.95); per the owner decision R8-M5-06 the full §4.2 benchmark set and Rust baseline are deferred to before the M10 formal acceptance (their language capabilities belong to the M7/M8 roadmap). **M6** (multi-architecture and cross-compilation, 0.7.0) is in progress: the machine-readable target description pipeline is frozen and tested, and the AArch64 Linux backend is complete with the full IR→object→link→static-ELF64 pipeline verified by actually running cross-compiled binaries under qemu-aarch64 (cross-backend exit-code equivalence 24/24 across all test cases; six backend/caching defects fixed including the AArch64 calling-convention frame overlap and the split-mode NULL `fn_symbols` dereference); the remaining M6 gates are Windows PE/COFF, Darwin Mach-O, Tier 2 backends, and `@cfg` (see `docs/{zh-CN,en}/m6.md`). The repository is not yet a complete usable compiler.
>
> Milestone records, acceptance evidence, and known limitations are indexed in [`docs/en/README.md`](docs/en/README.md).

## Overview

**li** (Chinese name "李", rarely used in practice) is a general-purpose language targeting systems, remote, CLI, servers, Web, embedded, real-time, scientific computing, AI, scripting, DSLs, and automation. Its compiler, backend, object format, linker, startup code, and minimal runtime are self-built and emit native binaries directly; official libraries are written in li.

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
| M5 | 0.6.0 | Optimizer; performance, compile-speed, and memory targets met (4-core/8GB M5 benchmark host) |
| M6 | 0.7.0 | Multi-architecture and all-target cross-compilation from one platform |
| M7 | 0.8.0 | Complete C standard library + POSIX compatibility layer (B3) |
| M8 | 0.9.0 | Standard library + FFI + official libraries for all domains; toolchain |
| M9 | 0.10.0 | Package management and ecosystem |
| M10 | 1.0.0 | Final acceptance |

Exit gates for each milestone are in [`spec/en/gates/README.md`](spec/en/gates/README.md).

The M3 IR interpreter/bytecode is a development-time internal semantic-smoke and testing tool only; it is not installed, is not linked into the delivered `li` binary, and is never an execution mode of any target. See the [M3 record](docs/en/m3.md).

## Documentation Map

| Document | Purpose |
|---|---|
| [`AGENTS.md`](AGENTS.md) | Binding working rules and document conventions |
| [`笔记.md`](笔记.md) | Live notes, decision log, and progress |
| [`docs/en/README.md`](docs/en/README.md) | Documentation index and milestone records (M0–M5; later records added as `mN.md`) |
| [`spec/en/README.md`](spec/en/README.md) | Master index of normative specifications (all M0 specifications; M4 additions registered there) |

Chinese editions live under `spec/zh-CN/` and `docs/zh-CN/` with the same relative paths as the English trees.

## Repository Layout

```
spec/        Normative specifications (language, bilingual, domains, targets, benchmarks, diagnostics, manifest, permissions, gates, glossary)
docs/zh-CN/  Non-normative documentation and milestone records; docs/en/ mirrors it in English
src/ include/  Compiler body (C11/C17, from M1)
libs/        Official libraries (written in li, from M8; layout libs/<category>/<subcategory>/<package>/li.toml + src/)
tools/       li-lsp, li-dap, li-fmt, li-lint, li-doc (from M8)
tests/       Tests; benchmarks/ benchmarks; scripts/ repository scripts
```

## Building and Verification

The compiler body is C11/C17. The host build uses **Clang + CMake** (ClangCL on Windows):

```sh
./scripts/build.sh
```

This configures with Clang, builds `li` and the test executables, and runs CTest. Additional test entry points:

| Command | Coverage |
|---|---|
| `./tests/run_tests.sh` | End-to-end tests |
| `./tests/run_native_smoke.sh` | Native smoke tests |
| `./tests/run_smoke.sh` | All-domain L0 semantic smoke tests |
| `./tests/run_diagnostics.sh` | Negative diagnostic tests |

At M3, the development-time IR interpreter `li_interp` is an internal smoke/testing tool only: it is not installed, is not linked into the delivered `li` binary, and is never an execution mode of any target. At M4, `li build` emits static x86_64 Linux ELF executables directly through the self-built backend, the `LIOBJ1` object format, linker, startup code, and minimal runtime, without invoking a system C toolchain. The repository is not yet a complete compiler.

## One-click User-Local Installation

Installers download a GitHub Release archive, verify its SHA-256 checksum, and install only under the user's home directory (no sudo, no global installation). A specific version can be selected with `--version` (Linux) or `-Version` (Windows):

```sh
# Linux (default: latest)
curl -fsSL https://raw.githubusercontent.com/liawag/li/main/install.sh | sh
# Pin a version: semantic version 0.2.0 (tag v0.2.0)
curl -fsSL https://raw.githubusercontent.com/liawag/li/main/install.sh | sh -s -- --version 0.2.0
```

```powershell
# Windows PowerShell (default: latest)
irm https://raw.githubusercontent.com/liawag/li/main/install.ps1 -OutFile install.ps1
.\install.ps1
# Pin a version
.\install.ps1 -Version 0.2.0
```

- Linux/macOS install under `~/.li/versions/<tag>` with launcher `~/.li/bin/li`, and append only a PATH line to the user's shell profile in `$HOME`.
- Windows installs under `%USERPROFILE%\.li\versions\<tag>` with launcher `%USERPROFILE%\.li\bin\li.exe`, and adds only the user-level PATH entry.

Supported binaries (20 host targets):

| Platform | Targets |
|---|---|
| Linux | x86_64, aarch64, armv7, armel, i686, riscv64, ppc64le, ppc64, ppc, s390x, loongarch64, sparc64 |
| Windows | x86_64, i686 |
| Android | arm64-v8a, armeabi-v7a, x86_64, x86 |
| macOS | x86_64, arm64 |

Release archives are fully dynamic and contain only the binary plus bundled shared libraries (`bin/li` + `lib/libc.so.6` on Linux, `bin/li.exe` on Windows); the binary's `RUNPATH` (`$ORIGIN/../lib`) resolves the bundled libraries automatically. Installer scripts live in the repository and are not attached as Release assets.

## CI and Release

- `.github/workflows/ci.yml` runs fast native tests on an `ubuntu-26.04` runner: Clang + CMake build, CTest, and installer checks.
- `.github/workflows/release.yml` handles building and publishing. On a `v*` semantic version tag (such as `v0.5.0`) or a manual `workflow_dispatch` with `release_tag`, it builds and tests Linux x86_64 natively, builds 11 more Linux targets, both Windows targets, and the 4 Android targets (NDK) in parallel groups with the Clang + CMake toolchain files, builds the 2 macOS targets on `macos-15-intel`/`macos-latest`, generates `SHA256SUMS`, uploads all 20 archives as workflow artifacts, and publishes them as a GitHub Release with auto-generated notes configured by `.github/release.yml`.

Release binaries are host builds of the `li` compiler itself. The M4 `li build` backend emits static x86_64 Linux ELF binaries; full cross-target code generation is a later milestone.

## License

- Compiler and core toolchain: Apache-2.0 (see [`LICENSE`](LICENSE)).
- Standard library: permissive (Apache-2.0 OR MIT, dual-licensed).

Package signing and supply-chain auditing are never paywalled.

## Contributing

Read `AGENTS.md` and `笔记.md` first. Every documentation change must update the paired Chinese and English files at the same relative path.
