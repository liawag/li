# Changelog

All notable changes to li are documented in this file. Versions follow semantic versioning (`MAJOR.MINOR.PATCH`); breaking changes are listed under the release that introduces them.

## [Unreleased]

### Added

- Rust reference implementations for the four implemented runtime benchmarks (`int_loop_sum`, `fib_rec`, `arith_mix`, `branch_heavy`) plus C `-O3 -march=native` comparison runs.
- Benchmark timing reports min/P50/P95/P99/mean with Tukey IQR outlier removal; the runtime runner records C, Rust, and li ratios and geometric means.
- Archived benchmark evidence for 2027-01-02 on a 4-CPU-affinity / ~8.2 GiB x86_64 host under `benchmarks/results/2027-01-02-x86_64/`.

### Changed

- Documentation rebuilt into a single `docs/` tree grouped as `specification/`, `architecture/`, `development/`, `benchmarks/`, `adr/`, and `glossary/`.
- Milestone progress records removed from the documentation; durable technical facts moved into the owning specification or architecture document.
- Removed repository-internal working-rules and handover notes from the tracked tree; contributor conventions live in `CONTRIBUTING.md` and the development documents.
- Cold-compile and incremental-compile thresholds are grounded in recorded measurements: 1M-line `li build --no-cache` P50 1.834 s / P95 1.901 s with 472,180 KB peak RSS; 60k-line incremental P50 86.91 ms / P95 88.90 ms with 7,499/7,501 functions reused. The runtime gate criteria are evaluated on the four implemented kernels (geometric mean 1.134× vs C `-O3`, 1.420× vs Rust); the full runtime suite remains blocked by the six unimplemented kernels.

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
