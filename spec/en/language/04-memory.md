---
title: Ownership, Borrowing, and the Memory Model
document_id: LI-SPEC-LANG-040
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# 04 Ownership, Borrowing, and the Memory Model

> Language edition: English | [简体中文](../../zh-CN/language/04-memory.md)

## Abstract

This document defines the default memory mode (`owned`) and the explicit optional memory modes (`gc`, `rc`, `arena`, `manual`). The default mode is the zero-cost Rust-style ownership and borrow-checking path and introduces no implicit RC/GC or runtime. Rules about releasing resources other than memory (files, locks, etc.) apply equally to types implementing `Drop`.

## Scope and Non-goals

- **Scope**: ownership and moves of values, partial moves and `Copy`, destruction and `Drop`, temporary lifetimes, borrow and lifetime rules, lifetime elision, interior mutability and self-reference, the `unsafe` boundary and audit statistics, optional memory modes, allocators and allocation failure, and the relation to formal verification.
- **Non-goals**: concrete borrow-checker algorithms or solving procedures (§2.2 specifies only observable behavior), the complete API of standard library containers (frozen by the standard library milestones), concurrent memory ordering and atomic operations (see `05-concurrency`), FFI layout and external interface contracts (see `08-ffi`), and overflow and rounding rules of numeric operations (see `09-numerics-strings`).

## Audience and Reading Guide

This document is intended for borrow-checker and drop-scheduling implementers, runtime and standard library developers, `unsafe` code auditors, and safety specification reviewers. §1–§7 are normative clauses; the abstract, scope, audience guide, terminology table, blocks marked "Note (informative)", and the verification and relations sections at the end are informative. Code examples use English spellings by default and illustrate semantics only.

## Terminology and Normative Conventions

This document uses the RFC 2119-style terms defined by `AGENTS.md` R9. Terminology follows `spec/glossary/`; the other-language form is given at first use. Key terms:

| English | 中文 | Meaning |
|---|---|---|
| ownership | 所有权 | Constraint that every value has exactly one owner responsible for dropping it at the proper place |
| move | 移动 | Transfer of ownership of a value from one place to another, leaving the source uninitialized |
| borrow | 借用 | Temporary access to a value without transferring ownership: shared `&T` or mutable `&mut T` |
| lifetime | 生命周期 | Static region in which a reference remains valid |
| interior mutability | 内部可变性 | Mutating data behind a shared reference through an explicit safe abstraction |
| undefined behavior (UB) | 未定义行为 | State in which program behavior is unconstrained by the specification; allowed only from `unsafe` contract violations |

> **Note (informative):** This document uses "place" for a storage entity that can be owned, borrowed, or moved, including local variables, fields, array elements, and temporaries; a "value" is the content stored in a place.

## 1. Ownership

### 1.1 Values, Places, and Moves

- Every value has exactly one owner; the owner may be a local variable, a struct/enum/union field, an array element, or a temporary.
- A **move** happens when passing by value, returning by value, assigning to a new place, extracting a non-`Copy` value from a field/index, or capturing by value in a closure. After a move the source place is uninitialized; reading, borrowing, or moving an uninitialized place again is `LI-OWN-0001`; assigning to the source reinitializes it.
- **Partial moves**: a single field of a struct/tuple may be moved; after a partial move the whole is unusable while the remaining unmoved fields stay individually usable until the whole is reinitialized. Types implementing `Drop` **MUST NOT** be partially moved (`LI-OWN-0002`).
- **`Copy`**: types explicitly declared with `@derive(Copy)` whose fields are all `Copy` (and which must implement `Clone`). Legal `Copy` types: integers, floats, `bool`, `char`, `()`, shared references `&T`, raw pointers, function pointers, and tuples/arrays/structs whose elements are all `Copy`. `&mut T` is not `Copy`. `Copy` values are copied rather than moved on assignment/argument passing.
- **Const promotion**: a `&` borrow of an immutable constant expression with no `Drop` may be promoted to a `'static` reference; mutable references are never promoted.

> **Note (informative):** A move transfers ownership rather than memory bytes; reassigning to an uninitialized place makes it usable again but does not retroactively restore drop responsibility for a value moved elsewhere.

### 1.2 Destruction and `Drop`

- The `Drop` trait: `fn drop(&mut self)`. `drop` may only be called implicitly by the compiler or explicitly via `core::mem::drop`; calling `x.drop()` directly is `LI-OWN-0003`.
- At scope exit, initialized and unmoved values are dropped in reverse declaration order; a struct runs its own `Drop::drop` first, then drops fields in declaration order; tuples in order; arrays in ascending index order.
- `ManuallyDrop<T>` suppresses automatic destruction; `core::mem::forget` is a safe leak and never violates memory safety.
- A panic inside `Drop::drop` is well-defined only when not already unwinding; a second panic during unwinding aborts. With `panic=unwind` this rule is part of the runtime specification (see `06-errors`).
- Destructors **MUST NOT** run for values that have been moved out; bindings initialized in the failing branch of `let ... else` are not dropped.

> **Note (informative):** Struct fields are dropped in declaration order, while the struct's own `Drop::drop` runs before its fields; this order allows `Drop::drop` to access fields that have not yet been dropped.

### 1.3 Temporaries

- A temporary is dropped at the end of its statement unless borrowed with lifetime extension: `let x = &temp;` (and `let x = &mut temp;`) extends the temporary to `x`'s scope; in `let x = temp.field` the temporary only lives until the end of the statement.
- Temporaries in function arguments and return values follow the elision rules of §2.3.
- Const promotion applies only to immutable temporaries without destructors whose value is constant-evaluable.

> **Note (informative):** In `let x = temp.field`, `field` is copied or moved into `x`, and the temporary `temp` itself is not lifetime-extended by that binding.

## 2. Borrowing and Lifetimes

### 2.1 Borrow Rules

- **Shared borrow `&T`**: for the borrow's lifetime no path may access the borrowed place mutably (including moves, writes, and mutable borrows); any number of shared borrows may coexist; reads are allowed.
- **Mutable borrow `&mut T`**: during its lifetime the place **MUST** be accessed only through that single mutable borrow; no other shared or mutable borrow, no move, and no access through the owner is allowed.
- Borrows are **place**-based: borrowing one field does not prevent borrowing other fields; borrowing the whole prevents all fields.
- Reborrows such as `&mut *r` or `&mut x.field` produce new borrows bounded by the original; assigning `&mut T` to a new variable moves the mutable reference rather than copying it.
- Data behind a shared reference is read-only; the sole exception is interior mutability through `UnsafeCell` (and its safe wrappers) (§3).
- The `&mut T` → `&T` coercion creates a shared borrow reborrowed at the coercion point; the original `&mut` is unusable during that borrow.

> **Note (informative):** Place-based borrowing allows simultaneous borrows of distinct struct fields; subsequent access through a whole-struct path is governed by the "borrowing the whole prevents all fields" rule.

### 2.2 Lifetimes

- A reference's lifetime is the static region in which it is valid; the compiler **MUST** ensure every reference points to a valid, aligned value satisfying the aliasing rules throughout that lifetime.
- Lifetime bounds: `'a: 'b` means `'a` outlives `'b`; `T: 'a` means every reference inside `T` outlives `'a`.
- **Non-lexical lifetimes (NLL)**: borrow constraints are solved by the last use of each borrow, after which the borrow no longer blocks access to the place. The solving algorithm is unspecified; observable behavior is defined by the rules of this section.
- Higher-ranked lifetimes `for<'a>` constrain function pointers/`Fn` bounds valid for all lifetimes.

> **Note (informative):** This document does not prescribe the borrow checker's graph construction or solving order; "last use" is an abstract description of the observable acceptance set, not a required algorithm.

### 2.3 Lifetime Elision (Explicit Rules)

1. Each elided input lifetime in a signature (references, implicit references of `str`, etc.) becomes its own fresh lifetime parameter.
2. If the input positions contain exactly one lifetime parameter (whether elided or explicit), all elided output lifetimes take that lifetime.
3. If the method receiver is `&self` or `&mut self` (including supported forms such as `self: &Pin<...>`), all elided output lifetimes take the receiver's lifetime, even if other input lifetimes exist.
4. Otherwise an elided output lifetime is `LI-BORROW-0010`; `'_` is an explicit placeholder linked by the same rules, and `'static` is an explicit special lifetime.

### 2.4 Borrow Checking in Parameters and Returns

- A returned reference **MUST** originate from a parameter or a `'static` constant; returning a reference to a local is `LI-BORROW-0011`.
- Closure captures: by default captures follow usage (shared borrow for reads, mutable borrow for writes, by-value move for consuming uses); a `move` closure captures all used variables by value. Borrows captured by a closure are bounded by the closure value's lifetime.
- The future returned by `async fn` and `async` blocks captures its internal borrows; moving the future does not invalidate those borrows (self-references of the generator state machine are upheld by `Pin`, see `05-concurrency`).

## 3. Interior Mutability and Self-Reference

- `UnsafeCell<T>` is the **only** primitive in the language and standard library that permits mutation through a shared reference; every interior-mutability container **MUST** be built on `UnsafeCell` and exposed through safe abstractions implemented in `unsafe`.
- The standard library provides (normative details frozen in the standard library milestones): `Cell<T>`, `RefCell<T>` (runtime borrow checking: conflicting borrows panic by default; `try_borrow`/`try_borrow_mut` return `Result`), `OnceCell`/`OnceLock`, `Mutex<T>`, `RwLock<T>`, `Atomic*`.
- Self-referential types are used after being pinned via `Pin<P>`; a `!Unpin` type that has been pinned **MUST NOT** be moved before it is dropped (violation is UB); safe `Pin` APIs expose only operations that do not move the pinned value. `async` futures are `!Unpin` by default unless they contain no self-references.
- Obligations of safe abstractions: no safe API may let safe code cause UB; code providing an `unsafe impl` for a safe trait is responsible for the contract. `unsafe` code **MUST** document its safety contract (bilingual `# Safety` / `# 安全契约` section; lint `unsafe_missing_safety_doc` warns by default).

> **Note (informative):** Interior mutability does not relax borrow rules; it moves dynamic checking or atomic synchronization into the `unsafe` contract inside a safe abstraction, which is responsible for maintaining validity invariants.

## 4. The `unsafe` Boundary and Auditing

- Forms of `unsafe`: `unsafe { ... }` blocks, `unsafe fn` (whose body is an `unsafe` context), `unsafe trait`, `unsafe impl`. `unsafe` relaxes only the checks listed below and **never** disables ownership, borrowing, or type checking.
- Operations requiring `unsafe` (complete list):
  1. Dereferencing or auto-dereferencing a raw pointer (`*p`, `p.field`, `p[i]`, calling methods through a raw pointer).
  2. Calling an `unsafe fn`, or calling an imported function declared `unsafe fn` in an `extern` block; accessing a `static mut` in an `extern` block.
  3. Reading or writing a `static mut` (including borrowing it).
  4. Reading or writing a `union` field (initialization with a union literal is safe).
  5. Inline assembly `asm!` (see `08-ffi`).
  6. Implementing an `unsafe trait` (including manual `Send`/`Sync` implementations).
  7. Calling compiler intrinsic `unsafe` functions (e.g. `transmute`, `unreachable_unchecked`, `copy_nonoverlapping`; the list is frozen with the intrinsic library specification).
- The following do **not** require `unsafe`: creating raw pointers (`&raw const`/`&raw mut` or coercion), the `null` literal, comparing raw pointer addresses, `ManuallyDrop::new`, and `mem::forget`.
- Any violation of a safety contract is undefined behavior, including invalid values, out-of-bounds or unaligned access, violating aliasing rules, data races, unwinding across FFI, use after free, and undefined layout assumptions.
- The compiler **MUST** guarantee: no UB arises in the safe region; optimizations preserve the observable behavior of `unsafe` code that honors its contracts.
- **Audit statistics**: the compiler counts per package the number and locations of `unsafe` blocks and `unsafe` functions, `unsafe impl`s, inline assembly sites, and `extern` bindings, and writes them into the audit report and build provenance; queryable via `li audit unsafe`. Measurement definitions and output format are frozen in the diagnostics/tooling specifications. `unsafe` statistics are covered by package signatures and provenance but are not prohibited.

> **Note (informative):** Item 7 in the list above is frozen by the intrinsic library specification, which this document does not enumerate in full; audit statistics are a coverage requirement rather than a quota, and the specification sets no allow or prohibit threshold on the number of uses of `unsafe`.

## 5. Explicit Optional Memory Modes

The default mode is `owned` (§1–§4). The modes below are **disabled by default** and must be selected explicitly at type or region level; crossing mode boundaries requires explicit conversion, and no implicit `From`/coercion may occur between modes. The compiler **MUST** record in build provenance the modes and related features a package uses.

| Mode | Explicit carrier | Semantics and constraints |
|---|---|---|
| `gc` | `Gc<T>`, `GcWeak<T>` (the `gc` module of `alloc`/`std`; requires package feature `gc`) | Tracing garbage collection that reclaims cycles; `Gc::new` transfers ownership, `Gc::clone` explicitly copies a handle; object destruction is **not** guaranteed at any time, nor at exit; `Gc<T>` is neither `Send` nor `Sync`; **MUST NOT** cross C ABI/FFI (`LI-FFI-0010`); does not cross `async` task boundaries unless explicitly boxed as `Gc` and used on the same executor thread; available only on targets supporting `std`; programs without the `gc` feature do not link the GC runtime |
| `rc` | `Rc<T>` (non-atomic), `Arc<T>` (atomic) | Explicit reference counting; `Rc::clone`/`Arc::clone` must be called explicitly (no implicit copy); `Rc` is neither `Send` nor `Sync`; `Arc<T>` is `Send + Sync` iff `T: Send + Sync`; `try_unwrap`, `strong_count`, and `Weak` are explicit; cycle leaks are the user's responsibility (`Weak` breaks cycles); atomic vs non-atomic is visible in the type name and must be chosen explicitly |
| `arena` | `arena::Arena` and its allocated references `&'a mut T` | Allocated values' lifetimes are bound to `&'a Arena`; references **MUST NOT** escape the arena's lifetime; dropping the arena frees all memory in bulk and runs **no** element destructors (resources needing deterministic destruction must not go into an arena or must be managed outside it); not `Send`/`Sync` by default unless an explicit thread-safe arena type is used |
| `manual` | The `Allocator` trait, raw pointers, `ManuallyDrop<T>`, `alloc`/`dealloc`/`realloc` | Manual allocation and deallocation, entirely inside `unsafe`; an explicit `Layout` (size and alignment) must be supplied and the allocator contract honored; leaks are safe, double free/use after free/layout mismatch are UB; counted in `unsafe` audit statistics |

- **Type/region-level annotation**: `gc`/`rc` appear in types through the handle types above; `arena` appears at region level through lifetime-bearing allocated references; `manual` appears at region level through `unsafe` blocks/functions. A container holding non-default-mode values shows the mode in its type arguments (e.g. `Vec<Gc<T>>`, `Vec<Rc<T>>`).
- **Cross-mode conversion**: only explicit APIs are allowed, e.g. `Gc::new(v)`, `Gc::try_unwrap`, `Rc::new(v)`, `Rc::try_unwrap`, `Arc::try_unwrap`, `arena.alloc(v)` (yields a borrow; copying/cloning an `owned` value out must be explicit), and manual-to-`owned` through a safe constructor. No direct conversion exists between `Gc<T>` and `Rc<T>`/`Arc<T>` (it must go through an `owned` value).
- **Interaction with `Send`/`Sync` and concurrency**: non-default modes do not change the concurrency rules of `05-concurrency`; `Gc` is never `Send`/`Sync`; `Rc` never; an `&mut T` lent by an arena follows the `Send` rules of `&mut`; GC and RC never cross FFI.
- **Interaction with panic/unwinding**: no extra behavior under `panic=abort`; under `panic=unwind`, `Rc`/`Arc` counts are maintained correctly during unwinding, `Gc` root sets stay valid during unwinding, an arena is released as a whole at scope exit during unwinding (element destructors do not run), and manual mode is the `unsafe` code's responsibility (leaks allowed, double free is UB).

> **Note (informative):** Non-default modes are explicit options rather than global runtime switches; programs without the `gc` feature do not link the GC runtime. Modes are visible in source through types or regions, aiding auditing and cross-mode boundary checking.

## 6. Allocators and Allocation Failure

- The global allocator is provided by `alloc` and is replaceable (the explicit registration mechanism is frozen in the standard library specification); `core` does not depend on an allocator.
- The default allocation failure policy is `abort` (`handle_alloc_error`): an infallible allocation API that fails terminates with a stable diagnostic code. **Fallible allocation** is an explicit API: `try_alloc`, `try_reserve`, `try_push`, etc. return `Result<_, AllocError>`; standard collections provide both kinds of APIs.
- A build profile may set the default policy to `abort` or `panic` (`panic` degrades to `abort` when unwinding is disabled); the choice enters the lockfile and build provenance.
- Targets without a global allocator (bare metal by default): infallible allocation APIs do not compile (`LI-MEM-0020`); only explicit allocators, arenas, or fallible APIs may be used.
- Allocation failure inside the compiler and toolchain itself must be recoverable and produce diagnostics (see the minimum-device gate in `spec/gates/`).

> **Note (informative):** The allocation failure policy is distinct from the `panic=abort`/`panic=unwind` setting; "fallible allocation" is chosen at call sites through APIs returning `Result`, whereas the failure policy of infallible APIs is set by the build profile.

## 7. Formalization and Consistency

- The core ownership and borrowing rules (moves, borrows, lifetimes, the `unsafe` boundary) should be covered by a formal specification as a basis for verification and differential testing; formalization does not block M10.
- If this document conflicts with `05-concurrency` (concurrency), `06-errors` (errors), or `08-ffi` (FFI/ABI), the stricter safety rule wins and the conflict is recorded in `笔记.md`.

> **Note (informative):** Formalization and differential testing are verification methods and do not alter the effect of the normative clauses above; conflict records follow the process of `AGENTS.md` R8.

## Verification and Conformance

The following are acceptance focus points (informative):

1. Use-after-move, partial-move/`Drop` interactions, and direct calls to `Drop::drop` must hit `LI-OWN-0001`, `LI-OWN-0002`, and `LI-OWN-0003` respectively.
2. Borrow conflicts (mutable access during a shared borrow, other access during a mutable borrow, whole/field borrow interactions) must be rejected by the borrow checker in the safe region; NLL observable behavior must be verified with positive and negative cases based on last use.
3. The four lifetime-elision rules must each be independently verifiable; cases with uninferable output lifetimes and returned references to locals must hit `LI-BORROW-0010` and `LI-BORROW-0011`.
4. The `unsafe`-required list and the not-requiring-`unsafe` list must each have positive and negative cases; no UB may arise in the safe region.
5. Cross-mode conversions, `Send`/`Sync` combinations, and FFI restrictions of optional memory modes must be verified per the §5 table and `05-concurrency` §2; `gc`/`rc` crossing FFI must hit `LI-FFI-0010`.
6. On targets without a global allocator, infallible allocation calls must hit `LI-MEM-0020`; allocation failure inside the compiler itself must be recoverable with diagnostics on the minimum device line.

## Relations to Other Specifications

| Specification | Relation |
|---|---|
| [01 Lexical Structure and Tokens](01-lexical.md) | Defines keywords such as `unsafe` and `Drop`, and literals |
| [02 Syntax and Grammar](02-grammar.md) | Defines reference types, `unsafe` blocks, closures, and `raw` borrow grammar |
| [03 Type System](03-types.md) | Defines reference types, `Copy`, validity invariants, and auto traits |
| [05 Concurrency and Atomics](05-concurrency.md) | Defines cross-thread sharing, `Send`/`Sync`, and async ownership |
| [06 Error Handling, Panic, and Allocation Failure](06-errors.md) | Defines panic/unwinding, destruction, and allocation failure policies |
| [07 Generics, Traits, and Macros](07-generics-traits-macros.md) | Defines `const fn`, constant evaluation, and macro expansion |
| [08 FFI and ABI](08-ffi.md) | Defines FFI boundaries, inline assembly, and external symbol contracts |
| [09 Numerics and Text](09-numerics-strings.md) | Defines safety constraints of numeric and string operations |
| [Bilingual Documentation Specification](../bilingual/README.md) | Defines documentation rules such as `# Safety` / `# 安全契约` |
| [Diagnostic Code Registry](../diagnostics/codes.md) | Defines `LI-OWN-*`, `LI-BORROW-*`, `LI-FFI-*`, and `LI-MEM-*` error codes |
| [Exit Gates](../gates/README.md) | Specifies memory-safety and minimum-device acceptance requirements per milestone |
| [Glossary](../glossary/README.md) | Authoritative definitions of terms used here |
