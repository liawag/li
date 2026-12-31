---
title: Platform and Architecture Tier Matrix
document_id: LI-SPEC-TARGETS-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# Platform and Architecture Tier Matrix

## 1. Tier Definitions

- **Tier 1**: formal acceptance targets. They have self-built native backends, object formats, linkers, startup code, and minimal runtimes; one host can cross-compile all Tier 1 targets; every release runs the full test suite (build, run, diagnostics, ABI, and platform-layer tests) and records results.
- **Tier 2**: supported targets. They have native-backend status and must compile and run minimal programs and basic tests; the full suite is run where possible, and any unrun item is marked "unverified". They may be promoted to Tier 1 in a later release.
- **Tier 3**: community/experimental targets. Only the target description is guaranteed to exist and parse; partial backends or syntax/type checking only are allowed; they are never formal acceptance targets. Promotion requires a public RFC and a record in `笔记.md`.
- The target triple is the index key; the machine-readable target description contains architecture, bit width, endianness, ABI, OS family, pointer width, target features, default layout, and execution environment. The target description hash enters cache keys and provenance (see 11).

## 2. Tier 1 Targets

| Triple | Arch | OS/ABI | Endian | Pointer width | Default features | Verification platform |
|---|---|---|---|---|---|---|
| `x86_64-unknown-linux-gnu` | x86_64 | Linux / glibc | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128/256`, `unwind`, `alloc`, `std`, `os` | local 4-core/8GB + CI |
| `aarch64-unknown-linux-gnu` | aarch64 | Linux / glibc | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128`, `unwind`, `alloc`, `std`, `os` | local dev host (aarch64) + CI |
| `x86_64-pc-windows-msvc` | x86_64 | Windows / MSVC | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128/256`, `unwind`, `alloc`, `std`, `os` | CI (cross-compile + run) |
| `aarch64-apple-darwin` | aarch64 | macOS / Darwin | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128`, `unwind`, `alloc`, `std`, `os` | CI (cross-compile; run environment recorded per matrix) |

- Tier 1 targets must not rely on external assemblers, C compilers, or system linkers to generate deliverables; syscalls and platform services are wrapped by the self-built minimal runtime.
- The first native backend at M4 is x86_64 (at least `x86_64-unknown-linux-gnu`); M6 must complete native backends and self-built linking for all Tier 1 targets. The current repository's M1 pilot provides a minimal self-built ELF backend for `aarch64-unknown-linux-gnu` (only `exit_group` and an integer/boolean subset).
- Tier 1 runs the full suite and records: target triple, target description hash, compiler version, test command, pass/fail counts, and machine configuration.

## 3. Tier 2 Targets

| Triple | Arch | OS/ABI | Endian | Pointer width | Default features | Notes |
|---|---|---|---|---|---|---|
| `riscv64gc-unknown-linux-gnu` | riscv64 | Linux / glibc | little | 64 | `threads`, `atomic.32/64`, `atomic.fence`, `float.f32/f64`, `unwind`, `alloc`, `std`, `os` | native backend + cross-compile |
| `riscv64gc-unknown-none-elf` | riscv64 | bare metal / ELF | little | 64 | `bare_metal`, `atomic.32/64`, `atomic.fence`, `float.f32/f64` | `panic=abort`, no `std`/`unwind` |
| `armv7-unknown-linux-gnueabihf` | armv7 | Linux / glibc | little | 32 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `unwind`, `alloc`, `std`, `os` | native backend + cross-compile |
| `thumbv7em-none-eabihf` | thumbv7em | bare metal / EABI | little | 32 | `bare_metal`, `atomic.8..32`, `atomic.fence`, `float.f32` | `panic=abort`, no `std`/`unwind` |
| `x86_64-unknown-freebsd` | x86_64 | FreeBSD | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128/256`, `unwind`, `alloc`, `std`, `os` | native backend + cross-compile |

- Tier 2 targets at least pass: minimal executable run, basic integration/type/ownership test subset, and target-feature/`@cfg` tests; capabilities without the full suite are marked "unverified".
- Bare-metal targets mandate `panic=abort` and must not require `unwind` (`LI-TARGET-0003`).

## 4. Tier 3 Targets (Experimental/Community)

| Triple | Arch | OS/ABI | Notes |
|---|---|---|---|
| `loongarch64-unknown-linux-gnu` | loongarch64 | Linux / glibc | experimental; target description and basic codegen |
| `powerpc64le-unknown-linux-gnu` | powerpc64le | Linux / glibc | experimental |
| `s390x-unknown-linux-gnu` | s390x | Linux / glibc | experimental |
| `x86_64-unknown-netbsd` | x86_64 | NetBSD | experimental |
| `aarch64-unknown-linux-musl` | aarch64 | Linux / musl | experimental |

- Tier 3 targets only require a parseable target description and at least lexical/syntax/type checking; they must not be claimed as run-accepted. Promotion to Tier 2 requires test evidence recorded in `笔记.md` and an update to this table.

## 5. Target Features and Configuration Consistency

- Target feature naming and semantics follow language specification 11; the compiler **MUST NOT** substitute host features for target features; during cross-compilation every `@cfg` evaluation reads only the target description and explicit build configuration.
- Every target description must declare panic strategy, `unwind` availability, `alloc`/`std` availability, atomic widths, floating-point support, SIMD widths, and system capability flags; missing or contradictory descriptions are `LI-CFG-0004`.
- Changing a target description must update this matrix, tests, and `笔记.md` together; Tier changes follow R8.
- Benchmark basis: formal performance and compile-speed gates run directly only on the ≥16-core/32GB/NVMe high-spec benchmark host; local and CI results are regression records only.
