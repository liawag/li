# Platform and Architecture Tier Matrix

English | [简体中文](README.zh-CN.md)

## 1. Purpose and Non-Goals


> Abstract: This specification defines li's target tiers (Tier 1–Tier 3), constraints on target triples (目标三元组) and target descriptions (目标描述), the architecture and feature matrix for each tier, and target feature and configuration consistency requirements.

- This specification applies to compiler backend (后端) and target-description maintainers, toolchain and release owners, platform porting and cross-compilation (交叉编译) maintainers, and acceptance and gate maintainers.
- Scope: tier definitions, the target matrix for each tier, tier acceptance requirements, target-description completeness, target feature and `@cfg` evaluation consistency, and tier adjustment and change control.
- Non-goals: This specification does not define the complete machine-readable target description format (defined by the target description specification; see the [Specification Index](../README.md)), the complete list of target feature names and semantics (governed by language specification [11](../language/11-conditional-compilation.en.md)), or numerical thresholds for performance and compile speed (see the [Benchmark Specification](../../benchmarks/README.md)).
- Reading guide: porters consult §3 and §7 first; release owners consult the target lists and verification requirements in §4–§6; gate maintainers consult §7–§8.

- **REQ-TARGET-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

- This document uses RFC 2119 wording: **MUST** (必须) is an absolute requirement, **MUST NOT** (不得) an absolute prohibition, **SHOULD** (应该) a recommendation that may be deviated from only with a recorded reason, and **MAY** (可以) an option. 
- Terminology follows the [Glossary](../../glossary/README.md), including target triple (目标三元组), endianness (端序), host platform (宿主平台), cross-compilation (交叉编译), and formal gate (正式门禁). The target description is defined in §3.4.

### 2.2 Related Specifications

| Specification | Relationship to this specification |
|---|---|
| [Glossary](../../glossary/README.md) | Authoritative definitions of target triple, endianness, host platform, and cross-compilation. |
| [Target configuration and conditional compilation](../language/11-conditional-compilation.en.md) | Target description fields, target feature naming, `@cfg` predicates, and cache-key requirements. |
| [Full-domain coverage matrix](../domains/README.md) | Domain entries and L3 coverage requirements for cross-Tier verification. |
| [Performance, compile-speed, and memory benchmarks](../../benchmarks/README.md) | Benchmark host basis and measurement foundation for formal gates. |
| [Quality and Release Gates](../../development/gates.en.md) | Gate requirements for target backends and Tier coverage. |
| [Specification index](../README.md) | Schedule and precedence of later specifications such as the target description format. |

## 3. Interface Contract


### 3.1 Tier Definitions (REQ-TARGET-10)

#### §3.1 Tier 1

- **Tier 1**: formal acceptance targets. They have self-built native backends, object formats, linkers, startup code, and minimal runtimes (最小运行时); one host can cross-compile all Tier 1 targets; every release runs the full test suite (build, run, diagnostics, ABI, and platform-layer tests) and records results.

#### §3.2 Tier 2

- **Tier 2**: supported targets. They have native-backend status and must compile and run minimal programs and basic tests; the full suite is run where possible, and any unrun item is marked "unverified". They may be promoted to Tier 1 in a later release.

#### §3.3 Tier 3

- **Tier 3**: community/experimental targets. Only the target description is guaranteed to exist and parse; partial backends or syntax/type checking only are allowed; they are never formal acceptance targets. Promotion requires a public RFC and a record in `CHANGELOG.md`.

#### §3.4 Target Identity and Target Description

- The target triple is the index key; the machine-readable target description contains architecture, bit width, endianness, ABI, OS family, pointer width, target features, default layout, and execution environment. The target description hash enters cache keys and provenance (see [11](../language/11-conditional-compilation.en.md)).

### 3.2 Tier 1 Targets (REQ-TARGET-11)

| Triple | Arch | OS/ABI | Endian | Pointer width | Default features | Verification platform |
|---|---|---|---|---|---|---|
| `x86_64-unknown-linux-gnu` | x86_64 | Linux / glibc | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128/256`, `unwind`, `alloc`, `std`, `os` | local 4-core/8GB + CI |
| `aarch64-unknown-linux-gnu` | aarch64 | Linux / glibc | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128`, `unwind`, `alloc`, `std`, `os` | local dev host (aarch64) + CI |
| `x86_64-pc-windows-msvc` | x86_64 | Windows / MSVC | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128/256`, `unwind`, `alloc`, `std`, `os` | CI (cross-compile + run) |
| `aarch64-apple-darwin` | aarch64 | macOS / Darwin | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128`, `unwind`, `alloc`, `std`, `os` | CI (cross-compile; run environment recorded per matrix) |

- Tier 1 targets must not rely on external assemblers, C compilers, or system linkers to generate deliverables; syscalls and platform services are wrapped by the self-built minimal runtime.
- The first native backend is x86_64 (at least `x86_64-unknown-linux-gnu`); all Tier 1 targets must have native backends and self-built linking. The current repository also provides a minimal self-built ELF backend for `aarch64-unknown-linux-gnu` (only `exit_group` and an integer/boolean subset).
- Tier 1 runs the full suite and records: target triple, target description hash, compiler version, test command, pass/fail counts, and machine configuration.

### 3.3 Tier 2 Targets (REQ-TARGET-12)

| Triple | Arch | OS/ABI | Endian | Pointer width | Default features | Notes |
|---|---|---|---|---|---|---|
| `riscv64gc-unknown-linux-gnu` | riscv64 | Linux / glibc | little | 64 | `threads`, `atomic.32/64`, `atomic.fence`, `float.f32/f64`, `unwind`, `alloc`, `std`, `os` | native backend + cross-compile |
| `riscv64gc-unknown-none-elf` | riscv64 | bare metal / ELF | little | 64 | `bare_metal`, `atomic.32/64`, `atomic.fence`, `float.f32/f64` | `panic=abort`, no `std`/`unwind` |
| `armv7-unknown-linux-gnueabihf` | armv7 | Linux / glibc | little | 32 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `unwind`, `alloc`, `std`, `os` | native backend + cross-compile |
| `thumbv7em-none-eabihf` | thumbv7em | bare metal / EABI | little | 32 | `bare_metal`, `atomic.8..32`, `atomic.fence`, `float.f32` | `panic=abort`, no `std`/`unwind` |
| `x86_64-unknown-freebsd` | x86_64 | FreeBSD | little | 64 | `threads`, `atomic.8..64`, `atomic.fence`, `float.f32/f64`, `simd.64/128/256`, `unwind`, `alloc`, `std`, `os` | native backend + cross-compile |

- Tier 2 targets at least pass: minimal executable run, basic integration/type/ownership test subset, and target-feature/`@cfg` tests; capabilities without the full suite are marked "unverified".
- Bare-metal targets mandate `panic=abort` and must not require `unwind` (`LI-TARGET-0003`).

### 3.4 Tier 3 Targets (Experimental/Community) (REQ-TARGET-13)

| Triple | Arch | OS/ABI | Notes |
|---|---|---|---|
| `loongarch64-unknown-linux-gnu` | loongarch64 | Linux / glibc | experimental; target description and basic codegen |
| `powerpc64le-unknown-linux-gnu` | powerpc64le | Linux / glibc | experimental |
| `s390x-unknown-linux-gnu` | s390x | Linux / glibc | experimental |
| `x86_64-unknown-netbsd` | x86_64 | NetBSD | experimental |
| `aarch64-unknown-linux-musl` | aarch64 | Linux / musl | experimental |

- Tier 3 targets only require a parseable target description and at least lexical/syntax/type checking; they must not be claimed as run-accepted. Promotion to Tier 2 requires test evidence recorded in `CHANGELOG.md` and an update to this table.

### 3.5 Target Features and Configuration Consistency (REQ-TARGET-14)

#### §7.1 Target Features and `@cfg`

- Target feature naming and semantics follow language specification [11](../language/11-conditional-compilation.en.md); the compiler **MUST NOT** substitute host features for target features; during cross-compilation every `@cfg` evaluation reads only the target description and explicit build configuration.

#### §7.2 Target Description Completeness

- Every target description must declare panic strategy, `unwind` availability, `alloc`/`std` availability, atomic widths, floating-point support, SIMD widths, and system capability flags; missing or contradictory descriptions are `LI-CFG-0004`.

#### §7.3 Change Control

- Changing a target description must update this matrix, tests, and `CHANGELOG.md` together; Tier changes follow the change-control rule in the gate specification.

#### §7.4 Benchmark Host Basis

- Formal performance and compile-speed gates run directly only on the 4-core/8GB benchmark host; local and CI results are regression records only.

## 4. Process


1. Classify targets under the Tier definitions in §3.
2. Maintain target descriptions (architecture, features, ABI, defaults).
3. Change tiers or descriptions per the change control in §7.3.
4. Record conformance evidence (matrix and benchmarks) per §8.

- **REQ-TARGET-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-TARGET-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

This document introduces no error codes of its own. The codes cited in §3 are all registered in the [error-code registry](../diagnostics/codes.en.md); the registry is authoritative for their meaning:

`LI-CFG-0004`, `LI-TARGET-0003`

## 6. Permissions


- **REQ-TARGET-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Error-code citations | Every cited code is registered | Run `python3 scripts/check_docs.py` | All error codes | Exact counts | Any unregistered code fails the gate |

Tier 2/3 targets are not measured on the acceptance host (TBD: matching hardware and cross-test records are missing; unblocked by building and running on CI or real targets).


## 8. Compatibility and Versions

- This document is fixed at specification version 1.0.0 (status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-TARGET-80**: Version changes **MUST** record evidence per the [gate specification](../../development/gates.en.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-TARGET-02 | Explicit test item | Tier 1 targets build and test on the 4-core/8GB host; unmeasured Tier 2/3 items are explicitly recorded | All cases pass with no unexpected failure |
| AC-TARGET-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Verification focus

| Topic | Failure condition | Normative basis |
|---|---|---|
| Cross-compilation configuration | `@cfg` reads host features instead of the target description or explicit build configuration | §7.1 |
| Target description | Required field missing or contradictory (`LI-CFG-0004`) | §7.2, §3.4 |
| Bare-metal target | `panic=abort` mandated while `unwind` is still required (`LI-TARGET-0003`) | §5 |
| Tier 1 deliverables | Reliance on an external assembler, C compiler, or system linker | §4 |
| Verification record | An item whose full suite did not run is not marked "unverified" or is claimed as passed | §4–§6 |
| Tier 3 promotion | No test evidence recorded in `CHANGELOG.md` or table not updated | §3.3, §6 |

