# li Language Specification Overview

English | [简体中文](README.zh-CN.md)

## 1. Purpose and Non-Goals

This directory is the normative specification of the li language 1.0.0 (frozen). It defines the semantic contract of the language; implementation coverage is tracked by tests and the release gates in `docs/development/`.

This document is the overview and index of the language specification. It describes the design goals, non-goals, versioning and conformance model, document map, safety model, and example conventions, and gives the reading relations among language specifications. It is frozen and, together with language specifications `01`–`11` and the repository's other specifications, forms the normative baseline of li 1.0.0.

- **Language users and package authors**: read §§1–3 and 6–7 first, then consult `01`–`11` for the relevant topic.
- **Compiler and toolchain implementers**: read in order from `01` to `11`; cross-references follow clause numbers in each document, and migration and incremental implementation follow the [gates specification](../../development/gates.en.md).
- **Language designers and reviewers**: read §§1–4 and 6, plus the [glossary](../../glossary/README.md) and [bilingual specification](../bilingual/README.md).
- **Domain library and ecosystem authors**: beyond the language specification, read the [full-domain coverage matrix](../domains/README.md), [Tier matrix](../targets/README.md), [manifest specification](../manifest/README.md), and [permission model](../permissions/README.md).

- **REQ-LANG-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

- **MUST / MUST NOT / SHOULD / MAY** in this directory and the language documents are interpreted per the RFC 2119 terms defined in the glossary; the conflict priority and maintenance rules of specifications are in the [specification index](../README.md).
- Language versions are organized as numbered entries (`01`–`11`); every language clause carries stable error codes whose registry is the [error-code registry](../diagnostics/codes.en.md).

| Term | 中文 | Meaning |
|---|---|---|
| safe region | 安全区 | The default language subset guaranteed free of undefined behavior by ownership, borrowing, type, and `Send`/`Sync` checks. |
| undefined behavior | 未定义行为 (UB) | A phenomenon allowed only inside `unsafe` by violating a safety contract; the safe region must not produce it. |
| full bilingualism | 全量双语 | Chinese and English keywords, APIs, errors, documentation, and tool outputs correspond one-to-one; mixing is legal and they share one AST/IR. |
| edition | 版本世代 | The version channel isolating breaking syntax or semantic changes; stable semantics do not change within an edition. |
| monomorphization | 单态化 | The implementation approach generating specialized code per concrete generic argument combination. |
| coherence | 一致性 | The rule set preventing conflicting trait implementations. |
| target feature | 目标特性 | A boolean capability declared by the target description and queried via conditional compilation. |
| entry | 入口 | A root-module free function marked `@entry(kind)`. |
| build provenance | 构建来源证明 | The verifiable record of sources, toolchain, options, permission grants, and result hashes. |

### 2.2 Related Specifications

- [Bilingual specification](../bilingual/README.md): Chinese/English spellings, shared AST/IR, and documentation-comment rules.
- [Glossary](../../glossary/README.md): authoritative definitions of specification terms.
- [Full-domain coverage matrix](../domains/README.md), [Tier matrix](../targets/README.md), [benchmarks specification](../../benchmarks/README.md).
- [Diagnostics specification](../diagnostics/README.md), [error-code registry](../diagnostics/codes.en.md).
- [Manifest and lockfile specification](../manifest/README.md), [permission model](../permissions/README.md).
- [Linker specification](../linker/README.md), [gates specification](../../development/gates.en.md), [specification index](../README.md).

## 3. Interface Contract


### 3.1 Design Goals (REQ-LANG-10)

1. **One language, every domain**: systems, remote, CLI, servers, Web, embedded, real-time, scientific computing, AI, scripting, DSLs, and automation share one syntax, one type system, and one AST/IR.
2. **Safe by default**: the safe region has no undefined behavior; ownership and borrow checking are zero-cost; undefined behavior is allowed only inside `unsafe`.
3. **Native performance**: monomorphization by default, zero runtime, statically self-contained native binaries; no implicit boxing, no implicit RC/GC.
4. **Explicit first**: choices that change semantics (overflow, allocation failure, memory mode, dynamic dispatch, layout, ABI, unwinding, fast-math, cross-package inlining) **MUST** be explicitly annotated and auditable.
5. **Full bilingualism**: Chinese and English keywords, APIs, errors, documentation, and tool outputs are equivalent; mixing is legal; one shared AST/IR (see the [bilingual specification](../bilingual/README.md)).
6. **Verifiable**: every rule can be tested, audited, or reviewed; diagnostics carry stable error codes.

### 3.2 Non-Goals (0.1.0 Scope) (REQ-LANG-11)

- Not compatible with arbitrary C/C++ sources; cross-language support promises C ABI interoperability and explicit binding generation only.
- No text preprocessor; no implicit global constructors; no implicit numeric conversions.
- No built-in central package registry; domain libraries are not stuffed into `std`.
- No stability promise for default memory layout; stable layout is promised only at `repr(C)` / `repr(li-stable)` boundaries.
- Procedural macros are an explicit optional sandboxed layer, not part of the core compile path.

### 3.3 Editions and Versions (REQ-LANG-12)

- Language versions are identified by editions (e.g. `2027`); stable semantics do not change within an edition. Breaking changes are introduced only by a new edition, with at least one edition of deprecation warnings in advance.
- The current specification version is 1.0.0.

### 3.4 Conformance Model (REQ-LANG-13)

| Category | Meaning |
|---|---|
| Well-defined | The specification fixes a unique result or a set of observable results; programs must not depend on anything outside that set. |
| Implementation-defined | The implementation must choose a behavior and record it in the target description and documentation; programs can query it. |
| Unspecified | One of several legal results; programs must not depend on the particular choice (e.g. side-effect ordering within an evaluation, see §4.1). |
| Undefined behavior (UB) | Only inside `unsafe`, caused by violating an `unsafe` contract; the safe region must never produce UB. |

#### §4.1 Evaluation Order

- In 0.1.0 the evaluation order of function arguments, array elements, tuple elements, and struct literal fields is **unspecified**; programs must not depend on side-effect ordering among them.
- The call receiver and method-call arguments are evaluated before the call; `&&`, `||`, `?`, `if`, and `match` short-circuit or branch per their semantics.
- In an assignment the right-hand side is evaluated before the left-hand place; compound assignment `a op= b` evaluates the left-hand place exactly once.
- The compiler **may** evaluate mutually independent pure expressions in parallel; expressions with side effects preserve observable effects in program order where the specification defines that order.

#### §4.2 Target Features

The core language does not require a heap, an operating system, threads, floating point, or atomics. Constructs that depend on such features (`async`, atomics, floating-point literals) are checked against target feature availability or rejected with an explicit compile error. Queryable target features are specified in [11-conditional-compilation.md](11-conditional-compilation.en.md).

### 3.5 Document Map (REQ-LANG-14)

| No. | Document | Content |
|---|---|---|
| 01 | [Lexical](01-lexical.en.md) | Source encoding, comments, identifiers, keywords, literals, attributes, tokens |
| 02 | [Grammar](02-grammar.en.md) | Grammar, items, statements, expressions, patterns, precedence, attribute positions |
| 03 | [Types](03-types.en.md) | Primitive, composite, and nominal types, generic parameters, coercions, inference, variance, DSTs, object safety |
| 04 | [Memory](04-memory.en.md) | Ownership, borrowing, lifetimes, drop, interior mutability, optional memory modes, unsafe boundary |
| 05 | [Concurrency](05-concurrency.en.md) | Send/Sync, threads, atomics and memory order, async ownership, panic propagation |
| 06 | [Errors](06-errors.en.md) | Option/Result, `?`, panic, unwinding, allocation failure, local exceptions |
| 07 | [Generics and metaprogramming](07-generics-traits-macros.en.md) | Monomorphization, traits, coherence, macros, procedural macros, compile-time evaluation |
| 08 | [FFI and ABI](08-ffi.en.md) | C ABI, layout, symbol mangling, external interface description, inline assembly, dynamic linking |
| 09 | [Numerics and text](09-numerics-strings.en.md) | Integer overflow, IEEE 754, fixed-point, Decimal, complex, SIMD, strings, reflection, serialization |
| 10 | [Modules and entry points](10-modules-entry.en.md) | In-package modules, visibility, paths, entry kinds, module initialization |
| 11 | [Target configuration and conditional compilation](11-conditional-compilation.en.md) | Structured target queries, `@cfg`, feature flags, cache keys |

Related specifications: [bilingual specification](../bilingual/README.md), [diagnostics specification](../diagnostics/README.md), [manifest specification](../manifest/README.md), [permission model](../permissions/README.md), [gates specification](../../development/gates.en.md), [glossary](../../glossary/README.md).

### 3.6 Safety Model Overview (REQ-LANG-15)

- **Safe region**: default code. The compiler guarantees no UB via ownership, borrowing, lifetimes, types, `Send`/`Sync`, and bounds checks.
- **`unsafe`**: an explicit annotation on a block or function; it relaxes only the relevant checks (dereferencing raw pointers, calling `unsafe fn`, accessing `static mut`, reading/writing union fields, inline assembly, `unsafe impl`) and never disables ownership semantics.
- **Contract responsibility**: uses of `unsafe` **MUST** satisfy the safety contract documented by the callee; violating it is UB.
- **Auditable**: the compiler counts `unsafe` blocks or functions per package by location and reason category, emits an audit report, and records it in build provenance (`li audit unsafe`).
- **FFI, assembly, and compiler intrinsics** are explicit boundaries outside the safe region; boundary types, layout, and symbol rules are in [08-ffi.md](08-ffi.en.md).

### 3.7 Example Conventions (REQ-LANG-16)

Examples in the specification use English spellings by default; the [bilingual specification](../bilingual/README.md) gives equivalent Chinese spellings.  `std::` paths in examples refer to the standard library; concrete APIs are defined by the standard library specification.

## 4. Process


1. Users read §1–§4 and §6–§7 first, then enter 01–11 via the document map in §5.
2. Implementers follow the order 01 → 11 and confirm coverage against the [gate specification](../../development/gates.en.md).
3. Reviewers check the terminology in §2 and the conformance principles in §4.

- **REQ-LANG-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-LANG-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

This document introduces no error codes of its own. The codes cited in §3 are all registered in the [error-code registry](../diagnostics/codes.en.md); the registry is authoritative for their meaning:


## 6. Permissions


- **REQ-LANG-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Error-code citations | Every cited code is registered | Run `python3 scripts/check_docs.py` | All error codes | Exact counts | Any unregistered code fails the gate |


## 8. Compatibility and Versions

- This document is fixed at specification version 1.0.0 (status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-LANG-80**: Version changes **MUST** record evidence per the [gate specification](../../development/gates.en.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-LANG-02 | Explicit test item | Each of 01–11 parses, is paired, and has no dead links; every path in the document map resolves to an existing file | All cases pass with no unexpected failure |
| AC-LANG-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Verification focus

This section is a maintenance and acceptance summary; formal rules are in the [gates specification](../../development/gates.en.md) and the [specification index](../README.md).

- Language editions and versions follow §3; specification changes must keep identical relative paths in the Chinese and English trees, clause-for-clause semantic equivalence, and valid links.
- Per the [gates specification](../../development/gates.en.md), every release checks that language specifications `01`–`11` and related specifications are present, paired documents are semantically equivalent with matching heading levels and clauses, internal Markdown links are valid, every stable error code referenced in the body exists in the [error-code registry](../diagnostics/codes.en.md), and the body contains no forbidden wording.
- Verifiability of specification clauses is realized through tests, audits, or reviews; implementation progress and acceptance evidence follow the [gates specification](../../development/gates.en.md), and unexecuted checks must not be claimed as passing (the evidence rule in the gate specification).

