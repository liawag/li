# li

English | [简体中文](README.zh-CN.md)

li is a self-built compiler and toolchain for a statically typed, bilingual programming language. It emits native executables directly without a virtual machine, and its lexer, parser, semantic checker, IR, optimizer, native backends, object format, static linker, runtime, and package tools are all implemented in this repository in C11.

Repository: [GitHub](https://github.com/liawag/li) · Mirrors: [Gitea](https://gitea.com/liawag/li) · [Codeberg](https://codeberg.org/liawag/li)

Website: <https://liawag.github.io/li/>

Documentation: [docs/README.md](docs/README.md) · Website source: [website/](website/)

## Status

Current release: **1.6.3**.

> **Implementation boundary.** The compiler implements a subset of the language specification. The current compiler supports `i32`/`bool`/`()`/`f32`/`f64` with floating-point arithmetic, comparisons, parameters, and returns on x86_64 Linux; functions, `let`/`if`/`while`/`return`, modules, FFI declarations, structs (including nested structs with scalar leaves; local variables, literals, field reads/writes), and fixed-size scalar arrays with local literals and dynamic-index reads/writes. Struct parameters/returns, strings, and generics are specified but not implemented. See the [implementation boundary](docs/architecture/README.md#6-current-implementation-boundary) for the exact scope.

The repository contains the compiler and CLI (`li`), standalone tools (`li-fmt`, `li-lint`, `li-doc`, `li-lsp`, `li-dap`), native backends for x86_64, aarch64, riscv64, armv7, and thumbv7em, the LIOBJ1 object format and static linker, a C/POSIX compatibility runtime, a capability sandbox, manifest/lockfile/package management, and the official library tree under `libs/`.

## Install

### Install from a release

Installers download a GitHub Release archive, verify its SHA-256 checksum, and install under your home directory without sudo. `--version` selects a release tag or semantic version on Linux (`-Version` on Windows):

```sh
curl -fsSL https://raw.githubusercontent.com/liawag/li/main/install.sh | sh
```

```powershell
irm https://raw.githubusercontent.com/liawag/li/main/install.ps1 -OutFile install.ps1
.\install.ps1
```

Linux and macOS install under `~/.li/versions/<tag>` with launcher `~/.li/bin/li`; Windows installs under `%USERPROFILE%\.li\versions\<tag>`.

### Build from source

The compiler body is C11 and uses Clang + CMake as the primary build (GCC is also supported on Linux). The build needs Clang or GCC, CMake 3.20 or newer, Python 3, and a POSIX shell.

```sh
git clone https://github.com/liawag/li.git
cd li
./scripts/build.sh
./build/li --version
```

`scripts/build.sh` configures, builds, and runs the CTest suite. For an explicit build:

```sh
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Quick start

Create a source file, build a native executable, and run it:

```sh
cat > hello.li <<'EOF'
@entry(main)
pub fn main() -> i32 {
    return 42;
}
EOF
li build hello.li -o hello
./hello
echo $?
```

The same program with Chinese keywords:

```li
@entry(main)
公开 函 主() -> i32 {
    返回 42;
}
```

The program exits with status `42`. Keywords have English and Chinese spellings that map to the same token kind; see the [language guide](docs/guide/README.md) for the full Chinese keyword table and examples. `li check hello.li` runs the front end and semantic checks without producing a binary. See the [development guide](docs/development/README.md) and [language specification](docs/specification/language/README.md) for the supported surface.

## Repository layout

| Path | Contents |
|---|---|
| `src/`, `include/` | C11 compiler, tools, linker, runtime, and CLI |
| `tests/` | C unit tests, end-to-end suites, diagnostics, FFI, package and benchmark tests |
| `libs/` | Official package tree with bilingual documentation and package tests |
| `benchmarks/` | Benchmark sources, runners, and archived measurement records |
| `docs/` | Bilingual specification, architecture, development, benchmark, ADR, and glossary documents |
| `website/` | Next.js documentation website with English and Chinese routes |
| `scripts/` | Documentation checks, build helpers, and package generators |

## Documentation

| Document | Content |
|---|---|
| [Docs overview](docs/README.md) | Documentation tree map and reading order |
| [Architecture](docs/architecture/README.md) | Compiler pipeline, module map, ABI references, implementation boundary |
| [Language specification](docs/specification/language/README.md) | Lexical, grammar, type, memory, concurrency, error, FFI, and module specifications |
| [Development guide](docs/development/README.md) | Build, test, debug, CI, release, and gate procedures |
| [Benchmarks](docs/benchmarks/README.md) | Benchmark environment, measurement methods, and thresholds |
| [Website](https://liawag.github.io/li/) | Online documentation site: default English, Chinese routes, light and dark themes |
| [Website source](website/README.md) | Next.js site source and build instructions |

All repository documentation is maintained as paired English and Simplified Chinese files. The website renders both languages from the same sources.

## Community and support

- Report bugs and request features through GitHub Issues using the repository templates; see [SUPPORT.md](SUPPORT.md) for what to include.
- Report security vulnerabilities privately through GitHub Security Advisories; see [SECURITY.md](SECURITY.md).
- Read the [changelog](CHANGELOG.md) for release history and breaking changes.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for the contribution workflow, bilingual documentation rules, and the checks required before a pull request. Documentation changes must update paired English and Chinese files in the same commit.

## License

Apache-2.0, see [`LICENSE`](LICENSE). Official libraries under `libs/` are licensed under Apache-2.0 as well.
