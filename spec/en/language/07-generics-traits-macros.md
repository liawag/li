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

## 1. Generics and Monomorphization

- li uses **monomorphization** by default: one specialized copy of code is generated per concrete generic argument combination; no runtime type erasure or implicit vtables are introduced.
- Generic function/impl bodies are syntax-, type-, and borrow-checked in the **defining package**; use from another package relies only on signatures, bounds, and checked body representations in package metadata (see the metadata format in `manifest/lockfile.md`). A generic body **MUST NOT** depend on type inference at the use site.
- Each monomorphized argument combination is code-generated in the **using package** unless the defining package pre-instantiates it with `@instantiate(T1, T2, ...)`; `@instantiate` only affects code placement and deduplication, never semantics.
- Monomorphization **MUST** terminate: recursive generic instantiation whose type size or depth exceeds implementation limits is `LI-TYPE-0070`; implementation limits **MUST** be declared in the target description and queryable. The compiler **MUST NOT** consume memory without bound due to generic recursion.
- Symbol mangling uses the versioned stable rules (see 08 §3); the same concrete instance **MUST** get the same symbol in every compilation unit to support cross-package inlining and incremental caching.
- Query cache keys include generic arguments, target configuration, inlining settings, and codegen-affecting options; cached results **MUST** be reproducible (see 11).

## 2. Traits, Implementations, and Coherence

### 2.1 Definition and Implementation

- A `trait` defines associated types, associated constants, and function signatures and may provide default method bodies; default bodies are checked under the defining package's bounds.
- `impl Trait for Type` implements a trait; an inherent `impl Type` provides inherent methods. Trait impls **MUST NOT** write visibility; inherent impl members **MUST** write visibility (see 02 §2.3).
- Trait bounds may appear on generic parameters, `where` clauses, `dyn Trait`, and `impl Trait`; supertrait bounds are declared after `:` or in `where`.
- `?Sized` relaxes only `Sized`; other `?Trait` bounds are not supported in 0.1.0 (`LI-TYPE-0071`).
- **No** specialization, negative impls, or automatic derives beyond the built-in set; `@derive` expands only to a fixed compiler built-in implementation set and executes no user code.

### 2.2 Coherence

- **Orphan rule**: `impl Trait for Type` is legal if and only if the trait is defined in the current package or some nominal type in `Type` is defined in the current package; generic parameter positions obey the uncovered-parameter rule — if neither trait nor type is local, no type parameter not covered by a local type may appear (`LI-TRAIT-0001`).
- **Overlap check**: no two impls that could both apply **MUST** overlap (`LI-TRAIT-0002`). The check is based on satisfiability of bounds and first-order unification of type constructors; when overlap cannot be ruled out, it is rejected as overlapping.
- The orphan rule and overlap check rely only on impls visible in the package and dependency metadata; the compiler **MUST NOT** depend on link order or undeclared impls.
- Auto trait implementations (`Send`, `Sync`, etc.) follow 03 §9; manual implementations **MUST** be `unsafe impl` and count in audit statistics.

### 2.3 Dispatch and Object Safety

- Static dispatch: generic bounds are solved at compile time and call sites directly call monomorphic instances.
- Dynamic dispatch: `dyn Trait` calls through an explicit vtable; object-safety rules are in 03 §10. `dyn` **MUST NOT** be boxed implicitly; heap allocation must be chosen explicitly by the caller (e.g. `Box<dyn Trait>`).
- Vtable layout is an **opaque implementation detail**, stable only within one process and compiler version; trait objects **MUST NOT** cross FFI directly and must go through an explicit external interface description (see 08).
- Associated type projections normalize during constraint solving; failure to normalize uniquely is `LI-TYPE-0031`.

## 3. Declarative Macros

- A declarative macro is defined as `macro Name { (pattern) => { expansion }; ... }`; invocations are `path!(tokens)`, `path![tokens]`, or `path!{tokens}`. In 0.1.0 macro invocations are allowed only in **expression position** (see 02 §5); invocations in type/pattern/item position are out of scope for 0.1.0 (`LI-MACRO-0004`).
- Metavariable kinds: `ident`, `expr`, `ty`, `pat`, `path`, `item`, `stmt`, `literal`, `block`, `tt`, `lifetime`. `tt` matches one balanced token tree; other kinds parse the corresponding nonterminal of 02.
- Repetition: `$( ... ) sep *`, `$( ... ) sep +`, `$( ... ) sep ?`; the separator `sep` may be any punctuation token, and omitting it means no separator. Nested repetition **MUST** be supported; a metavariable must occur at consistent repetition depths (otherwise `LI-MACRO-0002`).
- Macro expansion is **hygienic**: local identifiers bound at the definition site are not captured by call-site identifiers; identifiers newly introduced by the template are renamed per expansion; identifiers passed from the call site keep their call-site resolution.
- Expansion order is outside-in and left-to-right; an invocation **MUST** expand to a complete expression within finitely many steps, otherwise `LI-MACRO-0001`. Default recursion/expansion limits are 128 levels and 1,000,000 expanded nodes, adjustable by build options and recorded in provenance.
- Expansion results **MUST** parse as expressions and pass later type checking; errors from expansion are attributed to both the invocation site and the expansion fragment (see the diagnostics specification).
- Macros **MUST NOT** perform IO or access the filesystem, network, or environment at expansion time; when such capabilities are needed, the explicit procedural-macro channel (§4) must be used.

## 4. Procedural Macros (Explicit, Optional, Non-VM Sandbox)

- Procedural macros are an **explicitly disabled-by-default** optional layer, used only when the package manifest declares `proc-macro = true` and the dependent caller explicitly enables the `proc-macro` feature. The core language, the standard library, and normal build paths **MUST NOT** depend on procedural macros.
- Procedural macros are written in li and compiled to a native executable/dynamic library with a versioned interface (self-built ABI, see 08), loaded and executed by the compiler in a **separate restricted native process**; the compiler proper **MUST NOT** map procedural macros into its own address space.
- **Non-VM isolation**: the host process exposes only a versioned token-stream channel; the procedural-macro process has no filesystem, network, process-spawn, or environment access by default and holds only capabilities explicitly granted by the caller per `spec/permissions/`; resource limits (CPU time, wall time, memory, output size) **MUST** be enforced, and exceeding them terminates the process with a diagnostic. Isolation **MUST NOT** use a VM or bytecode virtual machine.
- Input/output protocol: the compiler sends a UTF-8 typed token stream (with a span mapping table) to the procedural macro, which returns a token stream and optional diagnostics; the protocol version **MUST** be negotiated before invocation, and an incompatible version is `LI-PROC-0001`.
- Procedural macros **MUST NOT** add new attribute syntax (see 01 §8, 02 §8); function-like procedural macros are invoked as `pkg::name!(...)`, and derive-style procedural macros may only be used for `@derive` names explicitly listed in the manifest. Attribute or derive results must pass the compiler's subsequent parsing and checks.
- Every procedural-macro invocation **MUST** be recorded in auditing and build provenance: macro identity, binary hash, protocol version, granted capabilities, resource usage, and cache hit or miss.
- Procedural-macro cache keys include the macro binary hash, input token stream, caller package version, capability set, and protocol version; macros declared nondeterministic **MUST NOT** hit the cache (`LI-PROC-0002`).
- Procedural-macro failure (crash, timeout, protocol error, invalid returned token stream) is a compile error (`LI-PROC-0003`) and **MUST NOT** corrupt the compiler process or produce partial output artifacts.

## 5. Compile-Time Evaluation (CTFE)

- `const fn` and constant expressions are evaluated at compile time per the allowed forms of 02 §7; CTFE is the compiler's internal interpreter and generates no runnable target code, constituting no delivered VM.
- Allowed operations: scalar arithmetic (overflow per 09 checked/wrapping/saturating rules), bitwise operations, comparisons, control flow, tuple/array/struct/enum construction and field access, `const fn` calls, `if`/`match`, loops, and references to immutable data.
- Forbidden operations: IO, FFI, `unsafe`, access to `static mut`, address-dependent operations, bit-reinterpreting floats, dynamic dispatch through trait objects, and procedural-macro calls (`LI-CTFE-0002`).
- Resource limits (defaults): 1,000,000 steps, 64 MiB memory, recursion depth 1024; adjustable per build profile and recorded in provenance. Exceeding them is `LI-CTFE-0001` and **MUST NOT** crash or cause undefined behavior in the compiler.
- Reading uninitialized memory, out-of-bounds indexing, invalid enum discriminants, and invalid `bool`/`char` encodings are compile errors in CTFE (`LI-CTFE-0003`/`0004`); the compiler **MUST NOT** write invalid values into the final binary.
- Floating-point constant evaluation must use the same rounding mode and semantics as the target runtime; expressions whose CTFE and runtime results could differ (e.g. operations depending on rounding mode) **MUST** produce the same IEEE 754-mandated result on both sides, otherwise it is a compiler defect.
- Evaluation results enter the query cache; when a constant value is part of a type (array length, `const` generic argument), its canonical representation enters cache keys and symbol mangling.

## 6. Partial Evaluation and Compile-Time Code Generation

- Partial evaluation is an explicitly optional optimization: known constant inputs are evaluated and specialized at compile time without changing language semantics; it **MUST NOT** run when equivalence cannot be proven.
- Partial evaluation shares CTFE's resource limits and forbidden-operation list; a limit on emitted code size is controlled by the build profile.
- Generic monomorphization, `@instantiate`, inlining, and partial evaluation **MUST** satisfy: the same program under the same build configuration produces deterministic, reproducible artifacts; nondeterministic sources (time, randomness, environment) are never available at compile time.

## 7. Errors and Diagnostics

- Generic/bound/coherence errors use `LI-TYPE-*` and `LI-TRAIT-*`; declarative macros `LI-MACRO-*`; procedural macros `LI-PROC-*`; compile-time evaluation `LI-CTFE-*`; see the registry in `spec/diagnostics/codes.md`.
- All compile-time execution (CTFE and procedural macros) must be fully disableable via `--no-build-script` / permission-denial configuration; packages depending on it then fail with a clear diagnostic rather than silently degrading.
