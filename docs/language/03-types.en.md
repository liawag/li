---
title: Type System
document_id: LI-SPEC-LANG-030
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# 03 Type System

English | [简体中文](03-types.zh-CN.md)

## 1. Purpose and Non-Goals

This document specifies the static semantics of li's type system: classification and representation of types, semantics of primitive and composite types, type inference, generics and bounds, implicit coercions, variance, unsized types and `Sized`, validity invariants and auto traits, object safety, exhaustiveness and well-formedness, and the boundary between default and stable layout. The type system is the static-checking contract the compiler must satisfy before code generation.

- **Scope**: forms and equivalence of types, legality constraints on values and types, specified outcomes of inference and constraint solving, the implicit conversion list, the sole source of variance, `dyn` object-safety conditions, `match` exhaustiveness, and attribution of behavior to stable error codes.
- **Non-goals**: concrete type-checking algorithms or constraint-solver implementation (the specification requires only outcomes and decision properties, see §5), value-level arithmetic semantics and overflow rules (see `09-numerics-strings`), ownership and borrow-checking rules (see `04-memory`), byte-level ABI layout details (see `08-ffi`), and the complete API list of standard library types (frozen by the corresponding milestones).

This document is intended for type-checker and borrow-checker implementers, code-generation backend authors, static-analysis and IDE tool authors, and language specification reviewers. §1–§12 are normative clauses; the abstract, scope, audience guide, terminology table, blocks marked "Note (informative)", and the verification and relations sections at the end are informative. Positions where types may appear and their grammar are in `02-grammar` §3.

- **REQ-TYPE-01**: The normative requirements of this document are the items carrying `REQ-`, `ERR-`, or `BENCH-` identifiers in §3–§8; examples and "Note (non-normative)" blocks add no requirements.
- **REQ-TYPE-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

This document uses the RFC 2119-style terms defined by `AGENTS.md` R9. Terminology follows `docs/glossary/`; the other-language form is given at first use. Key terms:

| English | 中文 | Meaning |
|---|---|---|
| nominal type | 名义类型 | Type whose identity is determined by its declaration, with no structural equivalence |
| coercion | 强制转换 | Implicit type conversion permitted in the safe region; complete list in §6 |
| variance | 变型 | Subtyping rule for type/lifetime parameters within a generic constructor |
| dynamically sized type (DST) | 未定长类型 | Type of unknown size at compile time, usable only through pointers or references |
| auto trait | 自动 trait | Marker trait derived by the compiler from type structure, e.g. `Send`, `Sync` |
| object safety | 对象安全 | Qualification conditions for a trait to be usable as a `dyn Trait` type argument |

> **Note (informative):** "MUST" in this document constrains compiler behavior or program legality; constraints of the form "the compiler MUST NOT rely on ..." apply to optimizations and the backend, ensuring they use only semantics declared by the specification.

### 2.2 Related Specifications

| Specification | Relation |
|---|---|
| [01 Lexical Structure and Tokens](01-lexical.en.md) | Defines lexical forms of literals and identifiers used as type names |
| [02 Syntax and Grammar](02-grammar.en.md) | Defines grammar of types, generics, bounds, and patterns |
| [04 Ownership, Borrowing, and the Memory Model](04-memory.en.md) | Defines reference validity, aliasing, and lifetime rules |
| [05 Concurrency and Atomics](05-concurrency.en.md) | Defines the `Send`/`Sync` combination table and thread-boundary rules |
| [06 Error Handling, Panic, and Allocation Failure](06-errors.en.md) | Defines error types and return-type constraints such as `?` |
| [07 Generics, Traits, and Macros](07-generics-traits-macros.en.md) | Defines trait coherence, monomorphization, and macro expansion |
| [08 FFI and ABI](08-ffi.en.md) | Defines stable layout, ABI, and external symbol rules |
| [09 Numerics and Text](09-numerics-strings.en.md) | Defines arithmetic, conversions, strings, and features such as `@reflect` |
| [11 Target Configuration and Conditional Compilation](11-conditional-compilation.en.md) | Defines floating-point and target features |
| [Diagnostic Code Registry](../diagnostics/codes.en.md) | Defines `LI-TYPE-*`, `LI-FFI-*`, and `LI-LINT-*` error codes |
| [Glossary](../glossary/README.md) | Authoritative definitions of terms used here |
| [Exit Gates](../gates/README.md) | Specifies milestone acceptance requirements for type checking |

## 3. Interface Contract

This chapter is the interface contract. Each subsection is one numbered clause `REQ-TYPE-NN`; identifiers correspond one-to-one with the Chinese version. The tables, code blocks, and rule lists inside a subsection belong to that clause.

### 3.1 Kinds of Types (REQ-TYPE-10, formerly §1)

| Kind | Forms |
|---|---|
| Primitive | `()`, `!`, `bool`, `i8` `i16` `i32` `i64` `i128`, `isize`, `u8` `u16` `u32` `u64` `u128`, `usize`, `f16` `f32` `f64` `f128`, `char`, `str` (unsized) |
| Composite | Tuples `(T, U, ...)`, arrays `[T; N]`, slices `[T]`, shared references `&'a T`, mutable references `&'a mut T`, raw pointers `*const T` / `*mut T`, function pointers `[extern "ABI"] fn(Args...) -> R`, closure types (anonymous, one type per closure expression) |
| Nominal | Structs, enums, unions, trait objects `dyn Trait + Auto + 'a`, opaque types `impl Trait`, associated type projections `<T as Trait>::Item` |
| Parameters | Type parameter `T`, const parameter `const N: T`, `Self`, inferred placeholder `_` (expression/local bindings only) |

- `()` is the zero-element tuple; `(T)` is parenthesized `T`, and a one-element tuple is written `(T,)`.
- Literal types (integers, floats) do not exist as separate types; literals take the target type directly (see `01-lexical`, `09-numerics-strings`).
- User-defined types have no structural equivalence: type aliases are fully transparent; structs, enums, unions, and newtypes are distinct nominal types; `@repr(transparent)` changes the ABI only, not the type.

> **Note (informative):** `(T)` is not a one-element tuple; `(T,)` is. Type aliases resolve to the aliased type after type checking, whereas a newtype struct remains a distinct nominal type even if its layout and field type are identical.

### 3.2 Semantics of Primitive Types (REQ-TYPE-11, formerly §2)

- **Integers**: two's complement, widths 8/16/32/64/128; `isize`/`usize` have the target pointer width (declared by the target description, at least 16 bits). No implicit integer promotion, truncation, or sign conversion; all arithmetic/conversion rules are in `09-numerics-strings`.
- **`bool`**: the only valid values are `false` (0x00) and `true` (0x01); any other encoding is invalid. 1 byte. `bool` never converts implicitly to or from integers.
- **`char`**: one Unicode scalar value (`0x0000`–`0xD7FF`, `0xE000`–`0x10FFFF`); 4 bytes, compared by value; no implicit conversions with `u32`; integer conversion requires explicit `as`.
- **`str`**: unsized UTF-8 text slice whose byte length comes from its storage; indexing, slicing, and comparison rules are in `09-numerics-strings`. `str` appears only behind a reference, in `Box`, or as a trailing field.
- **Floats**: `f16`, `f32`, `f64`, `f128` correspond to IEEE 754 binary16/32/64/128; strict IEEE 754 by default (no algebraic reassociation, no NaN assumptions). `f16`/`f128` and software floating point depend on target features (see `11-conditional-compilation`); using such a type without them is a compile error.
- **`!`**: the no-value type, coercible to any type; diverging expressions (`return`, `break`, `continue`, `throw`, infinite `loop`) have this type.
- **`()`**: the only value `()`. A statement expression of type `()` without `;` discards its value.

> **Note (informative):** The bit representations of `bool` and `char` are part of the validity invariants (§9); violating them cannot happen in the safe region, and producing an invalid encoding in `unsafe` is UB.

### 3.3 Composite Types (REQ-TYPE-12, formerly §3)

- **Tuples**: fields are accessed by position (`t.0`) and the arity is fixed in the type; tuple types are covariant in their elements.
- **Arrays `[T; N]`**: `N` is a `usize` constant expression; `N` is evaluated when the type is defined and is part of the type; length mismatch is a type error.
- **Slices `[T]`**: unsized; usable only through references `&[T]`, `&mut [T]`, or pointer types that support unsized pointees.
- **References**: `&'a T` and `&'a mut T` must be non-null, aligned, and point to a valid `T` for their lifetime; `&T` is `Copy`, `&mut T` is not; a mutable reference is exclusive. Validity, aliasing, and lifetime rules are in `04-memory`.
- **Raw pointers**: `*const T` and `*mut T` may be null or dangling; dereferencing, offsetting, and validating them all happen inside `unsafe`; rules in `04-memory` and `08-ffi`.
- **Function pointers**: `[extern "ABI"] fn(Args...) -> R`; omitting the ABI means the internal `"li"` ABI, valid within one process and not stable across compiler versions. `for<'a> fn(&'a T) -> &'a T` is the higher-ranked form. Function items and non-capturing closures coerce to function pointers.
- **Closure types**: each closure expression produces an anonymous nominal type implementing whichever of `Fn`/`FnMut`/`FnOnce` apply (determined by capture mode); closure types cannot be named and are used via generic `F: Fn(..)` or `impl Fn(..)`.

> **Note (informative):** The `"li"` ABI of a function pointer does not promise cross-compiler-version stability; use a defined ABI such as `extern "C"` for stable cross-version or cross-language calls (see `08-ffi`). Although anonymous, closure types still obey nominal-type rules: different closure expressions have different types.

### 3.4 Type Inference (REQ-TYPE-13, formerly §4)

- Inference is bidirectional and local to function bodies: signatures must be fully annotated (except `impl Trait` and elided lifetimes); function bodies may omit local types with `_`.
- Literal fallback: an unconstrained integer becomes `i32`, an unconstrained float becomes `f64`; a bare integer in an array-length or const-generic position becomes `usize`.
- Inference **MUST NOT** cross item boundaries or depend on another package's function bodies; cross-package results depend only on signatures and query caches.
- A type that cannot be uniquely determined is `LI-TYPE-0020`; `_` is not allowed in item signatures, struct fields, or constant/static types (`LI-TYPE-0021`).
- Constants and statics **MUST** have explicit types; `let` bindings may omit them.

> **Note (informative):** Locality of inference together with query cache keys guarantees that cross-package checking only needs signatures; changing a function body therefore does not change the type-checking result of a published interface.

### 3.5 Generics, Bounds, and Associated Types (REQ-TYPE-14, formerly §5)

- Type parameters `T`, lifetime parameters `'a`, const parameters `const N: T`; parameters are declared in `<>`, bounds follow the parameter or appear in a `where` clause.
- Every type parameter **MUST** satisfy `Sized` unless explicitly written `?Sized`; `?Sized` relaxes only `Sized`.
- Constraint solving is deterministic: expand supertrait closures; satisfied means accepted; ambiguity (multiple candidate impls) is `LI-TYPE-0030`; no candidate is `LI-TYPE-0031`. Results enter the query cache.
- Associated type projection `<T as Trait>::Item`; associated type bindings in generic arguments `T: Trait<Item = U>`; an associated type **MUST** be normalizable under the bounds (unique impl or binding).
- Const generic arguments are evaluated per `02-grammar` §7 and compared structurally; besides `const N: usize`, integer, boolean, character, and `&'static str` const parameters are allowed.
- `impl Trait`: in parameter position it is an anonymous generic parameter (callers may pass any satisfying type); in return position it is an opaque type (one concrete type per function). Opaque types automatically leak auto traits such as `Send`/`Sync`/`Unpin`; their identity is visible within the defining package and unnameable across packages.
- Higher-ranked bounds `for<'a> ...` are usable in `where` clauses and function-pointer/`Fn` bounds.

> **Note (informative):** Determinism of constraint solving requires the same input to yield the same result under the same toolchain version; the solver's search order is not specified, but "ambiguous" and "no candidate" must be distinguished by the error codes above.

### 3.6 Coercions (Implicit) (REQ-TYPE-15, formerly §6)

The safe region allows **only** the following implicit conversions; all others must be explicit (`as`, methods, `From`/`Into` calls).

1. Identity.
2. `&mut T` → `&T`.
3. `&T` → `*const T`; `&mut T` → `*mut T` or `*const T` (creating the raw pointer is safe; dereferencing needs `unsafe`).
4. Array `[T; N]` → slice `[T]` (unsizing only through pointer/reference positions: `&[T; N]` → `&[T]`, `&mut [T; N]` → `&mut [T]`, and likewise for raw pointers).
5. `T` → `dyn Trait + ...` (unsizing only through references/pointers: `&T` → `&dyn Trait`, `&mut T` → `&mut dyn Trait`, `*const T` → `*const dyn Trait`, and other pointers that explicitly support unsized pointees), with `T: Trait + 'a`; no boxing is performed.
6. Function items and non-capturing closures → function pointers with a compatible signature.
7. `!` → any type.
8. An opaque `impl Trait` participates in conversions as its hidden type inside the defining package; across packages it is used only through its declared bounds.

**Absent**: implicit integer/float conversion, `bool`/`char`/integer interconversion, implicit `From`, implicit `Deref` coercion (write `*x`, `x.as_str()`, etc. explicitly), implicit conversion between `Option<T>` and nullable pointers, and implicit boxing of trait objects.

> **Note (informative):** Items 4 and 5 perform unsizing of pointers/references only, changing metadata without copying the pointee; unsizing of raw pointers remains restricted to pointer types that support unsized pointees (§8).

### 3.7 Variance (REQ-TYPE-16, formerly §7)

| Type constructor | In type parameters | In lifetimes |
|---|---|---|
| `&'a T`, `&'a mut T` | Covariant | Covariant in `'a` (`&mut` is invariant in `T`) |
| `*const T` | Covariant | — |
| `*mut T` | Invariant | — |
| `[T; N]`, `[T]`, `(T, U)`, tuples | Covariant | — |
| `fn(A) -> R` | Contravariant in `A`, covariant in `R` | — |
| `dyn Trait + 'a` | — | Covariant in `'a` |
| `Cell<T>`, `RefCell<T>`, `UnsafeCell<T>`, the `T` position of `&mut T` | Invariant | — |
| `Mutex<T>`, `RwLock<T>`, `Atomic*<T>` | Invariant | — |

Variance rules are the sole source of subtyping for the borrow checker; the compiler **MUST NOT** rely on variance not stated in this specification.

> **Note (informative):** The `&'a mut T` row means invariant in `T` and covariant in the lifetime `'a`, consistent with the parenthetical statement.

### 3.8 Unsized Types and `Sized` (REQ-TYPE-17, formerly §8)

- Unsized types (DSTs): `str`, `[T]`, `dyn Trait`, and structs whose last field is a DST.
- By default every type parameter is `Sized`; local variables, function parameters, return values, and non-trailing struct fields **MUST** be `Sized`.
- A struct's trailing field may be a DST; such a struct is itself unsized, usable only through pointers/references, and **MUST NOT** be an `@repr(C)`/`@repr(li-stable)` FFI type (`LI-FFI-0005`).
- Pointer types supporting unsized pointees: `&T`, `&mut T`, `*const T`, `*mut T`, plus standard library `Box<T>`, `Rc<T>`, `Arc<T>` (wide pointers); wide pointers such as `*const [T]` or `&dyn Trait` can only be produced by coercions and cannot be converted to or from a bare address without losing metadata.

> **Note (informative):** A wide pointer carries an address and metadata (length or vtable pointer); truncating it to a bare address loses metadata, hence the prohibition on conversions without an explicit metadata-preserving API.

### 3.9 Validity Invariants and Auto Traits (REQ-TYPE-18, formerly §9)

- Validity invariants: `bool` is 0 or 1; `char` is a valid scalar value; references are non-null, aligned, point to a valid value, and satisfy aliasing rules; `str` is valid UTF-8; enum discriminants belong to declared variants; function pointers are non-null; `NonZero*` is non-zero. Producing an invalid value via `unsafe` is UB.
- Auto traits: `Send`, `Sync`, `Unpin`, `Sized`, `UnwindSafe` (present when unwinding is enabled).
  - `Send`: the value may move across threads; `Sync`: `&T` may be shared across threads. Raw pointers are neither `Send` nor `Sync`; `Rc<T>` is neither `Send` nor `Sync`; `Arc<T>` is `Send + Sync` iff `T: Send + Sync`.
  - Structs/enums/tuples derive auto traits structurally; if a field does not satisfy, the whole does not. `dyn Trait` has only the auto trait bounds written explicitly (`dyn Trait + Send`).
  - Opaque `impl Trait` leaks the hidden type's auto traits.
  - Manual implementations of auto traits **MUST** be written `unsafe impl` (`Send`/`Sync`) and are responsible for preserving the invariants.
- Auto traits are compiler built-in traits declared as marker traits in `core`; users cannot redefine them.

> **Note (informative):** Validity invariants describe representation constraints values must always satisfy; safe code maintains them through the type system, while `unsafe` code must uphold them when constructing values. The concrete `Send`/`Sync` combination table is in `05-concurrency` §2.

### 3.10 Object Safety (`dyn` Compatibility) (REQ-TYPE-19, formerly §10)

A trait can be used as a `dyn Trait` type argument only when all of the following hold:

1. Every method (including supertrait methods) is either object-safe or carries `where Self: Sized` (the latter is excluded from the vtable).
2. No method signature mentions bare `Self` as a parameter or return type; the receiver is only `self`, `&self`, `&mut self`, `self: Pin<...>`, or another restricted form (except `Self: Sized` methods).
3. No method has its own type parameters or const generic parameters (lifetime parameters are allowed).
4. No associated constants are required (associated types are allowed); for each associated type the trait object must bind it (`dyn Trait<Item = T>`).
5. Supertraits are object-safe as well.

Violating any rule and attempting to construct `dyn Trait` is `LI-TYPE-0040`.

### 3.11 Exhaustiveness and Well-formedness (REQ-TYPE-20, formerly §11)

- `match` **MUST** be exhaustive over the matched type (`LI-TYPE-0050`): booleans need `true` and `false` or a wildcard; enums need all variants or a wildcard (cross-package `non_exhaustive` semantics follow the declaration); integer, character, and string literal patterns never exhaust on their own; guarded arms do not count toward exhaustiveness; reference/tuple/slice/struct patterns are checked recursively.
- An unreachable pattern arm triggers `LI-LINT-0002` (warning by default; `@deny(unreachable_pattern)` upgrades it to an error).
- Types must be well-formed: referenced lifetimes are in scope; generic arguments satisfy the bounds of the item used; the trait of a `dyn Trait` is object-safe; type arguments satisfy `Sized` unless the parameter is `?Sized`. Violations are `LI-TYPE-0060`.
- Type errors **MUST** be reported with stable error codes during analysis; the compiler **MUST NOT** proceed to code generation while type errors exist.

> **Note (informative):** Exhaustiveness is a combined syntactic and type-level property of pattern matching; guarded arms do not count toward exhaustiveness but still undergo reachability checking (`LI-LINT-0002`). "MUST NOT proceed to code generation" is a precondition on backend invocation.

### 3.12 Layout and ABI (REQ-TYPE-21, formerly §12)

The default layout is implementation-optimized (fields may be reordered, niche optimization and different enum representations may be used) and is **not** a stable interface. Only `@repr(C)`, `@repr(li-stable)`, `@repr(transparent)`, and FFI boundary types guarantee layout; rules are in `08-ffi` and `09-numerics-strings`.

## 4. Process

This chapter describes the process for applying this specification and adds no semantic rules.

1. Collect item signatures, generic parameters, and bounds.
2. Infer types, including `_` placeholders and integer-literal fallback.
3. Check implicit coercions (the §6 list) and solve bounds.
4. Check variance, object safety, exhaustiveness, and well-formedness.

- **REQ-TYPE-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-TYPE-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

This document introduces no error codes of its own. The codes cited in §3 are all registered in the [error-code registry](../diagnostics/codes.en.md); the registry is authoritative for their meaning:

`LI-FFI-0005`, `LI-LINT-0002`, `LI-TYPE-0020`, `LI-TYPE-0021`, `LI-TYPE-0030`, `LI-TYPE-0031`, `LI-TYPE-0040`, `LI-TYPE-0050`, `LI-TYPE-0060`

## 6. Permissions

This module defines no runtime capabilities and adds no permission kinds.

- **REQ-TYPE-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Paired clauses and headings | Clause ID sets equal across languages; heading depth sequences identical | Run the check script in §9 | All documents | Exact counts; any miss fails | Any mismatch fails the gate |
| Error-code citations | Every cited code is registered | Run the check script in §9 | All error codes | Exact counts | Any unregistered code fails the gate |
| Performance thresholds | None in this document | Given by `BENCH-*` clauses of the [benchmark specification](../benchmarks/README.md) | Per benchmark spec | Per benchmark spec | Unmeasured claims MUST NOT be reported as passing |

- **BENCH-TYPE-01**: This document has 17 clauses and 12 contract subsections; the counts **MUST** be equal in both languages. Measured by the §9 script over all documents; fallback is failure on unequal counts.

## 8. Compatibility and Versions

- This document is frozen at M0 (`spec_version: 0.1.0`, status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-TYPE-80**: Version changes **MUST** record evidence per the [gate specification](../gates/README.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-TYPE-01 | Automated script | Run the §9 script to compare clause IDs, acceptance-case IDs, and heading depth sequences across languages | Prints `ok=True` |
| AC-TYPE-02 | Explicit test item | Coercions in the §6 list are accepted and those outside it are rejected; negative cases for §10–§11 hit `LI-TYPE-0040` and `LI-TYPE-0050` | All cases pass with no unexpected failure |
| AC-TYPE-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Verification focus

The following are acceptance focus points (informative):

1. The implicit conversion list in §6 must be covered by positive and negative tests: conversions outside the list (such as `bool`/integer interconversion, implicit `Deref`, nullable-pointer/`Option` interconversion, and implicit boxing of trait objects) must be rejected.
2. Deterministic solving behavior in §5 must distinguish `LI-TYPE-0030` (ambiguity) from `LI-TYPE-0031` (no candidate); inference failure and illegal `_` positions must hit `LI-TYPE-0020` and `LI-TYPE-0021` respectively.
3. The object-safety conditions of §10 and the exhaustiveness, well-formedness, and reachability diagnostics of §11 must each have negative test cases hitting `LI-TYPE-0040`, `LI-TYPE-0050`, `LI-TYPE-0060`, and `LI-LINT-0002`.
4. The variance table must be the sole basis for borrow-checker subtyping; tests must not rely on variance not listed in the table.

### 9.2 Acceptance check script

```sh
python3 - <<'PY'
import re, sys
en = open('docs/language/03-types.en.md', encoding='utf-8').read()
zh = open('docs/language/03-types.zh-CN.md', encoding='utf-8').read()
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
rc = 'REQ-TYPE'
ac = 'AC-TYPE'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 17
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
