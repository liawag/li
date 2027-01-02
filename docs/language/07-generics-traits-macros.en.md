---
title: Generics, Traits, Macros, and Compile-Time Evaluation
document_id: LI-SPEC-LANG-070
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# 07 Generics, Traits, Macros, and Compile-Time Evaluation

English | [简体中文](07-generics-traits-macros.zh-CN.md)

## 1. Purpose and Non-Goals

This document (`LI-SPEC-LANG-070`) is a normative specification of li language 0.1.0. It defines the semantics, boundaries, and error behavior of generics and monomorphization (单态化), traits and coherence (一致性), declarative macros (声明式宏), procedural macros (过程宏), compile-time evaluation (编译期求值, CTFE), and partial evaluation (部分求值). It is frozen at M0; later milestones implement it progressively per the gates without implying implementation progress in this document.

- Check location of generic functions and impls, code placement of monomorphic instances, instantiation termination, symbol mangling, and query cache keys (查询缓存键).
- Trait definition and implementation rules, the orphan rule (孤儿规则), overlap checks, and the interaction of static/dynamic dispatch with object safety.
- Declarative macro invocation positions, metavariable kinds, repetition syntax, hygiene (卫生性), expansion order, and resource limits.
- Explicit enablement of procedural macros, non-VM sandbox isolation, input/output protocol, auditing, caching, and failure handling.
- Allowed and forbidden operations, default resource limits, determinism, and error-code categories for compile-time evaluation and partial evaluation.

- This document does not define the complete grammar productions already given in 02, nor repeat the type inference and object-safety rules of 03.
- In 0.1.0, trait specialization (特化), negative impls (负实现), and negative bounds are not supported; compile-time evaluation is not a delivered runtime or virtual machine (VM).
- Procedural macros are not part of the core compile path; permission-model details are governed by `docs/permissions/`, and sandbox implementation details are not frozen here.

- Compiler frontend and constraint-solving implementers: read 02 and 03 first, then sections 1–3 and 5 of this document.
- Compiler driver, package manager, and build-system implementers: read sections 3–6 and the cache-key rules of [11-conditional-compilation.md](11-conditional-compilation.en.md).
- FFI and toolchain implementers: read sections 1 and 4 and [08-ffi.md](08-ffi.en.md).
- Audit and gate reviewers: read sections 4–7, the [permission model](../permissions/README.md), and the [diagnostic error-code registry](../diagnostics/codes.en.md).

- **REQ-GEN-01**: The normative requirements of this document are the items carrying `REQ-`, `ERR-`, or `BENCH-` identifiers in §3–§8; examples and "Note (non-normative)" blocks add no requirements.
- **REQ-GEN-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

This document follows the RFC 2119 terms of `AGENTS.md` R9: **MUST** denotes an absolute requirement, **MUST NOT** an absolute prohibition, **SHOULD** a deviation permitted only with a recorded reason, and **MAY** an option. Sections 1–7 are normative clauses; paragraphs marked "Note (non-normative)", code examples, and the summaries and links in sections 8–10 introduce no new requirements.

| Term | 中文 | Meaning |
|---|---|---|
| monomorphization | 单态化 | Generating one specialized copy of code per concrete generic argument combination. |
| coherence | 一致性 | The rule set ensuring that any two trait implementations do not conflict. |
| orphan rule | 孤儿规则 | The rule restricting a trait implementation to packages defining the trait or a nominal type in it. |
| declarative macro | 声明式宏 | The first-class macro mechanism based on token patterns and expansion templates. |
| procedural macro | 过程宏 | A disabled-by-default optional compile-time extension executed in a restricted native process. |
| compile-time evaluation | 编译期求值 (CTFE) | The compiler's internal evaluation of `const fn` and constant expressions. |
| partial evaluation | 部分求值 | An optional optimization that evaluates and specializes known constant inputs at compile time. |
| query cache key | 查询缓存键 | The key identifying the complete input set of a compiler query result. |
| build provenance | 构建来源证明 | The audit record of sources, toolchain, options, permissions, and execution results. |

### 2.2 Related Specifications

- [02-grammar.md](02-grammar.en.md): grammar and attribute positions for generics, traits, impls, macros, and attributes.
- [03-types.md](03-types.en.md): generic constraint solving, object safety, auto traits, and variance.
- [08-ffi.md](08-ffi.en.md): symbol mangling, ABI, and the native boundary of the procedural-macro interface.
- [09-numerics-strings.md](09-numerics-strings.en.md): CTFE arithmetic and floating-point semantics.
- [11-conditional-compilation.md](11-conditional-compilation.en.md): target configuration, feature switches, and query cache keys.
- [Manifest and lockfile specification](../manifest/README.md): package metadata, `proc-macro` declaration, and lockfile format.
- [Permission model](../permissions/README.md), [diagnostics specification](../diagnostics/README.md), [error-code registry](../diagnostics/codes.en.md), [gates specification](../gates/README.md).

## 3. Interface Contract

This chapter is the interface contract. Each subsection is one numbered clause `REQ-GEN-NN`; identifiers correspond one-to-one with the Chinese version. The tables, code blocks, and rule lists inside a subsection belong to that clause.

### 3.1 Generics and Monomorphization (REQ-GEN-10, formerly §1)

- li uses **monomorphization** by default: one specialized copy of code is generated per concrete generic argument combination; no runtime type erasure or implicit vtables are introduced.
- Generic function or impl bodies **MUST** be syntax-, type-, and borrow-checked in the **defining package**; use from another package relies only on signatures, bounds, and checked body representations in package metadata (see the metadata format in the [lockfile specification](../manifest/lockfile.en.md)). A generic body **MUST NOT** depend on type inference at the use site.
- Each monomorphized argument combination is code-generated in the **using package** unless the defining package pre-instantiates it with `@instantiate(T1, T2, ...)`; `@instantiate` only affects code placement and deduplication, never semantics.
- Monomorphization **MUST** terminate: recursive generic instantiation whose type size or depth exceeds implementation limits is `LI-TYPE-0070`; implementation limits **MUST** be declared in the target description and queryable. The compiler **MUST NOT** consume memory without bound due to generic recursion.
- Symbol mangling uses the versioned stable rules (see [08-ffi.md](08-ffi.en.md) §3); the same concrete instance **MUST** get the same symbol in every compilation unit to support cross-package inlining and incremental caching.
- Query cache keys include generic arguments, target configuration, inlining settings, and codegen-affecting options; cached results **MUST** be reproducible (see [11-conditional-compilation.md](11-conditional-compilation.en.md)).

> **Note (non-normative)**: Separating definition checking from instantiation lets the using package avoid re-parsing or borrow-checking the defining package's function body; code placement and deduplication of monomorphic instances only affect artifact organization, not observable behavior.

```li
@instantiate(i32, bool)
fn pair<T, U>(a: T, b: U) -> (T, U) { (a, b) }

fn identity<T>(x: T) -> T { x }
```

In the example, the two `@instantiate` argument combinations of `pair` generate instances in the defining package, while instances of `identity` are generated in the caller. The example only illustrates the code-placement difference between monomorphization and `@instantiate`.

### 3.2 Traits, Implementations, and Coherence (REQ-GEN-11, formerly §2)

#### §2.1 Definition and Implementation

- A `trait` defines associated types, associated constants, and function signatures and may provide default method bodies; default bodies are checked under the defining package's bounds.
- `impl Trait for Type` implements a trait; an inherent `impl Type` provides inherent methods. Trait impls **MUST NOT** write visibility; inherent impl members **MUST** write visibility (see [02-grammar.md](02-grammar.en.md) §2.3).
- Trait bounds may appear on generic parameters, `where` clauses, `dyn Trait`, and `impl Trait`; supertrait bounds are declared after `:` or in `where`.
- `?Sized` relaxes only `Sized`; other `?Trait` bounds are not supported in 0.1.0 (`LI-TYPE-0071`).
- In 0.1.0, specialization (特化), negative impls (负实现), and automatic derives beyond the built-in set are **not** supported; `@derive` expands only to a fixed compiler built-in implementation set and executes no user code.

```li
trait Named {
    fn name(self) -> &'static str;
}

impl Named for u32 {
    fn name(self) -> &'static str { "u32" }
}
```

> **Note (non-normative)**: The example only illustrates visibility syntax for traits and trait impls; impl members do not write `pub`/`priv` because trait items are public with the trait.

#### §2.2 Coherence

- **Orphan rule**: `impl Trait for Type` is legal if and only if the trait is defined in the current package or some nominal type in `Type` is defined in the current package; generic parameter positions obey the uncovered-parameter rule — if neither trait nor type is local, no type parameter not covered by a local type may appear (`LI-TRAIT-0001`).
- **Overlap check**: two impls that could both apply **MUST NOT** overlap (`LI-TRAIT-0002`). The check is based on satisfiability of bounds and first-order unification of type constructors; when overlap cannot be ruled out, it is rejected as overlapping.
- The orphan rule and overlap check rely only on impls visible in the package and dependency metadata; the compiler **MUST NOT** depend on link order or undeclared impls.
- Auto trait implementations (`Send`, `Sync`, etc.) follow [03-types.md](03-types.en.md) §9; manual implementations **MUST** be `unsafe impl` and count in audit statistics.

#### §2.3 Dispatch and Object Safety

- Static dispatch: generic bounds are solved at compile time and call sites directly call monomorphic instances.
- Dynamic dispatch: `dyn Trait` calls through an explicit vtable; object-safety rules are in [03-types.md](03-types.en.md) §10. `dyn` **MUST NOT** be boxed implicitly; heap allocation must be chosen explicitly by the caller (e.g. `Box<dyn Trait>`).
- Vtable layout is an **opaque implementation detail**, stable only within one process and compiler version; trait objects **MUST NOT** cross FFI directly and must go through an explicit external interface description (see [08-ffi.md](08-ffi.en.md)).
- Associated type projections normalize during constraint solving; failure to normalize uniquely is `LI-TYPE-0031`.

### 3.3 Declarative Macros (REQ-GEN-12, formerly §3)

- A declarative macro is defined as `macro Name { (pattern) => { expansion }; ... }`; invocations are `path!(tokens)`, `path![tokens]`, or `path!{tokens}`. In 0.1.0 macro invocations are allowed only in **expression position** (see [02-grammar.md](02-grammar.en.md) §5); invocations in type, pattern, or item position are out of scope for 0.1.0 (`LI-MACRO-0004`).
- Metavariable kinds: `ident`, `expr`, `ty`, `pat`, `path`, `item`, `stmt`, `literal`, `block`, `tt`, `lifetime`. `tt` matches one balanced token tree; other kinds parse the corresponding nonterminal of [02-grammar.md](02-grammar.en.md).
- Repetition: `$( ... ) sep *`, `$( ... ) sep +`, `$( ... ) sep ?`; the separator `sep` may be any punctuation token, and omitting it means no separator. Nested repetition **MUST** be supported; a metavariable must occur at consistent repetition depths (otherwise `LI-MACRO-0002`).
- Macro expansion is **hygienic**: local identifiers bound at the definition site are not captured by call-site identifiers; identifiers newly introduced by the template are renamed per expansion; identifiers passed from the call site keep their call-site resolution.
- Expansion order is outside-in and left-to-right; an invocation **MUST** expand to a complete expression within finitely many steps, otherwise `LI-MACRO-0001`. Default recursion/expansion limits are 128 levels and 1,000,000 expanded nodes, adjustable by build options and recorded in build provenance.
- Expansion results **MUST** parse as expressions and pass later type checking; errors from expansion are attributed to both the invocation site and the expansion fragment (see the [diagnostics specification](../diagnostics/README.md)).
- Macros **MUST NOT** perform IO or access the filesystem, network, or environment at expansion time; when such capabilities are needed, the explicit procedural-macro channel (§4) must be used.

> **Note (non-normative)**: Hygiene (卫生性) separates definition-site bindings from call-site bindings, preventing call-site identifiers from accidentally capturing template-internal variables and template-local names from shadowing call-site names; renaming does not affect observable program semantics.

```li
macro unless {
    (cond:expr, body:block) => {
        if !(cond) { body }
    };
}

unless!(ready, { retry(); });
```

The example shows an expression-position invocation with `expr`/`block` metavariables; omitting `sep` means no separator repetition. The example does not prescribe actual macro names or the standard library macro set.

### 3.4 Procedural Macros (Explicit, Optional, Non-VM Sandbox) (REQ-GEN-13, formerly §4)

- Procedural macros are an **explicitly disabled-by-default** optional layer, used only when the package manifest declares `proc-macro = true` and the dependent caller explicitly enables the `proc-macro` feature. The core language, the standard library, and normal build paths **MUST NOT** depend on procedural macros.
- Procedural macros are written in li and compiled to a native executable or dynamic library with a versioned interface (self-built ABI, see [08-ffi.md](08-ffi.en.md)), loaded and executed by the compiler in a **separate restricted native process**; the compiler proper **MUST NOT** map procedural macros into its own address space.
- **Non-VM isolation**: the host process exposes only a versioned token-stream channel; the procedural-macro process has no filesystem, network, process-spawn, or environment access by default and holds only capabilities explicitly granted by the caller per `docs/permissions/`; resource limits (CPU time, wall time, memory, output size) **MUST** be enforced, and exceeding them terminates the process with a diagnostic. Isolation **MUST NOT** use a VM or bytecode virtual machine.
- Input/output protocol: the compiler sends a UTF-8 typed token stream (with an attached span mapping table) to the procedural macro, which returns a token stream and optional diagnostics; the protocol version **MUST** be negotiated before invocation, and an incompatible version is `LI-PROC-0001`.
- Procedural macros **MUST NOT** add new attribute syntax (see [01-lexical.md](01-lexical.en.md) §8, [02-grammar.md](02-grammar.en.md) §8); function-like procedural macros are invoked as `pkg::name!(...)`, and derive-style procedural macros may only be used for `@derive` names explicitly listed in the manifest. Attribute or derive results **MUST** pass the compiler's subsequent parsing and checks.
- Every procedural-macro invocation **MUST** be recorded in auditing and build provenance: macro identity, binary hash, protocol version, granted capabilities, resource usage, and cache hit or miss.
- Procedural-macro cache keys include the macro binary hash, input token stream, caller package version, capability set, and protocol version; macros declared nondeterministic **MUST NOT** hit the cache (`LI-PROC-0002`).
- Procedural-macro failure (crash, timeout, protocol error, invalid returned token stream) is a compile error (`LI-PROC-0003`) and **MUST NOT** corrupt the compiler process or produce partial output artifacts.

> **Note (non-normative)**: Enabling a procedural macro requires explicit opt-in on both the manifest side and the caller side, for example `proc-macro = true` in the manifest and `features = ["proc-macro"]` in the dependency declaration. The procedural-macro process's capabilities, resource limits, and audit records are independent of the compiler process itself.

| Boundary | Normative requirement | Reference |
|---|---|---|
| Execution location | Separate restricted native process, not mapped into the compiler address space | §4 item 2 |
| Default capabilities | No filesystem, network, process creation, or environment access | §4 item 3 |
| Capability grants | Only explicit grants by the caller per the permission specification | §4 item 3 |
| Protocol negotiation | Version negotiated before invocation; incompatibility is `LI-PROC-0001` | §4 item 4 |
| Auditing | Every invocation records identity, hash, protocol, capabilities, usage, and cache result | §4 item 6 |
| Failure | Compile error `LI-PROC-0003`; no compiler corruption or partial artifacts | §4 item 8 |

### 3.5 Compile-Time Evaluation (CTFE) (REQ-GEN-14, formerly §5)

- `const fn` and constant expressions are evaluated at compile time per the allowed forms of [02-grammar.md](02-grammar.en.md) §7; CTFE is the compiler's internal interpreter and generates no runnable target code, constituting no delivered VM.
- Allowed operations: scalar arithmetic (overflow per the checked/wrapping/saturating rules of 09), bitwise operations, comparisons, control flow, tuple/array/struct/enum construction and field access, `const fn` calls, `if`/`match`, loops, and references to immutable data.
- Forbidden operations: IO, FFI, `unsafe`, access to `static mut`, address-dependent operations, bit-reinterpreting floats, dynamic dispatch through trait objects, and procedural-macro calls (`LI-CTFE-0002`).
- Resource limits (defaults): 1,000,000 steps, 64 MiB memory, recursion depth 1024; adjustable per build profile and recorded in build provenance. Exceeding them is `LI-CTFE-0001` and **MUST NOT** crash or cause undefined behavior in the compiler.
- Reading uninitialized memory, out-of-bounds indexing, invalid enum discriminants, and invalid `bool`/`char` encodings are compile errors in CTFE (`LI-CTFE-0003`/`0004`); the compiler **MUST NOT** write invalid values into the final binary.
- Floating-point constant evaluation must use the same rounding mode and semantics as the target runtime; expressions whose CTFE and runtime results could differ (e.g. operations depending on rounding mode) **MUST** produce the same IEEE 754-mandated result on both sides, otherwise it is a compiler defect.
- Evaluation results enter the query cache; when a constant value is part of a type (array length, `const` generic argument), its canonical representation enters cache keys and symbol mangling.

| Resource | Default limit | Exceeding error | Adjustment and recording |
|---|---|---|---|
| Evaluation steps | 1,000,000 steps | `LI-CTFE-0001` | Adjusted per build profile; recorded in build provenance |
| Evaluation memory | 64 MiB | `LI-CTFE-0001` | Adjusted per build profile; recorded in build provenance |
| Recursion depth | 1024 | `LI-CTFE-0001` | Adjusted per build profile; recorded in build provenance |

> **Note (non-normative)**: CTFE and [procedural macros](#4-procedural-macros-explicit-optional-non-vm-sandbox) are both compile-time execution, but through different paths: CTFE is limited to in-language constant expressions and `const fn`, whereas procedural macros execute through a restricted external process using a versioned protocol. Neither may become a runtime or execution mode of any target.

### 3.6 Partial Evaluation and Compile-Time Code Generation (REQ-GEN-15, formerly §6)

- Partial evaluation is an explicitly optional optimization: known constant inputs are evaluated and specialized at compile time without changing language semantics; it **MUST NOT** run when equivalence cannot be proven.
- Partial evaluation shares CTFE's resource limits and forbidden-operation list; a limit on emitted code size is controlled by the build profile.
- Generic monomorphization, `@instantiate`, inlining, and partial evaluation **MUST** satisfy: the same program under the same build configuration produces deterministic, reproducible artifacts; nondeterministic sources (time, randomness, environment) are never available at compile time.

## 4. Process

This chapter describes the process for applying this specification and adds no semantic rules.

1. Collect generic parameters and bounds; check bodies in the defining package.
2. Solve trait bounds and check coherence (overlap and orphan rules).
3. Expand declarative and procedural macros (sandboxed process) and check hygiene.
4. Monomorphize and place code per `@instantiate`.
5. Evaluate `const fn` and constant expressions via CTFE and record query cache keys.

- **REQ-GEN-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-GEN-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

### 5.1 Errors and Diagnostics (ERR-GEN-01, formerly §7)

- Generic, bound, and coherence errors use `LI-TYPE-*` and `LI-TRAIT-*`; declarative macros use `LI-MACRO-*`; procedural macros use `LI-PROC-*`; compile-time evaluation uses `LI-CTFE-*`; see the full registry in the [error-code registry](../diagnostics/codes.en.md).
- All compile-time execution (CTFE and procedural macros) **MUST** be fully disableable via `--no-build-script` or permission-denial configuration; packages depending on it then fail with a clear diagnostic rather than silently degrading.

| Error code | Triggering condition (per this document) | Normative clause |
|---|---|---|
| `LI-TYPE-0070` | Recursive generic instantiation exceeds the implementation limit on type size or depth | §1 |
| `LI-TYPE-0071` | An unsupported `?Trait` bound other than `?Sized` is used | §2.1 |
| `LI-TYPE-0031` | A bound has no candidate or an associated type projection cannot normalize uniquely | §2.3 |
| `LI-TRAIT-0001` | Violation of the orphan rule or the uncovered-parameter rule | §2.2 |
| `LI-TRAIT-0002` | Two impls that could both apply overlap or overlap cannot be ruled out | §2.2 |
| `LI-MACRO-0001` | A macro invocation cannot expand to a complete expression in finitely many steps | §3 |
| `LI-MACRO-0002` | Metavariables occur at inconsistent repetition depths | §3 |
| `LI-MACRO-0004` | A macro invocation appears outside expression position in 0.1.0 | §3 |
| `LI-PROC-0001` | Incompatible procedural-macro protocol version | §4 |
| `LI-PROC-0002` | A nondeterministic procedural macro tries to hit the cache | §4 |
| `LI-PROC-0003` | A procedural macro crashes, times out, has a protocol error, or returns an invalid token stream | §4 |
| `LI-CTFE-0001` | CTFE exceeds step, memory, or recursion limits | §5 |
| `LI-CTFE-0002` | CTFE performs a forbidden operation | §5 |
| `LI-CTFE-0003` | CTFE reads uninitialized memory, indexes out of bounds, or has an invalid value | §5 |
| `LI-CTFE-0004` | CTFE constructs an invalid `bool`/`char` encoding or another invalid value | §5 |

## 6. Permissions

This module defines no runtime capabilities and adds no permission kinds.

Procedural macros are disabled by default and, when enabled, run in a non-VM sandbox; their permissions are explicitly declared in the manifest and enforced per the permission model.

- **REQ-GEN-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Paired clauses and headings | Clause ID sets equal across languages; heading depth sequences identical | Run the check script in §9 | All documents | Exact counts; any miss fails | Any mismatch fails the gate |
| Error-code citations | Every cited code is registered | Run the check script in §9 | All error codes | Exact counts | Any unregistered code fails the gate |
| Performance thresholds | None in this document | Given by `BENCH-*` clauses of the [benchmark specification](../benchmarks/README.md) | Per benchmark spec | Per benchmark spec | Unmeasured claims MUST NOT be reported as passing |

- **BENCH-GEN-01**: This document has 11 clauses and 6 contract subsections; the counts **MUST** be equal in both languages. Measured by the §9 script over all documents; fallback is failure on unequal counts.

## 8. Compatibility and Versions

- This document is frozen at M0 (`spec_version: 0.1.0`, status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-GEN-80**: Version changes **MUST** record evidence per the [gate specification](../gates/README.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-GEN-01 | Automated script | Run the §9 script to compare clause IDs, acceptance-case IDs, and heading depth sequences across languages | Prints `ok=True` |
| AC-GEN-02 | Explicit test item | Positive and negative cases in §1–§5 cover monomorphization, overlap checks, macro hygiene, and CTFE limits | All cases pass with no unexpected failure |
| AC-GEN-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Verification focus

The following are testable checks derived from normative clauses; they are verification guidance and add no requirements. Gate requirements are governed by the [gates specification](../gates/README.md).

| Verification area | Clauses | Verification method (suggested) |
|---|---|---|
| Monomorphization and termination | §1 | Construct recursive generic instantiation cases and confirm `LI-TYPE-0070` with queryable limits; confirm exceeding limits does not exhaust memory. |
| Cross-package generic checking | §1 | Build defining and using packages separately and confirm the using package does not depend on use-site type inference. |
| Orphan rule and overlap | §2.2 | Negative cases hit `LI-TRAIT-0001` and `LI-TRAIT-0002`, including cases where overlap cannot be ruled out. |
| Object safety and dispatch | §2.3 | Check that `dyn Trait` is not implicitly boxed; direct vtable passing across FFI is rejected. |
| Declarative macros | §3 | Test metavariable kinds, nested repetition, hygiene, expression-position restriction, and default expansion limits. |
| Procedural-macro sandbox and auditing | §4 | Run procedural macros in a restricted process; verify default capabilities, termination on resource limits, protocol-version rejection, audit records, and no partial artifacts on failure. |
| CTFE boundaries | §5 | Test allowed/forbidden operations, default resource limits, invalid-value rejection, and floating-point rounding consistent with the target runtime. |
| Disabling compile-time execution | §7 | Use `--no-build-script` or permission-denial configuration and confirm dependent packages fail with a clear diagnostic rather than silently degrading. |

### 9.2 Acceptance check script

```sh
python3 - <<'PY'
import re, sys
en = open('docs/language/07-generics-traits-macros.en.md', encoding='utf-8').read()
zh = open('docs/language/07-generics-traits-macros.zh-CN.md', encoding='utf-8').read()
def ids(t, p):
    return sorted(set(re.findall(p + r'-\d+', t)))
def heads(t):
    d, f = [], False
    for l in t.splitlines():
        if l.startswith('```'):
            f = not f
            continue
        if not f:
            m = re.match(r'^(#{1,6})\s', l)
            if m:
                d.append(len(m.group(1)))
    return d
rc = 'REQ-GEN'
ac = 'AC-GEN'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 11
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
