# Contributing to li

English | [简体中文](CONTRIBUTING.zh-CN.md)

## 1. Before You Start

Read [`docs/development/README.md`](docs/development/README.md) for the build and test commands, [`docs/architecture/README.md`](docs/architecture/README.md) for the module map, and [`AGENTS.md`](AGENTS.md) for comment and documentation conventions. For behavior changes, read the relevant specification under [`docs/specification/`](docs/specification/README.md).

## 2. Development Environment

- C11 compiler (Clang primary, GCC supported on Linux), CMake 3.20 or newer, optional Ninja.
- Python 3 for repository scripts and the Python test suites.
- POSIX shell for `scripts/build.sh` and `tests/*.sh` on Linux/macOS; PowerShell for `install.ps1` checks on Windows.
- No network access is required to build or run the local test suites.

## 3. Build and Test

```sh
./scripts/build.sh
```

Or explicitly:

```sh
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Before opening a pull request, run the checks relevant to your change:

```sh
ctest --test-dir build --output-on-failure
python3 scripts/check_docs.py
build/li bilingual-check --root .
build/li site --check
```

Changes to diagnostics, FFI, tooling, or packages should also run the dedicated suites listed in [`docs/development/README.md`](docs/development/README.md).

## 4. Code and Documentation Conventions

- Keep the compiler and tools free of external runtime dependencies and of any dependency on a host C compiler, assembler, linker, or virtual machine in the delivered generation path.
- Source comments in C, li, and scripts are written in Chinese and English.
- Tests assert stable error codes and structured fields, not localized message text.
- Documentation is plain Markdown without YAML metadata. Each document is paired in the same directory as `README.md` + `README.zh-CN.md` or `<name>.en.md` + `<name>.zh-CN.md`; do not use `README.en.md`.
- Both language editions change in the same commit with matching clause IDs, headings, links, commands, and numbers. Do not add progress narration or milestone logs to specification documents.
- Numeric claims must name the machine, command, sample, and statistic. Unmeasured thresholds are marked `TBD（缺少测量依据）`.
- Do not use marketing superlatives or vague quality labels; state observable behavior and evidence.

## 5. Commits and Pull Requests

- Write commit messages in the form `<area>: <summary> / <中文摘要>` or a single clear imperative sentence; keep each commit focused.
- Do not commit build artifacts, keys, local notes, or personal paths. Do not rewrite already-pushed history.
- Fill in `.github/PULL_REQUEST_TEMPLATE.md`: describe the change, list verification commands and results, and note unrun checks as unverified.
- A pull request that changes a specification or error code must update both language editions, the error-code registry when applicable, and `CHANGELOG.md`.
- No CLA or DCO sign-off is configured in this repository; contributors retain copyright to their changes under the repository license (Apache-2.0 for the compiler/toolchain; package manifests declare library licenses).

## 6. Reporting Problems

Use the issue templates for bugs and feature requests. Report security issues privately as described in [`SECURITY.md`](SECURITY.md). For usage questions see [`SUPPORT.md`](SUPPORT.md).
