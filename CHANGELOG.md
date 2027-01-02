# Changelog

All notable changes to li are documented in this file. Versions follow semantic versioning (`MAJOR.MINOR.PATCH`); breaking changes are listed under the release that introduces them.

## [Unreleased]

## [1.6.3] - 2027-01-02

### Changed

- The EBNF grammar blocks in `docs/specification/language/02-grammar.en.md` and `02-grammar.zh-CN.md` now list both spellings for every keyword terminal, such as `("pub" | "公开")` and `("fn" | "函")`, and both documents explain the bilingual terminal notation.

## [1.6.2] - 2027-01-02

### Added

- Chinese-keyword counterparts for the quickstart, control-flow, function, struct, and array examples throughout `docs/guide/README.md` and `docs/guide/README.zh-CN.md`, so Chinese syntax is shown beside every English example instead of only in a separate appendix.

## [1.6.1] - 2027-01-02

### Added

- Complete Chinese-keyword syntax documentation in `docs/guide/README.md` and `docs/guide/README.zh-CN.md`: full Chinese/English keyword table, a complete Chinese-keyword program covering structs, arrays, loops, recursion, and floats, and mixed-spelling rules. Added Chinese-keyword quickstart examples to `README.md` and `README.zh-CN.md`.

## [1.6.0] - 2027-01-02

### Added

- Dynamic array indexing on x86_64 Linux: reads and writes with runtime integer indices lower to a branch cascade over the fixed array slots, and a coalescing bug in the x86_64 backend was fixed. Array parameters/returns, strings, and generics remain unimplemented.

## [1.5.0] - 2027-01-02

### Added

- Nested structs on x86_64 Linux: struct fields may be other structs with scalar leaves, nested struct literals are flattened recursively, and chained field reads such as `o.inner.a` work. Struct parameters/returns, dynamic array indexing, strings, and generics remain unimplemented.

## [1.4.1] - 2027-01-02

### Added

- Bilingual practical language guide (`docs/guide/README.md`, `docs/guide/README.zh-CN.md`) covering build/run commands, source items and keywords, types and literals, variables and control flow, functions, structs, fixed-size arrays, FFI declarations, diagnostics, and current limits. The guide is indexed in `docs/README.md` and published on the documentation website.

## [1.4.0] - 2027-01-02

### Added

- Fixed-size scalar arrays on x86_64 Linux: local array literals (`[1, 2, 3]`), constant-index reads (`a[0]`), and mutable constant-index assignments (`a[1] = ...`) for `i32`/`bool`/`f32`/`f64` elements. Arrays are flattened into consecutive slots by semantic analysis. Dynamic indexing, array parameters/returns, strings, and generics remain unimplemented.

## [1.3.0] - 2027-01-02

### Added

- Struct support on x86_64 Linux: `struct` declarations with scalar fields (`i32`/`bool`/`f32`/`f64`), struct literals in `let` initializers, field reads, and mutable field assignments. Struct locals are flattened into consecutive slots by semantic analysis and lowered to scalar loads/stores. Struct parameters/returns, nested structs, full arrays/strings, and generics remain unimplemented.

## [1.2.0] - 2027-01-02

### Added

- `f32` execution on x86_64 Linux and in the test-only interpreter: `f32` literals with suffix, locals, parameters, returns, arithmetic, unary negation, and IEEE comparisons using SSE single-precision instructions. Structs, full arrays/strings, and generics remain unimplemented and are still documented as the implementation boundary.

## [1.1.0] - 2027-01-02

### Added

- `f64` execution on x86_64 Linux and in the test-only interpreter: `f64` literals, locals, parameters, returns, arithmetic (`+`, `-`, `*`, `/`), unary negation, and IEEE comparisons (`==`, `!=`, `<`, `<=`, `>`, `>=`, including NaN behavior). The IR now carries 64-bit float constants, float instruction flags, and per-slot float metadata; float modules skip the integer-only inlining and optimization passes. `f32`, structs, full arrays/strings, and generics remain unimplemented and are still documented as the implementation boundary.

## [1.0.10] - 2027-01-02

### Added

- Website link (`https://liawag.github.io/li/`) in the header and documentation table of `README.md` and `README.zh-CN.md`.

## [1.0.9] - 2027-01-02

### Added

- Repository links for GitHub, Gitea (`https://gitea.com/liawag/li`), and Codeberg (`https://codeberg.org/liawag/li`) in `README.md`, `README.zh-CN.md`, and the website hero and footer.
- Expanded website homepage with a scale metrics grid (34,681 C11 lines, 0 VMs, 5 native backends, 4 output formats, 134 official packages, 20 domain categories, 134 error codes, 25 CTest suites), three additional advantage cards, four more comparison rows, and benchmark highlight cards.

## [1.0.8] - 2027-01-02

### Added

- Mirror workflow (`.github/workflows/mirror.yml`) that clones the GitHub repository as a mirror and pushes all branches and tags to Gitea (`gitea.com/liawag/li`) and Codeberg (`codeberg.org/liawag/li`) using the `MIRROR_SSH_KEY` secret.

## [1.0.7] - 2027-01-02

### Removed

- Removed the blue brand mark icon from the website header and footer and removed the site favicon, since the project has no logo yet.

## [1.0.6] - 2027-01-02

### Changed

- Removed the `Development` section from `README.md` and `README.zh-CN.md`; website and documentation-check instructions remain in the development guide and website README.

## [1.0.5] - 2027-01-02

### Added

- Homepage sections presenting li's design advantages, a capability comparison with C/Rust/Go, and the archived 2027-01-02 benchmark data: four runtime microbenchmarks with C `-O3` and Rust `--release` ratios, cold-compile and incremental-compile timings, and the benchmark suite v1 scope caveat.

## [1.0.4] - 2027-01-02

### Added

- GitHub Pages deployment workflow (`.github/workflows/pages.yml`) that builds the website with `NEXT_PUBLIC_BASE_PATH` set to the Pages base path and publishes `website/out/` to <https://liawag.github.io/li/>.
- Website `basePath` support for subpath hosting, including prefixed rendered documentation links and `pnpm verify` checks that reject internal links missing the configured base path.

## [1.0.3] - 2027-01-02

### Added

- Device migration handover document `HANDOVER.md` covering environment setup, SSH signing configuration, common build and gate commands, release steps, and known limitations.

### Removed

- Removed the `.githooks/pre-push` local signature verification hook; commit and tag signing requirements remain and are verified manually before pushing.

## [1.0.2] - 2027-01-02

### Added

- Official documentation website under `website/` built with Next.js static export: English default routes and `/zh/` Chinese routes rendered from the paired repository Markdown files, light and dark themes, grouped collapsible navigation, table of contents with scroll tracking, search dialog with `Ctrl+K`/`Cmd+K`, previous/next links, GitHub edit links, and code-block copy buttons.
- `website` CI job running `pnpm install --frozen-lockfile`, `pnpm build`, and `pnpm verify`; the export check validates page language attributes, theme bootstrap, internal links, paired language routes, and absence of raw Markdown links.
- Bilingual website documentation (`website/README.md`, `website/README.zh-CN.md`) and a Chinese changelog (`CHANGELOG.zh-CN.md`).
- Ownership entries for `/website/` and `/libs/` in `.github/CODEOWNERS`.

### Changed

- `README.md` and `README.zh-CN.md` rebuilt with the deepseek-harness-style structure: status, install, quick start, repository layout, documentation index, development, community, contributing, and license.
- All official libraries under `libs/` and the manifest specification, generator, and package tests now declare `Apache-2.0` only; the dual `Apache-2.0 OR MIT` option was removed so the compiler, toolchain, and official libraries share one license.
- Development documentation now describes the website build and verification commands and the `website` CI job.

## [1.0.1] - 2027-01-02

### Added

- Benchmark regression suite (`tests/run_benchmark_tests.py`) covering manifest checks, timer/report logic, cold/incremental JSON output, and a small runtime smoke run when Rust is available.
- Rust reference implementations for the four supplementary runtime microbenchmarks (`int_loop_sum`, `fib_rec`, `arith_mix`, `branch_heavy`) plus C `-O3 -march=native` comparison runs.
- Benchmark timing reports min/P50/P95/P99/mean with Tukey IQR outlier removal; the runtime runner records C, Rust, and li ratios and geometric means.
- Archived benchmark evidence for 2027-01-02 on a 4-CPU-affinity / ~8.2 GiB x86_64 host under `benchmarks/results/2027-01-02-x86_64/`.

### Changed

- Documentation rebuilt into a single `docs/` tree grouped as `specification/`, `architecture/`, `development/`, `benchmarks/`, `adr/`, and `glossary/`.
- Milestone progress records removed from the documentation; durable technical facts moved into the owning specification or architecture document.
- Removed repository-internal working-rules and handover notes from the tracked tree; contributor conventions live in `CONTRIBUTING.md` and the development documents.
- Cold-compile and incremental-compile thresholds are grounded in recorded measurements: 1M-line `li build --no-cache` P50 1.834 s / P95 1.901 s with 472,180 KB peak RSS; 60k-line incremental P50 86.91 ms / P95 88.90 ms with 7,499/7,501 functions reused. The four supplementary microbenchmarks meet the pairwise §4.1 numeric criteria (geometric mean 1.134× vs C `-O3`, 1.420× vs Rust); the formal runtime gate for benchmark suite v1 remains unevaluated because none of its ten kernels is implemented.
- Version policy now requires a SemVer bump for every release; this release increments PATCH to 1.0.1 because changes since 1.0.0 are backward-compatible documentation, benchmark, test, and CI updates with no compiler API or language behavior change.

### Fixed

- Benchmark documentation no longer conflates the four supplementary microbenchmarks with benchmark suite v1: suite v1 has ten kernels, none is implemented yet, and the formal suite runtime gate remains unevaluated.

## [1.0.0] - 2027-01-02

### Added

- Self-built compiler front end, type/borrow checks, IR, inliner, optimizer, and native backends for x86_64, aarch64, riscv64, armv7, and thumbv7em.
- LIOBJ1 object format and self-built static linker producing ELF64/ELF32, PE32+, and Mach-O outputs for declared targets.
- Runtime objects and a C standard library/POSIX compatibility object for the symbol list in the stdlib specification.
- CLI commands: `check`, `build`, `lex`, `ast`, `ir`, `ffi-desc`, `fmt`, `lint`, `doc`, `lsp`, `dap`, `bilingual-check`, `sandbox`, `manifest`, `lock`, `update`, `pkg`, `publish`, `install`, `keygen`, `site`, `audit`, and `targets`.
- Standalone tools `li-fmt`, `li-lint`, `li-doc`, `li-lsp`, and `li-dap`.
- Manifest and lockfile validation, Ed25519 signing, content-addressed package management, and audit statistics.
- Capability sandbox using seccomp-BPF on x86_64 Linux.
- Official package tree under `libs/` with bilingual documentation and package tests.
- Documentation gate (`scripts/check_docs.py`), bilingual checker, and documentation site generator/checker.
- CI and release workflows, `install.sh`, and `install.ps1`.

### Known Limitations

- The compiler implements a subset of the language specification; structs, floating-point execution, full arrays/strings, and generics are specified but not implemented. See [`docs/architecture/README.md`](docs/architecture/README.md#6-current-implementation-boundary).
- The full benchmark set and Rust baseline are not implemented; runtime and compile-speed thresholds are marked TBD.
- The capability sandbox is limited to x86_64 Linux; package index transport is local/content-addressed; crypto primitives have not undergone side-channel review.

### Breaking Changes

- Initial public release; no earlier public release exists.
