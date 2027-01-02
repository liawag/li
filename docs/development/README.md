# Development Guide

English | [简体中文](README.zh-CN.md)

## 1. Environment and Build

The compiler and tools are written in C11. The primary host build uses Clang and CMake; GCC is also supported on Linux.

| Requirement | Notes |
|---|---|
| C compiler | Clang or GCC with C11 support; Windows builds use ClangCL |
| CMake | 3.20 or newer |
| Ninja | Optional generator; the release workflow uses Ninja |
| Python 3 | Used by repository scripts and Python test suites |
| POSIX shell | Used by `scripts/build.sh` and `tests/*.sh` on Linux/macOS |
| PowerShell | Used by `install.ps1` checks on Windows |

```sh
./scripts/build.sh
```

`scripts/build.sh` configures with `CC` (default `clang`), build type `CMAKE_BUILD_TYPE` (default `RelWithDebInfo`), and build directory `BUILD_DIR` (default `build`), then builds and runs CTest. Equivalent explicit commands:

```sh
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Build outputs include `li`, the standalone tools `li-fmt`, `li-lint`, `li-doc`, `li-lsp`, `li-dap`, and the test-only interpreter `li_interp`.

## 2. Test Suites

| Command | Coverage |
|---|---|
| `ctest --test-dir <build> --output-on-failure` | C unit tests, crypto vectors, diagnostic and end-to-end suites, FFI, cross-target, tools, packages, allocation-failure injection |
| `sh tests/run_tests.sh` | Native ELF end-to-end cases and diagnostic negatives |
| `sh tests/run_ffi_tests.sh` | FFI boundary, C compatibility runtime, C ABI vectors |
| `sh tests/run_native_smoke.sh` | Native smoke cases |
| `sh tests/run_smoke.sh` | Interpreter semantic smoke cases |
| `sh tests/run_diagnostics.sh` | Negative diagnostic fixtures |
| `LI_BIN=<build>/li python3 tests/run_tools_tests.py` | `fmt`, `lint`, `doc`, LSP, DAP, sandbox, bilingual check, standalone tools |
| `LI_BIN=<build>/li python3 tests/run_pkg_tests.py` | Manifest, lockfile, signing, package build/publish/install, audit, site, official packages |
| `python3 tests/run_cross_tests.py` | Cross-target object/executable format checks |
| `LI_BIN=<build>/li python3 tests/run_benchmark_tests.py` | Benchmark scripts: timer/report logic, cold/incremental benchmarks, runtime suite smoke |

On non-Linux hosts some ELF execution cases are skipped by the test scripts; the release workflow runs the native Linux x86_64 suite.

## 3. Documentation Checks

```sh
python3 scripts/check_docs.py
<build>/li bilingual-check --root .
<build>/li site --check
```

`check_docs.py` checks document pairing, relative links, heading-depth parity, forbidden wording, and registered error codes. `bilingual-check` checks the repository document pairs, keyword tables, diagnostic registries, CLI help, and public API doc comments. Run all three before changing documentation.

Documentation website changes also require a build and export check:

```sh
cd website
pnpm install --frozen-lockfile
pnpm build
pnpm verify
pnpm typecheck
```

`pnpm build` statically exports the English and Chinese routes to `website/out/`; `pnpm verify` checks page language attributes, theme bootstrap, internal links, paired route coverage, and that no raw Markdown links remain. See [`website/README.md`](../../website/README.md).

## 4. Debugging

- Configure a debug build with assertions: `cmake -S . -B build/debug -DCMAKE_BUILD_TYPE=Debug`.
- Sanitizer builds are created by passing flags, for example `-DCMAKE_C_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"` with a GCC or Clang toolchain that provides the runtimes.
- Test-only tools: `li_interp` runs semantic smoke inputs; `li lex`, `li ast`, `li ir` dump compiler stages; `li check --tokens` prints the token stream.
- `li dap` and `li lsp` speak JSON-RPC over standard input/output; see the [language specification](../specification/language/README.md) and tool tests for message shapes.

## 5. CI and Release

- `.github/workflows/ci.yml` runs on pushes to `main` and pull requests: installer syntax checks, `scripts/check_docs.py`, a native Linux x86_64 Clang build, CTest, and a separate `website` job that installs with `pnpm` and runs `pnpm build` and `pnpm verify`.
- `.github/workflows/release.yml` runs on `v*` tags or manual dispatch with an existing tag: builds native Linux x86_64, cross-builds the remaining Linux, Windows, Android, and macOS host targets, generates `SHA256SUMS`, and publishes the GitHub Release.
- Versioning follows semantic versioning (`MAJOR.MINOR.PATCH`); tags are `v<version>`. Release gates and evidence rules are in [gates](gates.en.md).

## 6. Change Workflow

1. Create a branch and keep changes focused.
2. Update code, tests, and paired Chinese/English documentation in the same change when behavior or contracts change.
3. Run the relevant tests and all documentation checks.
4. Open a pull request using the repository template; describe verification commands and results.
5. For a release, verify the gates in [gates](gates.en.md), update `CHANGELOG.md`, tag `v<version>`, and let the release workflow publish archives.

## 7. Rules for Contributors

- Both languages are required in user-visible documentation and in source comments; see [CONTRIBUTING.md](../../CONTRIBUTING.md) §4 for comment and documentation conventions.
- Do not add dependencies on a system C compiler, assembler, linker, or VM to the delivered generation path.
- Tests must assert stable error codes and structured fields, not localized message wording.
- Unmeasured numbers are not presented as thresholds; mark them `TBD（缺少测量依据）` and state the missing measurement.
