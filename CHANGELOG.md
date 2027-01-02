# Changelog

All notable changes to li are documented in this file. Versions follow semantic versioning (`MAJOR.MINOR.PATCH`); breaking changes are listed under the release that introduces them.

## [Unreleased]

### Changed

- Documentation rebuilt into a single `docs/` tree grouped as `specification/`, `architecture/`, `development/`, `benchmarks/`, `adr/`, and `glossary/`.
- Milestone progress records removed from the documentation; durable technical facts moved into the owning specification or architecture document.
- Unmeasured performance thresholds marked `TBD（缺少测量依据）` in the benchmark and gate specifications.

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
