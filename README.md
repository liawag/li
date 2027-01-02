# li

**Simplified Chinese edition: [README.zh-CN.md](README.zh-CN.md)** · English edition (this file)

> **Current status (1.0.0, M10)**: M0 (0.1.0) through M10 (1.0.0, tag `v1.0.0`) were delivered in gate order with recorded evidence. The repository currently contains: self-built lexer/parser/semantics/IR/optimizer and x86_64 native backend, the LIOBJ1 object format, linker, startup code, and minimal runtime; Tier 1/2 cross-targets; a C standard library/POSIX compatibility runtime (per the `LI-SPEC-STDLIB-001` list); 134 official packages across 20 top-level categories and 20 L3 representative packages; `li` subcommands plus standalone `li-fmt`/`li-lint`/`li-doc`/`li-lsp`/`li-dap`; `li bilingual-check`; a non-VM capability sandbox; manifest/lockfile/Ed25519 signing/content-addressed package management/publishing/offline installation/audit; and bilingual site generation/checking. Latest verification on this host: Clang Release CTest 24/24; `run_tools_tests.py` 27/27; `run_pkg_tests.py` 36/36; all 134 package tests pass; `li audit` 134 packages with 0 failures; 1M-line cold compile 1.893 s / 472,100KB peak RSS; incremental p95 90.30 ms; local 4-kernel li/C geometric mean 1.1015; 418 allocation-failure injection points with zero crashes. Scope deviations and unverified items (the complete 10-benchmark set of spec §4.2, the Rust baseline, a 4-core/8GB benchmark host, and the full language surface) are stated in [`docs/quality/m10.en.md`](docs/quality/m10.en.md) §5–§6; checks that did not run are not claimed to pass.
>
> Milestone records, acceptance evidence, and known limitations are indexed in [`docs/quality/README.md`](docs/quality/README.md).

## Overview

**li** (Chinese name "李", rarely used in practice) targets systems, remote, CLI, servers, Web, embedded, real-time, scientific computing, AI, scripting, DSLs, and automation. The project keeps its compiler, backend, object format, linker, startup code, and minimal runtime self-built and emits native binaries directly without a VM runtime; official packages are written in li.

## Specification Goals and Current Implementation Boundary

- **Goals defined by the specification**: ownership/borrow checking, optional memory modes, full bilingualism, cross-compilation to all Tiers, a complete C/POSIX compatibility layer, content-addressed package management, capability-based permissions with a non-VM sandbox, and an LSP/DAP toolchain.
- **Verified in 1.0.0**:
  - The frontend supports `i32`/`bool`/`()`, functions, `let`/`if`/`while`/`return`/modules, `extern`/`@export`/`@link_name`/`@link`/`@abort_on_unwind`, `@bilingual`, and bilingual doc comments; structs, floats, full arrays/strings, and generics are not supported and remain specification goals outside this release's promise.
  - x86_64 Linux ELF64 native backend with optimizer/inlining/cache/incremental compilation; aarch64/riscv64/armv7/thumbv7em Tier targets have backends and cross-compilation verification (see `docs/quality/m6.en.md`).
  - The C standard library/POSIX compatibility layer implements the symbols listed in `docs/stdlib/README.md`; other interfaces are not implemented.
  - The 134 official packages and 20 L3 packages are **minimal compilable interface packages** validating layout, bilingual, test, and audit contracts; they are not presented as complete domain algorithm libraries.
  - Sandboxing and package management currently target x86_64 Linux; the index is a local directory layout without remote transport; cryptography is self-built and passes standard vectors but has no side-channel audit.
- Full verified/unverified lists are in `docs/quality/m7.en.md`, `m8.en.md`, `m9.en.md`, and `m10.en.md` (Chinese: `.zh-CN.md`).

## Milestones

| Milestone | Version | Content | Record |
|---|---|---|---|
| M0 | 0.1.0 | Specification freeze: language, bilingual, domains, tiers, benchmarks, diagnostics, manifest/lockfile, permissions, gates | [`m0.md`](docs/quality/m0.en.md) |
| M1 | 0.2.0 | Self-built C foundation library; lexer/parser/AST; unified AST/IR entry | [`m1.md`](docs/quality/m1.en.md) |
| M2 | 0.3.0 | Type system, ownership/borrow checking, optional memory modes | [`m2.md`](docs/quality/m2.en.md) |
| M3 | 0.4.0 | Self-built IR + internal interpreter; semantic smoke tests across all domains | [`m3.md`](docs/quality/m3.en.md) |
| M4 | 0.5.0 | First native backend x86_64; object format, linker, startup code, minimal runtime | [`m4.md`](docs/quality/m4.en.md) |
| M5 | 0.6.0 | Optimizer, inlining, caching; compile speed/memory/incremental targets measured | [`m5.md`](docs/quality/m5.en.md) |
| M6 | 0.7.0 | Multi-architecture and all-target cross-compilation, `@cfg`, frozen target descriptions | [`m6.md`](docs/quality/m6.en.md) |
| M7 | 0.8.0 | C standard library/POSIX compatibility layer, FFI boundary, C ABI, and golden vectors | [`m7.md`](docs/quality/m7.en.md) |
| M8 | 0.9.0 | 134 official packages, toolchain (including standalone `li-*`), bilingual checks, capability sandbox | [`m8.md`](docs/quality/m8.en.md) |
| M9 | 0.10.0 | Strict manifests and lockfiles, crypto primitives, content-addressed package management, publishing/offline install, audit, documentation site | [`m9.md`](docs/quality/m9.en.md) |
| M10 | 1.0.0 | L3 coverage, performance/compile-speed/memory measurements, minimum device line, allocation-failure injection, security audit, full regression | [`m10.md`](docs/quality/m10.en.md) |

Exit gates for each milestone are in [`docs/gates/README.md`](docs/gates/README.md).

The M3 internal interpreter/bytecode is for semantic smoke tests and testing only: it is not installed, is not linked into the delivered `li` binary, and is never an execution mode of any target.

## Documentation Map

| Document | Purpose |
|---|---|
| [`AGENTS.md`](AGENTS.md) | Binding working rules and document conventions |
| `笔记.md` | Live notes, decision log, and verification records (local ignored file, not committed; not linked in the repository) |
| [`docs/quality/README.md`](docs/quality/README.md) | Milestone record index (M0–M10, non-normative) |
| [`docs/README.md`](docs/README.md) | Master index of normative specifications (language, bilingual, domains, targets, benchmarks, diagnostics, manifest, permissions, gates, glossary) |
| [`docs/quality/m10.en.md`](docs/quality/m10.en.md) | 1.0.0 overall acceptance evidence, limitations, and deviation statements |
| [`docs/manifest/README.md`](docs/manifest/README.md) | Manifest, lockfile, and package management formats |
| [`docs/permissions/README.md`](docs/permissions/README.md) | Permission model and capability sandbox |

All specifications and documents live in a single `docs/` tree: English files are `README.md` and `<name>.en.md`, Chinese files are `README.zh-CN.md` and `<name>.zh-CN.md`, paired in the same directory.

## Repository Layout

```
docs/         Single documentation tree: specification modules (language, manifest, diagnostics, …) and quality/ milestone records
docs/quality/ Non-normative milestone records (m0 … m10, paired in both languages)
src/          Compiler and toolchain implementation (C11/C17)
include/      Public headers
libs/         Official packages: libs/<category>/<subcategory>/<package>/ (li.toml, src/, tests/, docs/, li.lock, audit.json)
tests/        Unit/integration/end-to-end/tool/package/allocation-failure tests and fixtures
benchmarks/   Runtime and cold/incremental compile benchmark scripts and kernels
scripts/      Repository scripts (generators, doc checks, target generation; not part of delivered runtime)
```

## Building and Verification

The compiler body is C11/C17. The host build primarily uses **Clang + CMake** (ClangCL on Windows; GCC is also supported):

```sh
./scripts/build.sh
```

This configures with Clang, builds and runs CTest, producing `li` and `li-fmt`/`li-lint`/`li-doc`/`li-lsp`/`li-dap`. Additional test entry points:

| Command | Coverage |
|---|---|
| `ctest --test-dir <build> --output-on-failure` | All CTest: unit tests, `test_crypto`, `alloc_fail`, end-to-end, FFI, cross-target, diagnostics, tool suite, package suite |
| `LI_BIN=<build>/li python3 tests/run_tools_tests.py` | fmt/lint/doc/LSP/DAP/sandbox/bilingual-check/standalone tools |
| `LI_BIN=<build>/li python3 tests/run_pkg_tests.py` | Manifest/lockfile/signing/package build/publish/install/tamper rejection/site/audit/L3/134 packages |
| `sh tests/run_tests.sh` | End-to-end tests |
| `sh tests/run_ffi_tests.sh` | FFI boundary, C compatibility runtime, and C ABI conformance |
| `sh tests/run_native_smoke.sh` / `sh tests/run_smoke.sh` | Native and interpreter all-domain smoke tests |
| `sh tests/run_diagnostics.sh` | Negative diagnostics |
| `python3 scripts/check_docs.py` | Bilingual docs, metadata, links, headings, wording, diagnostic-code references |
| `<build>/li bilingual-check --root .` | Keywords, diagnostic registry, path pairing, CLI help, package aliases/doc comments, `unsafe` safety contracts |
| `<build>/li site --check` / `<build>/li site --out <dir>` | Bilingual site link check and generation |

M5 compile-speed/memory and new M10 measurement commands:

```sh
LI_BIN=<build>/li taskset -c 0-3 python3 benchmarks/cold_compile_bench.py 3
python3 benchmarks/incremental_compile_bench.py 20 60000 <build>/li
LI_BIN=<build>/li BENCH_BUILD_DIR=<dir> sh benchmarks/run_benchmarks.sh
```

## Command-Line Entry Points

| Command | Purpose |
|---|---|
| `li check <file.li>` | Frontend and semantic check |
| `li build [options] <file.li> -o <out>` | Native backend, optimization, object, and link generation |
| `li fmt` / `li lint` / `li doc` | Formatting, static checks, documentation generation |
| `li lsp` / `li dap` | JSON-RPC LSP and DAP debug adapter |
| `li bilingual-check --root <dir>` | Bilingual consistency machine checks |
| `li sandbox run [--allow ...] -- <cmd>` | Non-VM capability sandbox with audit |
| `li manifest check` / `li lock` / `li update` | Manifest and lockfile |
| `li pkg test\|bench\|pack\|verify\|build` | Package testing, benchmarks, archive, verification, build provenance |
| `li keygen` / `li publish` / `li install` | Keys, publish to index, offline/online installation |
| `li audit` / `li site` | Security statistics audit and bilingual documentation site |

`--version` outputs `li 1.0.0 (M10)`.

## One-click User-Local Installation

Installers download a GitHub Release archive, verify its SHA-256 checksum, and install only under the user's home directory (no sudo, no global installation). A specific version can be selected with `--version` (Linux) or `-Version` (Windows):

```sh
# Linux (default: latest)
curl -fsSL https://raw.githubusercontent.com/liawag/li/main/install.sh | sh
# Pin a version: semantic version 1.0.0 (tag v1.0.0)
curl -fsSL https://raw.githubusercontent.com/liawag/li/main/install.sh | sh -s -- --version 1.0.0
```

```powershell
# Windows PowerShell (default: latest)
irm https://raw.githubusercontent.com/liawag/li/main/install.ps1 -OutFile install.ps1
.\install.ps1
# Pin a version
.\install.ps1 -Version 1.0.0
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

Release archives are fully dynamic and contain the compiler binary plus bundled shared libraries (`bin/li` + `lib/libc.so.6` on Linux, `bin/li.exe` on Windows); the binary's `RUNPATH` (`$ORIGIN/../lib`) resolves bundled libraries automatically. Installer scripts live in the repository and are not attached as Release assets. The release workflow and installers target the compiler host binary; programs produced by `li build` are written directly by the self-built toolchain without a host C toolchain.

## CI and Release

- `.github/workflows/ci.yml` runs fast native tests on an `ubuntu-26.04` runner: Clang + CMake build, CTest, and installer checks.
- `.github/workflows/release.yml` handles building and publishing. On a `v*` semantic version tag (such as `v1.0.0`) or a manual `workflow_dispatch` with `release_tag`, it builds and tests Linux x86_64 and builds remaining Linux/Windows/Android targets in parallel toolchain groups plus macOS targets, generates `SHA256SUMS`, uploads 20 archives, and publishes a GitHub Release.

## License

- Compiler and core toolchain: Apache-2.0 (see [`LICENSE`](LICENSE)).
- Official libraries: permissive (Apache-2.0 OR MIT, dual-licensed).

Package signing and supply-chain auditing are never paywalled.

## Contributing

Read `AGENTS.md` and `笔记.md` first. Every documentation change must update the paired Chinese and English files at the same relative path, and must pass `python3 scripts/check_docs.py` and `li bilingual-check --root .` before committing.
