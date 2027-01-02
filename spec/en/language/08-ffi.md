---
title: FFI, ABI, and System Boundaries
document_id: LI-SPEC-LANG-080
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# 08 FFI, ABI, and System Boundaries

## Summary and Scope

This document (`LI-SPEC-LANG-080`) is a normative specification of li language 0.1.0. It defines the boundary for interacting with external languages and system ABIs: ABI names; symbols and link names; layout and FFI-safe types; calling conventions and boundary semantics; external interface descriptions (外部接口描述) and binding generation; inline assembly; dynamic linking; and auditing and cross-target C ABI conformance testing. It is frozen at M0; linker details are frozen by the M4 linker specification.

### Scope

- Explicit declaration forms for cross-language boundaries and documentation requirements for unsafe contracts.
- Calling conventions, symbol rules, type layouts, and variadic rules of the C ABI and target platform system ABIs.
- Minimum information set of external interface descriptions, lockfile and build provenance (构建来源证明) integration, and binding-generator constraints.
- `unsafe` constraints of inline assembly, dynamic-linking capability authorization, and behavior on runtime symbol-resolution failure.

### Non-Goals

- No commitment to compiling or calling C++ sources directly; C++ bindings must go through a stable `extern "C"` interface or explicit binding generation.
- This document does not define all target ABI register and stack rules; those rules are defined jointly by the target description and the corresponding C ABI standard.
- No implicit FFI calls, automatic C++ name lookup, or implicit exception unwinding across the boundary.
- The binding generator's concrete command-line interface, output file formats, or internal implementation are not specified.

### Normative Language and Clause Classification

This document follows the RFC 2119 terms of `AGENTS.md` R9: **MUST**, **MUST NOT**, **SHOULD**, **MAY**. Sections 1–9 are normative clauses; paragraphs marked "Note (non-normative)", code examples, and the summaries, verification guidance, and links in sections 10–13 introduce no new requirements.

### Audience and Reading Guide

- Compiler frontend and type-system implementers: read §§4–5 and [04-memory.md](04-memory.md), [06-errors.md](06-errors.md).
- Backend, linker, and target-description maintainers: read §§2–5 and §8, plus the [linker specification](../linker/README.md) and [Tier matrix](../targets/README.md).
- Binding-generator and cross-language library authors: read §§1, 4, 6, 9.
- Audit and security reviewers: read §§4, 5, 7, 9 and the [permission model](../permissions/README.md).

### Terminology

| Term | 中文 | Meaning |
|---|---|---|
| foreign function interface | 外部函数接口 (FFI) | The explicit boundary through which li calls, or is called by, external languages or system ABIs. |
| application binary interface | 应用二进制接口 (ABI) | The set of calling-convention, argument-passing, symbol, and layout rules. |
| external interface description | 外部接口描述 | The machine-readable contract recording an FFI surface. |
| layout description | 布局描述 | The machine-readable description of sizes, alignment, field offsets, and endianness. |
| symbol mangling | 符号修饰 | The rules mapping language items to linker-visible symbol names. |
| endianness | 端序 | The byte ordering of multi-byte values. |
| unwinding | 展开 | The mechanism by which panics or local exceptions propagate along the call stack and run destructors. |
| capability | 能力 | The explicit authorization unit for files, network, processes, environment variables, or system calls. |

## 1. Scope

- li commits to interoperability only with the **C ABI** (including platform system ABIs derived from it) and other ABIs explicitly enabled by extensions; it does not commit to compiling or calling C++ sources directly. C++ bindings must go through a stable `extern "C"` interface or explicit binding generation.
- Every cross-language boundary is **explicit**: `extern` blocks, `@export`, `@link_name`, `@link`, and external interface descriptions; the language provides no implicit FFI calls or automatic C++ name lookup.
- FFI declarations and calls lie on the `unsafe` boundary, and their safety contracts **MUST** be documented in the binding or function documentation (see [04-memory.md](04-memory.md) §4).

> **Note (non-normative)**: The caller's compliance with the safety contract is the precondition for constructing safe values; the FFI boundary itself does not automatically turn external behavior into safe-region guarantees.

## 2. ABI Names

| ABI name | Meaning | Availability |
|---|---|---|
| `"li"` | li internal calling convention; default; not stable across compiler versions | All targets |
| `"C"` | Platform C ABI (System V AMD64, AAPCS64, Windows x64, etc. per target) | All targets |
| `"system"` | Platform default system calling convention; equivalent to `"C"` on most targets | All targets |
| `"cdecl"`, `"stdcall"`, `"fastcall"`, `"vectorcall"` | x86 32-bit calling-convention extensions | 32-bit x86 targets only |
| `"win64"`, `"sysv64"` | Explicitly select the x86-64 calling convention | x86-64 targets only |

- An ABI name or calling convention not in the target's supported list is `LI-FFI-0001`; ABI names are case-sensitive.
- Per-target ABI details (argument classification, registers, stack alignment, variadics, struct returns) are defined jointly by the target description and the C ABI standard and are verified by the target's conformance tests.

> **Note (non-normative)**: `"li"` is only for internal calls within the same compiler-version process and is not a stable external-interface ABI; cross-language boundaries should use `"C"`, `"system"`, or an explicit convention matching the target.

## 3. Symbols and Link Names

- Internal symbols (under `"li"` ABI, generic instances, trait impls, etc.) use **versioned stable symbol mangling**: `_LI` prefix + version + package source ID hash + item path + canonical generic argument encoding; the same instance yields the same symbol in every compilation unit and incremental cache (see [07-generics-traits-macros.md](07-generics-traits-macros.md) §1). The concrete encoding is frozen in M1 with a version number.
- External symbols follow the target platform's C symbol rules (usually underscore or bare name); names **MUST** be ASCII identifiers or explicitly specified with `@link_name("...")`.
- Exporting a li function to external callers: `@export(abi = "C", name = "foo")`; the export name **MUST** be a stable ASCII symbol name and enters the interface description and lockfile. Without `name`, the function identifier is used and **MUST** then be ASCII.
- Importing external symbols: `extern "C" { fn foo(...) -> T; }` has the same link name as `foo` by default; `@link_name("bar")` overrides it.
- Library declaration: `@link(kind = "static" | "dynamic", name = "...")` applies to `extern` blocks; blocks without `@link` resolve against the system default library set (system ABIs only). Link order and duplicate-symbol rules are frozen in the linker specification (M4) but **MUST** be deterministic.
- Internal and external symbols **MUST NOT** collide; `@link_name` and `@export` names **MUST** be unique within a package (`LI-FFI-0002`).

```li
extern "C" {
    @link_name("abs")
    fn c_abs(x: i32) -> i32;
}

@export(abi = "C", name = "add_i32")
fn add_i32(a: i32, b: i32) -> i32 { a + b }
```

The example only illustrates import and export declaration forms; actual attribute syntax follows [02-grammar.md](02-grammar.md) §8, and function signatures must satisfy the FFI type rules of §4.

## 4. Layout and FFI-Safe Types

- Explicit layout: `@repr(C)` lays fields out per platform C rules; `@repr(li-stable)` uses li's specified canonical layout (declaration order, explicit alignment, fixed endianness, discriminant layout, versioned); `@repr(packed)`/`@repr(packed(N))` pack to 1/N-byte alignment; `@repr(transparent)` has exactly one non-zero-sized field and has the same layout and ABI as that field; `@repr(integer)`/`@repr(u8)` etc. select enum discriminant types.
- **FFI-safe types** (usable in `extern` interface types):
  - Fixed-width integers `i8`–`i128`, `u8`–`u128`, `isize`, `usize`, `f32`, `f64`; `bool` (C `_Bool` compatible, 0/1); raw pointers `*const T`/`*mut T`; `fn` pointers (with ABI);
  - `@repr(C)`, `@repr(li-stable)`, and `@repr(transparent)` `struct`/`enum`/`union` whose fields are all FFI-safe;
  - Fixed-size arrays `[T; N]`; `()` (as no return value).
- **FFI-unsafe types** (used directly in an external interface or passed by value across the boundary is `LI-FFI-0003`): `f16`/`f128` (unless the target declares software or hardware ABI support), `char` (a Unicode scalar, not a C character type), `str`/`String`, `dyn Trait`, `impl Trait`, `!`, unsized types, `&T`/`&mut T` (must be raw pointers in external interfaces or converted by the binding generator), types with destructors, composite types without `repr(C)`/`repr(li-stable)`, and unions by value (except under an explicit ABI).
- Variadic `...` is allowed only in `extern` declarations and only for targets whose ABI supports it; calls must obey C default argument promotions (li provides no implicit promotions, so bindings must pass explicitly promoted types; `LI-FFI-0004`).
- Unsized structs **MUST NOT** be used in FFI (`LI-FFI-0005`).
- Layout computation **MUST** reject size or alignment overflow (`LI-FFI-0006`); the relationship of `@repr(C)` `bool`/enum representations to C is declared in the target description.
- References to `@repr(packed)` fields **MUST NOT** create unaligned references (`LI-FFI-0007`); packed fields must be accessed by value copy or `unsafe` pointer reads.

| Layout attribute | Layout rule |
|---|---|
| `@repr(C)` | Fields laid out per platform C rules |
| `@repr(li-stable)` | li canonical layout: declaration order, explicit alignment, fixed endianness, discriminant layout, versioned |
| `@repr(packed)` / `@repr(packed(N))` | Packed to 1-byte or N-byte alignment |
| `@repr(transparent)` | Exactly one non-zero-sized field; layout and ABI equal that field |
| `@repr(integer)` / `@repr(u8)`, etc. | Selects the enum discriminant type |

> **Note (non-normative)**: The FFI-safe type list gives a necessary type-level condition for crossing the boundary, not a replacement for the function's own safety contract; for example, a raw pointer is FFI-safe, but dereferencing it must still satisfy the `unsafe` contract.

## 5. Calling Conventions and Boundary Semantics

- `extern "ABI" fn(...) -> T` is an import declaration; `@export` functions are exports; both pass arguments and return values per the chosen ABI. Struct register/stack passing, hidden return pointers, empty structs, and zero-sized types **MUST** follow the target C ABI.
- **Unwind boundary (hard)**: panics and local exceptions **MUST NOT** unwind across FFI boundaries. An exported function that could unwind to the boundary **MUST** either fully catch inside with `catch_unwind` or be annotated `@abort_on_unwind` (diagnose, then abort); otherwise compilation fails `LI-FFI-0020`. When li calls an external function, external exceptions crossing li stack frames are UB; bindings must declare a `noexcept` contract or provide a wrapper.
- Invalid values returned by an external function (invalid `bool`, `char`, enum discriminant, null reference, unaligned reference, invalid UTF-8 `str`) are UB when li constructs a reference or safe value from them; bindings **MUST** validate before constructing safe types.
- Allocator ownership: heap memory passed across FFI **MUST** be freed by the same allocator or module that allocated it; memory allocated by the li allocator must not be freed by external `free` (or vice versa) unless the interface explicitly declares use of the system allocator and provides a matching release function.
- External `static`s: read-only `static`s may be read safely; `static mut` access requires `unsafe`. Address stability and thread safety of external symbols are the declarer's responsibility.
- `errno`, thread-local storage, and platform error codes are declared through separate external interface descriptions rather than implicit global state.

```li
extern "C" {
    fn external_compute(x: i32) -> i32;
}

@export(abi = "C", name = "safe_entry")
fn safe_entry(x: i32) -> i32 {
    /* 中文：调用外部函数必须满足安全契约并处于 unsafe 边界。 */
    /* English: Calling an external function must satisfy its safety contract and lie inside an unsafe boundary. */
    unsafe { external_compute(x) }
}
```

The example only illustrates import and export declarations; actual calls to external functions must satisfy the `unsafe` call rules and the contract.

## 6. External Interface Descriptions and Binding Generation

- Every cross-package or cross-language FFI surface **MUST** have a machine-readable **external interface description**: library name and version, stable ASCII symbol names, ABI name, call signatures, parameter/return layout (size, alignment, offsets, endianness), ownership and error conventions, and unwind behavior (`abort`/no cross-boundary unwind).
- Interface descriptions enter the lockfile and build provenance (see the [manifest specification](../manifest/README.md)) and invalidate caches when symbols or layouts change; external declarations lacking an interface description are usable only for in-package development builds, while published packages **MUST** be complete.
- Binding generators (M8–M9) generate li declarations from C headers or interface descriptions and **MUST**: document a safety contract for every `unsafe` function; map enums, bitfields, unions, variadics, and function pointers explicitly; not generate safe wrappers for signatures whose safety cannot be guaranteed; and record results in auditing.
- ABI compatibility check: ABI version mismatch with a dependency or external library is `LI-FFI-0008`; interface-description hash mismatch is rejected during linking or build planning.

| Interface description field | Content that must be recorded |
|---|---|
| Identity | Library name and version |
| Symbols | Stable ASCII symbol names |
| Calling | ABI name and call signatures |
| Layout | Size, alignment, offsets, and endianness of parameters and returns |
| Semantics | Ownership and error conventions |
| Boundary | Unwind behavior (`abort`/no cross-boundary unwind) |

## 7. Inline Assembly

- `asm!(template, operands..., options...)` is an `unsafe` operation; the template is a string literal and operands carry explicit constraints (register class, read/write direction, `inout`), and the clobber list **MUST** be explicit (including condition codes, memory, stack pointer, etc.).
- Syntax and constraint letters are defined per target architecture in the target description; unknown constraints or unsatisfiable register allocation are `LI-FFI-0009`.
- Assembly **MUST NOT**: violate the calling convention without declaring clobbers; modify the stack pointer; perform undeclared memory accesses in violation of memory-model constraints; or depend on undeclared target features. Violations are the `unsafe` contract's responsibility.
- The `global_asm!` equivalent is frozen in the standard library or inline-assembly specification; standalone assembly files are handled by the self-built assembler and linker (see the target and toolchain specifications).

## 8. Dynamic Linking and Runtime Boundaries

- Default artifacts are **static self-contained native binaries** with no external dynamic library dependencies (other than system calls). Dynamic linking must be explicitly enabled (build profile or `@link(kind="dynamic")`) and enters the lockfile and build provenance.
- Dynamic symbol resolution follows the target platform ABI (PLT/GOT, relocations, symbol versions); resolution failure must produce a stable diagnostic and a non-zero exit at startup, never silently continue.
- Dynamic library loading (`dlopen`, etc.) is an optional platform-abstraction API usable only under explicit capability grants; function pointer ABIs must be annotated explicitly.
- Internal representations such as `dyn trait` vtables and generic instances do not cross dynamic library boundaries; only symbols declared via `extern "C"` or interface descriptions are exposed across them.
- A dynamic-linking request on a target that does not support it is `LI-FFI-0010`; GC/RC cross-FFI restrictions on targets without a global allocator are in [04-memory.md](04-memory.md) §5.

## 9. Auditing and Testing

- The compiler counts per package the `extern` blocks, external symbols, `@export`s, inline assembly sites, and `unsafe` FFI calls, writing them into the audit report and build provenance.
- Every Tier target **MUST** have C ABI conformance tests: argument classification, struct passing/returns, variadics, unwind boundaries, symbol resolution, endianness, and alignment; tests are compiled directly to native binaries by the self-built backend and run on the target or an equivalent execution environment.

## 10. Error Behavior and Diagnostics

| Error code | Triggering condition (per this document) | Normative clause |
|---|---|---|
| `LI-FFI-0001` | ABI name or calling convention not supported by the target | §2 |
| `LI-FFI-0002` | Internal/external symbol collision, or `@link_name`/`@export` name not unique within a package | §3 |
| `LI-FFI-0003` | An FFI-unsafe type appears directly in an external interface or is passed by value across the boundary | §4 |
| `LI-FFI-0004` | Variadic use violates C default argument promotion rules | §4 |
| `LI-FFI-0005` | An unsized struct is used in FFI | §4 |
| `LI-FFI-0006` | FFI layout size or alignment computation overflows | §4 |
| `LI-FFI-0007` | A `@repr(packed)` field reference creates an unaligned reference | §4 |
| `LI-FFI-0008` | ABI version mismatch with a dependency or external library, or interface-description hash mismatch | §6 |
| `LI-FFI-0009` | Unknown inline-assembly constraint or unsatisfiable register allocation | §7 |
| `LI-FFI-0010` | Target does not support dynamic linking, or cross-FFI restrictions are not satisfied | §8 |
| `LI-FFI-0020` | An exported function may unwind a panic or local exception to the FFI boundary | §5 |

## 11. Compatibility, Versioning, and Reproducibility

This section summarizes existing constraints and introduces no new requirements.

- Internal symbol-mangling rules are versioned; the concrete encoding is frozen in M1 (§3).
- Link order and duplicate-symbol rules are frozen by the M4 linker specification and must be deterministic (§3; see the [linker specification](../linker/README.md)).
- External interface descriptions enter the lockfile and build provenance; symbol or layout changes invalidate caches; published packages must have complete interface descriptions (§6).
- Dynamic linking must be explicitly enabled and enters the lockfile and provenance; default artifacts remain static and self-contained (§8).
- Dynamic symbol resolution failure must produce a stable diagnostic and a non-zero exit, never silently continue (§8).
- The `"li"` ABI is not stable across compiler versions; stable cross-language boundaries use explicit ABIs and external interface descriptions (§2, §5).

## 12. Acceptance and Verification Criteria

The following are testable checks derived from normative clauses; they are verification guidance and add no requirements. Gate requirements are governed by the [gates specification](../gates/README.md).

| Verification area | Clauses | Verification method (suggested) |
|---|---|---|
| ABI names and availability | §2 | Assert `LI-FFI-0001` for target-unsupported ABI names and wrong casing. |
| Symbols and link names | §3 | Check exported/imported symbol names, ASCII constraint, package uniqueness, and collision diagnostic `LI-FFI-0002`. |
| Layout and FFI types | §4 | Verify `@repr(C)`, `@repr(li-stable)`, `@repr(packed)`, `@repr(transparent)` layouts and negative cases `LI-FFI-0003` through `0007`. |
| Unwind boundary | §5 | Construct an exported function that can unwind and confirm compile error `LI-FFI-0020`, or satisfy the boundary via `catch_unwind`/`@abort_on_unwind`. |
| Interface descriptions and binding generation | §6 | Check completeness of interface-description fields, lockfile and provenance records, and hash-mismatch rejection `LI-FFI-0008`. |
| Inline assembly | §7 | Verify unknown constraints and unsatisfiable allocation hit `LI-FFI-0009`, and that clobbers and constraints are explicit. |
| Dynamic linking | §8 | Verify default static artifacts; explicit dynamic linking enters the lockfile and provenance; unsupported targets hit `LI-FFI-0010`. |
| C ABI conformance | §9 | Run argument classification, struct passing/returns, variadics, unwind boundary, symbol resolution, endianness, and alignment tests per Tier target. |

## 13. Relations to Other Specifications

- [02-grammar.md](02-grammar.md): grammar and attribute positions for `extern` blocks, `@export`, `@link`, `@link_name`, etc.
- [03-types.md](03-types.md): raw pointers, function pointers, unsized types, and layout classification.
- [04-memory.md](04-memory.md): `unsafe` boundary and auditing, memory modes.
- [06-errors.md](06-errors.md): panics, local exceptions, and unwind boundaries.
- [07-generics-traits-macros.md](07-generics-traits-macros.md): internal symbol mangling and the procedural-macro native interface.
- [09-numerics-strings.md](09-numerics-strings.md): numeric representation and text encoding.
- [Linker specification](../linker/README.md), [Tier matrix](../targets/README.md), [manifest and lockfile specification](../manifest/README.md), [permission model](../permissions/README.md), [diagnostics specification](../diagnostics/README.md), [gates specification](../gates/README.md).
