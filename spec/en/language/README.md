---
title: li Language Specification Overview
document_id: LI-SPEC-LANG-000
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# li Language Specification Overview

This directory is the normative specification of the li language 0.1.0 (frozen at M0). It defines the semantic contract of the language; full implementation is required only at M10, and each milestone covers it progressively per the exit gates in `spec/gates/`. The terms **MUST / MUST NOT / SHOULD / MAY** are interpreted per `AGENTS.md` R9.

## 1. Design Goals

1. **One language, every domain**: systems, remote, CLI, servers, Web, embedded, real-time, scientific computing, AI, scripting, DSLs, and automation share one syntax, one type system, and one AST/IR.
2. **Safe by default**: the safe region has no undefined behavior; ownership and borrow checking are zero-cost; undefined behavior is allowed only inside `unsafe`.
3. **Native performance**: monomorphization by default, zero runtime, statically self-contained native binaries; no implicit boxing, no implicit RC/GC.
4. **Explicit first**: choices that change semantics (overflow, allocation failure, memory mode, dynamic dispatch, layout, ABI, unwinding, fast-math, cross-package inlining) MUST be explicitly annotated and auditable.
5. **Full bilingualism**: Chinese and English keywords, APIs, errors, documentation, and tool outputs are equivalent; mixing is legal; one shared AST/IR (see `spec/bilingual/`).
6. **Verifiable**: every rule can be tested, audited, or reviewed; diagnostics carry stable error codes.

## 2. Non-goals (0.1.0 scope)

- Not compatible with arbitrary C/C++ sources; cross-language support promises C ABI interoperability and explicit binding generation only.
- No text preprocessor; no implicit global constructors; no implicit numeric conversions.
- No built-in central package registry; domain libraries are not stuffed into `std`.
- No stability promise for default memory layout; stable layout is promised only at `repr(C)` / `repr(li-stable)` boundaries.
- Procedural macros are an explicit optional sandboxed layer, not part of the core compile path.

## 3. Editions and Versions

- Language versions are identified by editions (e.g. `2027`); stable semantics do not change within an edition. Breaking changes are introduced only by a new edition, with at least one edition of deprecation warnings in advance.
- `spec_version: 0.1.0` corresponds to the M0 specification freeze; milestone-to-version mapping: M0=0.1.0, M1=0.2.0, …, M9=0.10.0, M10=1.0.0.

## 4. Conformance Model

| Category | Meaning |
|---|---|
| Well-defined | The specification fixes a unique result or a set of observable results; programs must not depend on anything outside that set. |
| Implementation-defined | The implementation must choose a behavior and record it in the target description and documentation; programs can query it. |
| Unspecified | One of several legal results; programs must not depend on the particular choice (e.g. side-effect ordering within an evaluation, see §4.1). |
| Undefined behavior (UB) | Only inside `unsafe`, caused by violating an `unsafe` contract; the safe region must never produce UB. |

### 4.1 Evaluation Order

- In 0.1.0 the evaluation order of function arguments, array elements, tuple elements, and struct literal fields is **unspecified**; programs must not depend on side-effect ordering among them.
- The call receiver and method-call arguments are evaluated before the call; `&&`, `||`, `?`, `if`, and `match` short-circuit or branch per their semantics.
- In an assignment the right-hand side is evaluated before the left-hand place; compound assignment `a op= b` evaluates the left-hand place exactly once.
- The compiler **may** evaluate mutually independent pure expressions in parallel; expressions with side effects preserve observable effects in program order where the specification defines that order.

### 4.2 Target Features

The core language does not require a heap, an operating system, threads, floating point, or atomics. Constructs that depend on such features (`async`, atomics, floating-point literals) are checked against target feature availability or rejected with an explicit compile error. Queryable target features are specified in `11-conditional-compilation`.

## 5. Document Map

| No. | Document | Content |
|---|---|---|
| 01 | Lexical | Source encoding, comments, identifiers, keywords, literals, attributes, tokens |
| 02 | Grammar | Grammar, items, statements, expressions, patterns, precedence, attribute positions |
| 03 | Types | Primitive/composite/nominal types, generic parameters, coercions, inference, variance, DSTs, object safety |
| 04 | Memory | Ownership, borrowing, lifetimes, drop, interior mutability, optional memory modes, unsafe boundary |
| 05 | Concurrency | Send/Sync, threads, atomics and memory order, async ownership, panic propagation |
| 06 | Errors | Option/Result, `?`, panic, unwinding, allocation failure, local exceptions |
| 07 | Generics and metaprogramming | Monomorphization, traits, coherence, macros, procedural macros, compile-time evaluation |
| 08 | FFI and ABI | C ABI, layout, symbol mangling, external interface description, inline assembly, dynamic linking |
| 09 | Numerics and text | Integer overflow, IEEE 754, fixed-point/Decimal/complex/SIMD, strings, reflection, serialization |
| 10 | Modules and entry points | In-package modules, visibility, paths, entry kinds, module initialization |
| 11 | Target configuration and conditional compilation | Structured target queries, `@cfg`, feature flags, cache keys |

Related specifications: bilingual `spec/bilingual/`, diagnostics `spec/diagnostics/`, manifest `spec/manifest/`, permissions `spec/permissions/`, gates `spec/gates/`, glossary `spec/glossary/`.

## 6. Safety Model Overview

- **Safe region**: default code. The compiler guarantees no UB via ownership, borrowing, lifetimes, types, `Send`/`Sync`, and bounds checks.
- **`unsafe`**: an explicit annotation on a block or function; it relaxes only the relevant checks (dereferencing raw pointers, calling `unsafe fn`, accessing `static mut`, reading/writing union fields, inline assembly, `unsafe impl`) and never disables ownership semantics.
- **Contract responsibility**: uses of `unsafe` must satisfy the safety contract documented by the callee; violating it is UB.
- **Auditable**: the compiler counts `unsafe` blocks/functions per package by location and reason category, emits an audit report, and records it in build provenance (`li audit unsafe`).
- **FFI, assembly, and compiler intrinsics** are explicit boundaries outside the safe region; boundary types, layout, and symbol rules are in 08.

## 7. Example Conventions

Examples in the specification use English spellings by default; `spec/bilingual/` gives equivalent Chinese spellings. Examples illustrate semantics only and add no requirements. `std::` paths in examples refer to the standard library; concrete APIs are not frozen in M0 and are frozen by the specification of the corresponding milestone.
