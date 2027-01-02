# li

English | [简体中文](README.zh-CN.md)

li is a self-built compiler and toolchain for a statically typed, bilingual programming language. It emits native binaries directly without a virtual machine, and its lexer, parser, semantic checker, IR, optimizer, native backends, object format, linker, startup code, and core runtime live in this repository (`src/` and `include/`).

## Status

Current release: **1.0.1**.

The repository contains the compiler and CLI (`li`), standalone tools (`li-fmt`, `li-lint`, `li-doc`, `li-lsp`, `li-dap`), native backends for x86_64, aarch64, riscv64, armv7, and thumbv7em, the LIOBJ1 object format and static linker, a C/POSIX compatibility runtime object, a capability sandbox, manifest/lockfile/package management, bilingual documentation checks, and the official package tree under `libs/`.

Implemented scope is narrower than the full language specification. In particular, the current front end supports `i32`/`bool`/`()`, functions, `let`/`if`/`while`/`return`, modules, and FFI declarations; structs, floating-point execution, full arrays/strings, and generics are specified but not implemented in the compiler. The exact implementation boundary is documented in [`docs/architecture/README.md`](docs/architecture/README.md#6-current-implementation-boundary).

## Build and Test

The compiler body is C11 and uses Clang + CMake as the primary build (GCC is also supported on Linux):

```sh
./scripts/build.sh
```

Equivalent commands:

```sh
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Additional test entry points:

| Command | Coverage |
|---|---|
| `sh tests/run_tests.sh` | End-to-end native ELF cases and diagnostics |
| `sh tests/run_ffi_tests.sh` | FFI boundary, C compatibility runtime, C ABI vectors |
| `sh tests/run_native_smoke.sh` | Native smoke cases |
| `sh tests/run_smoke.sh` | Interpreter semantic smoke cases |
| `sh tests/run_diagnostics.sh` | Negative diagnostic fixtures |
| `LI_BIN=<build>/li python3 tests/run_tools_tests.py` | Formatter, linter, doc, LSP, DAP, sandbox, bilingual check, standalone tools |
| `LI_BIN=<build>/li python3 tests/run_pkg_tests.py` | Manifest, lockfile, signing, packages, audit, site |
| `python3 tests/run_cross_tests.py` | Cross-target object and executable format checks |
| `LI_BIN=<build>/li python3 tests/run_benchmark_tests.py` | Benchmark scripts: timer/report, cold/incremental benchmarks, runtime suite smoke |
| `python3 scripts/check_docs.py` | Pairing, links, headings, wording, error-code registration |
| `<build>/li bilingual-check --root .` | Repository bilingual checks |
| `<build>/li site --check` | Documentation site link/pairing check |

See [`docs/development/README.md`](docs/development/README.md) for details and debugging notes.

## Command-Line Entry Points

| Command | Purpose |
|---|---|
| `li check <file.li>` | Frontend and semantic check |
| `li build [options] <file.li> -o <out>` | Native backend, object generation, and linking |
| `li lex`, `li ast`, `li ir` | Compiler stage dumps |
| `li ffi-desc` | Emit FFI interface descriptions |
| `li fmt`, `li lint`, `li doc` | Formatting, static checks, documentation generation |
| `li lsp`, `li dap` | JSON-RPC language server and debug adapter |
| `li bilingual-check --root <dir>` | Bilingual consistency checks |
| `li sandbox run [--allow ...] -- <cmd>` | Capability sandbox with audit output |
| `li manifest check`, `li lock`, `li update` | Manifest and lockfile commands |
| `li pkg test|bench|pack|verify|build` | Package testing, packaging, verification, build provenance |
| `li keygen`, `li publish`, `li install` | Keys, publishing to an index, package installation |
| `li audit`, `li site`, `li targets` | Audit statistics, documentation site, target descriptions |

`li --version` prints `li 1.0.1`.

## Installation

Installers download a GitHub Release archive, verify its SHA-256 checksum, and install under the user's home directory without sudo. `--version` selects a release tag or semantic version (Linux; `-Version` on Windows):

```sh
curl -fsSL https://raw.githubusercontent.com/liawag/li/main/install.sh | sh
curl -fsSL https://raw.githubusercontent.com/liawag/li/main/install.sh | sh -s -- --version 1.0.1
```

```powershell
irm https://raw.githubusercontent.com/liawag/li/main/install.ps1 -OutFile install.ps1
.\install.ps1
.\install.ps1 -Version 1.0.1
```

Linux/macOS installs under `~/.li/versions/<tag>` with launcher `~/.li/bin/li`; Windows installs under `%USERPROFILE%\.li\versions\<tag>`. Release archives contain the compiler binary and bundled shared libraries needed to run it; programs produced by `li build` are emitted by the self-built toolchain without a host C toolchain.

## Documentation

| Document | Content |
|---|---|
| [`docs/README.md`](docs/README.md) | Documentation tree map and reading order |
| [`docs/specification/README.md`](docs/specification/README.md) | Language, library, linker, diagnostics, permissions, manifest, target, and domain specifications |
| [`docs/architecture/README.md`](docs/architecture/README.md) | Compiler pipeline, module map, ABI references, implementation boundary |
| [`docs/development/README.md`](docs/development/README.md) | Build, test, debug, CI, release, and gate procedures |
| [`docs/benchmarks/README.md`](docs/benchmarks/README.md) | Benchmark environment and measurement methods |
| [`docs/adr/README.md`](docs/adr/README.md) | Architecture decision records |
| [`docs/glossary/README.md`](docs/glossary/README.md) | Terminology and clause-ID conventions |
| [`ARCHITECTURE.md`](ARCHITECTURE.md) | Root architecture summary |
| [`CONTRIBUTING.md`](CONTRIBUTING.md) | Contribution workflow and checks |
| [`SECURITY.md`](SECURITY.md) | Vulnerability reporting and supported versions |
| [`SUPPORT.md`](SUPPORT.md) | Where to ask questions and report issues |
| [`CHANGELOG.md`](CHANGELOG.md) | Release history and breaking changes |

All documents are paired in English and Simplified Chinese in the same directory.

## CI and Release

- `.github/workflows/ci.yml` runs documentation checks, installer syntax checks, and the native Linux x86_64 Clang build with CTest.
- `.github/workflows/release.yml` builds and publishes the release archives for the supported host targets on a `v*` tag or manual dispatch, with `SHA256SUMS`.

## License

Compiler and core toolchain: Apache-2.0, see [`LICENSE`](LICENSE). Official libraries under `libs/` declare their own license in each package manifest.
