---
title: Error Handling, Panic, and Allocation Failure
document_id: LI-SPEC-LANG-060
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# 06 Error Handling, Panic, and Allocation Failure

English | [简体中文](06-errors.zh-CN.md)

## 1. Purpose and Non-Goals

This document specifies li's error-handling model: return-value propagation of recoverable errors via `Option`/`Result` and `?` by default; `panic` as controlled failure on broken invariants with `abort`/`unwind` policies; explicit optional local exceptions (`exception`/`throws`/`throw`/`try`/`catch`) and their enabling conditions; allocation-failure policies and fallible allocation APIs; and stable error codes and diagnostic conventions.

- **Scope**: type constraints and diagnostics of `Option`/`Result` and `?`, panic payloads and policies, `catch_unwind` and boundary rules, declaration/signature/throwing/catching and unwind safety of local exceptions, allocation-failure behavior, and error-code categories and cross-version stability.
- **Non-goals**: the complete API list of standard library error types and message-catalog format (frozen by standard library/diagnostic specifications), concrete unwinding runtime or backtrace-symbolization algorithms (only behavior and self-built requirements are specified), byte-level stack-unwinding implementation (see backend specifications), and design guidelines for error types outside `std`.

This document is intended for compiler semantic-checking and code-generation implementers, runtime and standard library developers, FFI binding-generator authors, script/application language users, and specification reviewers. §1–§5 are normative clauses; the abstract, scope, audience guide, terminology table, blocks marked "Note (informative)", and the verification and relations sections at the end are informative. Chaining and error-propagation examples use English spellings and illustrate semantics only.

- **REQ-ERR-01**: The normative requirements of this document are the items carrying `REQ-`, `ERR-`, or `BENCH-` identifiers in §3–§8; examples and "Note (non-normative)" blocks add no requirements.
- **REQ-ERR-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

This document uses the RFC 2119-style terms defined by `AGENTS.md` R9. Terminology follows `docs/glossary/`; the other-language form is given at first use. Key terms:

| English | 中文 | Meaning |
|---|---|---|
| recoverable error | 可恢复错误 | Error the caller can handle through return values or explicit control flow |
| panic | 终止 | Controlled failure when an unrecoverable invariant is broken; default `panic=abort` |
| unwinding | 展开 | Mechanism by which panic or exceptions propagate up the call stack running destructors; off by default, explicitly enabled |
| local exception | 局部异常 | Explicit optional, typed local error propagation available only when the `exceptions` feature is enabled |
| allocation failure | 分配失败 | State in which the allocator cannot satisfy an allocation request; split into infallible and fallible API paths |

> **Note (informative):** "Local" means exceptions propagate by type only between functions with the feature enabled and `throws` declared, not as a general mechanism across processes or FFI boundaries; panic and local exceptions share the unwinding runtime but have separate semantics.

### 2.2 Related Specifications

| Specification | Relation |
|---|---|
| [02 Syntax and Grammar](02-grammar.en.md) | Defines grammar of `throws`, `throw`, `try`/`catch`, and `exception` |
| [03 Type System](03-types.en.md) | Defines `Result`/`Option`, error types, and `From` bounds |
| [04 Ownership, Borrowing, and the Memory Model](04-memory.en.md) | Defines destruction, `Drop`, `unsafe`, and allocator policies |
| [05 Concurrency and Atomics](05-concurrency.en.md) | Defines task-boundary panic propagation and executor relations |
| [08 FFI and ABI](08-ffi.en.md) | Defines FFI boundary unwinding rules and `@abort_on_unwind` |
| [09 Numerics and Text](09-numerics-strings.en.md) | Defines panic triggers such as integer overflow and division by zero |
| [10 Modules and Entry Points](10-modules-entry.en.md) | Defines entry `main` declaring `throws` and uncaught-exception exit behavior |
| [Diagnostic Code Registry](../diagnostics/codes.en.md) | Defines `LI-ERR-*`, `LI-PANIC-*`, `LI-MEM-*`, `LI-FFI-*`, `LI-TARGET-*`, and `LI-LINT-*` error codes |
| [Exit Gates](../gates/README.md) | Specifies error-handling and minimum-device acceptance requirements per milestone |
| [Glossary](../glossary/README.md) | Authoritative definitions of terms used here |

## 3. Interface Contract

This chapter is the interface contract. Each subsection is one numbered clause `REQ-ERR-NN`; identifiers correspond one-to-one with the Chinese version. The tables, code blocks, and rule lists inside a subsection belong to that clause.

### 3.1 Default Model: `Option`, `Result`, and `?` (REQ-ERR-10, formerly §1)

- `Option<T>` (`Some(T)` / `None`) and `Result<T, E>` (`Ok(T)` / `Err(E)`) are defined in `core` and need neither heap nor runtime. All recoverable errors propagate through return values by default, at zero cost.
- The postfix `?` operator:
  - On `Result<T, E>`: on `Err(e)` it returns `Err(From::from(e))` early; the enclosing function must therefore return `Result<_, F>` with `F: From<E>`.
  - On `Option<T>`: on `None` it returns `None` early; the enclosing function must return `Option<_>`.
  - The two uses cannot be mixed in one function return type; mixing requires explicit conversion (`ok_or`, `ok_or_else`, etc.).
- Discarding a `Result`/`Option` value in expression position triggers `LI-LINT-0003` (warning by default; `@deny(unused_must_use)` upgrades it to an error). No implicit error propagation exists beyond `?`: no implicit exceptions and no implicit `From` conversions.
- Error types **SHOULD** implement the `std` `Error` trait and provide stable diagnostic information; cross-library errors convert through explicit `From` implementations.

> **Note (informative):** Conversion of `?` on `Result` through `From::from(e)` is visible in the type bound; the `Option` branch performs no `From` conversion, so the two uses cannot be unified automatically by the enclosing return type alone.

### 3.2 `panic` (REQ-ERR-11, formerly §2)

- **Triggers**: the `panic!` macro (standard library, with Chinese and English names); standard library runtime checks (integer overflow/division by zero per `09-numerics-strings`, out-of-bounds indexing, `unwrap()` on `None`/`Err`, `RefCell` borrow conflicts, `unreachable!`, a failing `let else`, etc.).
- **Panic payload**: a stable panic code (`LI-PANIC-*`) plus a typed payload (`&'static str`, a formatted message, or `Box<dyn Any + Send>`). The stable code must always be retrievable; human-readable text is selected from the bilingual message catalog for the active language, and tests and tools **MUST NOT** depend on localized text, only on stable codes and structured data.
- **Default policy `panic=abort`**: no unwinding runtime is linked; on panic the runtime first writes a diagnostic to standard error (stable code + localized text + location, where capabilities allow), then aborts the process (or traps per the target definition). Destructors do **not** run. There are no unwind tables in the core language or minimal runtime.
- **Explicit policy `panic=unwind`**: must be written explicitly into the build profile, and the toolchain links the self-built unwinding runtime; the stack unwinds running destructors per `04-memory` §1.2; `catch_unwind` is available; panic hooks (`set_hook`) and backtraces (the `li_backtrace` environment variable or a build option) are provided by the standard library, with self-built symbolization and backtrace implementation. A second panic inside a destructor during unwinding aborts immediately.
- **Bare metal/real-time**: `panic=abort` is forced; a profile requiring `unwind=true` is a compile error on such targets (`LI-TARGET-0003`). `catch_unwind` does not exist under `panic=abort`.
- **`catch_unwind(f) -> Result<T, Box<dyn Any + Send>>`**: exists only under `panic=unwind`; parameter `f: FnOnce() -> T + UnwindSafe`; `AssertUnwindSafe` asserts it explicitly. `catch_unwind` catches only panics, **not** local exceptions; `catch` catches only local exceptions, **not** panics.
- **Boundary rules (hard)**: panics **MUST NOT** unwind across FFI boundaries, task boundaries, thread boundaries, or bare-metal entries. Unwinding across FFI is undefined behavior and the compiler **MUST** reject it with a compile error where decidable: for an exported function with an external ABI such as `extern "C"`, if its body has a path that may unwind to the boundary and is neither fully caught with `catch_unwind` nor annotated `@abort_on_unwind`, compilation fails (`LI-FFI-0020`). `@abort_on_unwind` makes aborting at the boundary defined behavior (diagnose, then abort). When li calls an external C/C++ function, the external function must not let exceptions cross li stack frames; this belongs to the FFI contract and is recorded by binding generators.
- Diagnostics and observability: panic diagnostics include the stable code, location, and optional call backtrace; backtraces under `panic=abort` rely on self-built frame-pointer/unwind-table metadata and are emitted where capabilities allow.

> **Note (informative):** Separating stable codes from localized text lets automated tests and tools assert failure causes independently of locale; the difference between `panic=abort` and `panic=unwind` is whether the unwinding runtime is linked and destructors run, not the panic code itself.

### 3.3 Local Exceptions (Explicit, Optional) (REQ-ERR-12, formerly §3)

Local exceptions serve recoverable control flow in scripts and application layers; they are an **explicitly enabled** feature and never change the default model.

- **Enabling**: build profile `unwind=true` **and** the package feature `exceptions` in the manifest. Under `panic=abort`, on bare-metal/real-time targets, or in packages without the feature, `exception`, `throws`, `throw`, and `try`/`catch` are all compile errors (`LI-ERR-0001`).
- **Declaration**: `exception Name : Bounds;` declares a zero-sized nominal type that automatically implements the built-in `Exception` trait; exceptions carrying data use ordinary structs/enums with an explicit `impl Exception for MyError {}`. `Exception` is a safe trait (blanket implementation allowed), not an `unsafe trait`.
- **Function signature**: `fn f() throws E` means the function may throw values of type `E: Exception`. `throws` is part of the signature and enters the type system and query cache keys. A function without a `throws` declaration must not contain calls that may throw unless fully handled by `try`/`catch`.
- **Throwing and catching**:
  - In `throw e`, the type of `e` **MUST** be exactly the enclosing function's `throws` type `E`; to change type write `throw e.into()` explicitly.
  - `try { A } catch e: T1 { B } catch e { C }`: type-directed matching in written order; the first matching type catches, unmatched exceptions keep propagating. A `catch` binding takes the exception by value; every `catch` block must have the same type as the `try` block (or diverge with `!`).
  - With no matching `catch`, the exception propagates outward, so the enclosing function must declare a compatible `throws`; the `try` expression as a whole may still throw.
  - Exceptions are raised only explicitly by `throw`; the standard library and runtime **MUST NOT** throw exceptions implicitly.
- **Relation to panic**: both share the same self-built unwinding runtime and destructor rules, but their semantics are separate: panic means a broken invariant with no recovery guarantee; exceptions are typed local error propagation. Neither catches the other, and neither may unwind across FFI, task, or thread boundaries.
- **Entry points**: `main` may declare `throws E`; when an uncaught exception reaches the entry, the platform adapter prints a stable diagnostic code and exits with a non-zero status (see `10-modules-entry`).
- **Exception safety**: destructors must preserve invariants during unwinding (throwing or panicking again in a destructor aborts).

> **Note (informative):** Because `throws` enters query cache keys, changing a throw type affects cross-package checking of signatures that depend on it; type-directed exception matching performs no implicit conversion, and a type mismatch continues propagation outward.

### 3.4 Allocation Failure (REQ-ERR-13, formerly §4)

- Default policy: an infallible allocation API that fails aborts (`LI-MEM-0001` diagnostic), without unwinding and without returning.
- Fallible APIs: `try_alloc`, `try_reserve`, `try_push`, etc. explicitly return `Result<_, AllocError>`; `AllocError` implements `Error`. After a failed allocation, fallible paths must preserve container and data-structure invariants so callers can continue or diagnose.
- The build profile may set `alloc_error = "abort" | "panic"`; `panic` degrades to abort when `unwind=false`. The setting enters the lockfile and build provenance. When the global allocator is disabled on bare metal, infallible allocation APIs do not exist (`LI-MEM-0020`) and fallible APIs, explicit allocators, or arenas must be used.
- Allocation failure inside the compiler and toolchain itself must be recoverable with a clear diagnostic rather than a direct `abort` (see the minimum-device gate in `docs/gates/`).

> **Note (informative):** Allocation failure has two independent paths: the failure policy of infallible APIs is set by the build profile, while fallible APIs return failure to the caller. Preserving container and data-structure invariants is a precondition for callers to continue running or diagnosing after allocation failure.

## 4. Process

This chapter describes the process for applying this specification and adds no semantic rules.

1. Check error types and `?` conversion rules.
2. Select the panic strategy (unwind or abort) and check propagation boundaries.
3. Check enablement conditions for local exceptions and `throw`/`throws` type matching.
4. Check availability of the allocation-failure hook and emit diagnostics.

- **REQ-ERR-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-ERR-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

### 5.1 Diagnostics and Conventions (ERR-ERR-01, formerly §5)

- Error code categories: `LI-ERR-*` (exceptions feature and throwing rules), `LI-PANIC-*` (runtime panic codes), `LI-MEM-*` (allocation and memory), `LI-FFI-*` (boundary rules); registry in `docs/diagnostics/codes.en.md`.
- Error types and panic codes are stable across versions; new codes are only added, never altered. Error message text may be localized; stable codes and structured fields are immutable.
- Recoverable errors **SHOULD** use `Result`; panic is reserved for broken invariants, programming errors, or explicit assertion failures. Library APIs must not design recoverable errors as panics.

> **Note (informative):** The add-only rule for error codes lets cross-version tools and tests match diagnostics stably; localized text is not an interface contract.

## 6. Permissions

This module defines no runtime capabilities and adds no permission kinds.

- **REQ-ERR-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Paired clauses and headings | Clause ID sets equal across languages; heading depth sequences identical | Run the check script in §9 | All documents | Exact counts; any miss fails | Any mismatch fails the gate |
| Error-code citations | Every cited code is registered | Run the check script in §9 | All error codes | Exact counts | Any unregistered code fails the gate |
| Performance thresholds | None in this document | Given by `BENCH-*` clauses of the [benchmark specification](../benchmarks/README.md) | Per benchmark spec | Per benchmark spec | Unmeasured claims MUST NOT be reported as passing |

- **BENCH-ERR-01**: This document has 9 clauses and 4 contract subsections; the counts **MUST** be equal in both languages. Measured by the §9 script over all documents; fallback is failure on unequal counts.

## 8. Compatibility and Versions

- This document is frozen at M0 (`spec_version: 0.1.0`, status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-ERR-80**: Version changes **MUST** record evidence per the [gate specification](../gates/README.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-ERR-01 | Automated script | Run the §9 script to compare clause IDs, acceptance-case IDs, and heading depth sequences across languages | Prints `ok=True` |
| AC-ERR-02 | Explicit test item | Runtime cases exist for `?` conversion, panic propagation, disabled local exceptions (`LI-ERR-0001`), and the allocation-failure hook | All cases pass with no unexpected failure |
| AC-ERR-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Verification focus

The following are acceptance focus points (informative):

1. Both `Result` and `Option` uses of `?` and their mixing restriction must have positive and negative cases; discarding a `Result`/`Option` value must trigger `LI-LINT-0003` and upgrade to an error under `@deny(unused_must_use)`.
2. Destructor behavior, `catch_unwind` availability, and abort on a second panic under `panic=abort` and `panic=unwind` must be verified separately; requiring `unwind=true` on bare-metal/real-time targets must hit `LI-TARGET-0003`.
3. Panic boundary rules must be verified: exported functions that may unwind to an external ABI boundary without full catching or `@abort_on_unwind` must hit `LI-FFI-0020`; `catch_unwind` and `catch` must not catch each other.
4. Local exceptions when not enabled (`panic=abort`, bare metal/real time, or missing the `exceptions` feature) must hit `LI-ERR-0001`; `throw` type must match the `throws` type exactly; `catch` block type constraints and matching order must be verified.
5. Infallible allocation failure must hit `LI-MEM-0001`; targets without a global allocator must hit `LI-MEM-0020`; fallible paths must preserve container invariants; compiler self-allocation failure on the minimum device line must be recoverable with diagnostics.
6. Stable codes and structured diagnostic fields must remain unchanged across locale switches.

### 9.2 Acceptance check script

```sh
python3 - <<'PY'
import re, sys
en = open('docs/language/06-errors.en.md', encoding='utf-8').read()
zh = open('docs/language/06-errors.zh-CN.md', encoding='utf-8').read()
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
rc = 'REQ-ERR'
ac = 'AC-ERR'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 9
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
