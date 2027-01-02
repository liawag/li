---
title: Concurrency and Atomics
document_id: LI-SPEC-LANG-050
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# 05 Concurrency and Atomics

English | [简体中文](05-concurrency.zh-CN.md)

## 1. Purpose and Non-Goals

This document specifies li's concurrency semantics: the execution model, `Send`/`Sync` auto-trait rules, native-thread interface constraints, atomic types and memory ordering (memory model), synchronization primitives and message passing, `async`/`await` ownership and task-boundary rules, and related target features and conditional compilation. The core language has zero runtime; threads, locks, channels, and executors are optional parts of `std`.

- **Scope**: rules statically excluding data races from the safe region, the `Send`/`Sync` combination table and manual-implementation constraints, signature constraints of thread spawning and scoped threads, atomic operations and memory-ordering semantics, library-level summaries of synchronization primitives and channels, `async` task ownership/cancellation/panic-propagation rules, and queries of concurrency-related target features.
- **Non-goals**: concrete scheduling algorithms or work-stealing implementations (frozen by standard library and official library specifications), the complete API list of lock-free data structures (belonging to the `libs/concurrency` official libraries), strategies to avoid deadlock/livelock/starvation (not UB; user responsibility), and concrete rules for embedded interrupts and critical sections (frozen in the embedded and concurrency library specifications).

This document is intended for runtime and standard library developers, compiler concurrency-checking and backend implementers, concurrency library authors, and safety specification reviewers. §1–§7 are normative clauses; the abstract, scope, audience guide, terminology table, blocks marked "Note (informative)", and the verification and relations sections at the end are informative. Code and semantic examples use English spellings by default.

- **REQ-CONC-01**: The normative requirements of this document are the items carrying `REQ-`, `ERR-`, or `BENCH-` identifiers in §3–§8; examples and "Note (non-normative)" blocks add no requirements.
- **REQ-CONC-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

This document uses the RFC 2119-style terms defined by `AGENTS.md` R9. Terminology follows `docs/glossary/`; the other-language form is given at first use. Key terms:

| English | 中文 | Meaning |
|---|---|---|
| data race | 数据竞争 | Two accesses by different threads to the same non-atomic memory location, at least one a write, with no `happens-before` relation |
| atomic type | 原子类型 | Concurrency primitive type providing explicit memory ordering |
| memory ordering | 内存顺序 | Synchronization and visibility constraints carried by an atomic operation |
| executor | 执行器 | Runtime component driving and scheduling `async` tasks; an optional part of the standard library |
| synchronization primitive | 同步原语 | Concurrency library facility providing mutual exclusion, conditional waiting, or one-time initialization |

> **Note (informative):** This document uses the C11/C++20 memory model as a semantic reference, but it constrains the observable behavior of li programs and the obligations of compiler/backend implementations rather than requiring reuse of external implementations.

### 2.2 Related Specifications

| Specification | Relation |
|---|---|
| [03 Type System](03-types.en.md) | Defines auto traits, `Sized`, and object safety |
| [04 Ownership, Borrowing, and the Memory Model](04-memory.en.md) | Defines borrow rules, `unsafe`, `Pin`, and destruction |
| [06 Error Handling, Panic, and Allocation Failure](06-errors.en.md) | Defines panic/unwinding and boundary rules |
| [08 FFI and ABI](08-ffi.en.md) | Defines FFI boundaries and atomic symbol/ABI constraints |
| [11 Target Configuration and Conditional Compilation](11-conditional-compilation.en.md) | Defines concurrency-related target features and `@cfg` |
| [Diagnostic Code Registry](../diagnostics/codes.en.md) | Defines `LI-CONC-*`, `LI-FFI-*`, and other error codes |
| [Glossary](../glossary/README.md) | Authoritative definitions of terms used here |
| [Exit Gates](../gates/README.md) | Specifies concurrency and memory-model acceptance requirements per milestone |

## 3. Interface Contract

This chapter is the interface contract. Each subsection is one numbered clause `REQ-CONC-NN`; identifiers correspond one-to-one with the Chinese version. The tables, code blocks, and rule lists inside a subsection belong to that clause.

### 3.1 Model Overview (REQ-CONC-10, formerly §1)

- Concurrency primitives are **native threads** (operating-system threads, provided by `std::thread`, target feature `threads`). The core language has zero runtime; threads, locks, channels, and executors are optional parts of the standard library (`std`) and are not linked when unused.
- The safe region **statically forbids data races**: ownership and borrow rules rule out unsynchronized shared mutable access, and `Send`/`Sync` bounds ensure values transferred or shared across threads are safe.
- Concurrent access to shared memory is allowed only through explicit synchronization: atomic types, `Mutex`, `RwLock`, `Once`/`OnceLock`, `Condvar`, `Barrier`, or message passing (channels/ownership transfer).
- Bare-metal and OS-less targets: `Send`/`Sync` semantics still apply; thread APIs do not exist; sharing between interrupt and main contexts must go through `unsafe` or critical-section abstractions from a library, with rules frozen in the embedded and concurrency library specifications.
- Deadlock, livelock, and starvation are not undefined behavior; the user is responsible.

> **Note (informative):** The safe region excludes data races (UB), not all concurrency progress problems; deadlock and similar liveness issues belong to program logic and library design.

### 3.2 `Send` / `Sync` Rules (REQ-CONC-11, formerly §2)

| Type constructor | `Send` | `Sync` |
|---|---|---|
| `T` primitive, `String`, `Vec<T>`, etc. | If and only if all fields/elements are `Send` | If and only if all fields/elements are `Sync` |
| `&T` | If and only if `T: Sync` | If and only if `T: Sync` |
| `&mut T` | If and only if `T: Send` | If and only if `T: Sync` |
| `*const T` / `*mut T` | No | No |
| `Rc<T>`, `Gc<T>`, `GcWeak<T>` | No | No |
| `Arc<T>` (including `Weak<T>`) | If and only if `T: Send + Sync` | If and only if `T: Send + Sync` |
| `Cell<T>`, `RefCell<T>` | If and only if `T: Send` | No |
| `UnsafeCell<T>` | If and only if `T: Send` | No |
| `Mutex<T>`, `RwLock<T>` | If and only if `T: Send` | `Mutex<T>` iff `T: Send`; `RwLock<T>` iff `T: Send + Sync` |
| Lock guards `MutexGuard<'a, T>`, `RwLockReadGuard`, `RwLockWriteGuard` | No | If and only if `T: Sync` |
| Atomic types `Atomic*<T>` | Yes | Yes |
| `dyn Trait + Send` / `dyn Trait + Sync` | Only the auto trait bounds written | Same |

- `Send`/`Sync` for structs, enums, tuples, arrays, closures, and futures are derived **structurally** by the compiler from fields/captures. Opaque `impl Trait` leaks the hidden type's auto traits.
- Manual implementations are allowed only as `unsafe impl Send for T` / `unsafe impl Sync for T` (auto traits are defined in `core` and cannot be redefined by users); the implementor is responsible for the invariants, and these impls count in audit statistics.
- The type of an immutable `static` **MUST** be `Sync`; access to `static mut` requires `unsafe` (see `04-memory`).

> **Note (informative):** "If and only if" in the table expresses necessary and sufficient conditions; structural derivation applies the same rule field by field to composite types. Manual implementations do not alter auto-trait rules outside the structural check.

### 3.3 Threads (REQ-CONC-12, formerly §3)

- `std::thread::spawn(f)` requires `F: FnOnce() -> T + Send + 'static` and `T: Send`, returning `JoinHandle<T>`; `join(self) -> Result<T, JoinError>`, where `JoinError` means the task panicked or was cancelled, never a data race.
- **Scoped threads** `thread::scope(|s| ...)`: `s.spawn(f)` allows closures to borrow outer variables, and borrows must not outlive the scope; all unjoined threads are implicitly joined before the scope ends (panics propagate per the rules).
- Thread-local storage `thread_local!` is an explicit API; its values need not be `Send`.
- On targets without the `threads` feature, `std::thread`'s spawn APIs do not exist (compile error), while `Send`/`Sync` and synchronization primitives (spin locks, lock-free queues, etc.) remain usable.

> **Note (informative):** `JoinError` does not represent a data race, because the safe region statically excludes data races; it distinguishes task termination cases such as panic and cancellation.

### 3.4 Atomics and Memory Ordering (REQ-CONC-13, formerly §4)

- Atomic types: `AtomicBool`, `AtomicU8/16/32/64`, `AtomicI8/16/32/64`, `AtomicUsize`/`AtomicIsize`, `AtomicPtr<T>`; `AtomicU128`/`AtomicI128` exist only when target feature `atomic.128` is present. An atomic type whose width is unavailable **MUST NOT** silently fall back to a lock; it is a compile error (`LI-CONC-0001`). The standard library may offer an explicitly enabled software fallback, but its type name differs from the atomic type and must be chosen explicitly.
- `AtomicPtr<T>` reads and writes preserve pointer provenance; address arithmetic and dereference follow the `unsafe` contracts of `04-memory` and `08-ffi`.
- **Memory orderings** `MemoryOrdering`: `Relaxed`, `Acquire`, `Release`, `AcqRel`, `SeqCst`. Every atomic operation **MUST** receive an explicit ordering argument, with no default; `load` accepts only `Relaxed`/`Acquire`/`SeqCst`, `store` only `Relaxed`/`Release`/`SeqCst`; other combinations are `LI-CONC-0002`.
- Operations: `load`, `store`, `swap`, `compare_exchange(current, new, success, failure)`, `compare_exchange_weak`, `fetch_add`, `fetch_sub`, `fetch_and`, `fetch_or`, `fetch_xor`, `fetch_max`, `fetch_min`, `fetch_nand` (by type availability); for compare-exchange, `failure` must not be stronger than `success` and must not be `Release`/`AcqRel` (`LI-CONC-0003`). Standalone fences: `fence(Acquire | Release | AcqRel | SeqCst)`.
- **Semantics**: the C11/C++20 memory model. Each atomic object has a modification order, and every thread observes it consistently (coherence: read-read, read-write, write-write, write-read). `synchronizes-with`: a release operation synchronizes with an acquire operation that reads the value it wrote. `happens-before` = program order + synchronizes-with + transitive closure. `SeqCst` operations admit a single total order agreed by all threads and consistent with `happens-before`. `Relaxed` guarantees only atomicity and coherence of the modification order, establishing no synchronization.
- **Data race**: two accesses by different threads to the same non-atomic memory location, at least one a write, with no `happens-before` between them, are a data race and undefined behavior. Concurrent accesses to atomic locations are well-defined by the model above and are not data races.
- The safe region excludes non-atomic data races via `Send`/`Sync` and borrow rules; only `unsafe` (including FFI boundaries) can introduce C11-style data-race UB.
- **Backend obligations**: the compiler and backends **MUST** emit correct atomic instructions and memory barriers for the target architecture (e.g. ARM/AArch64 acquire/release and `seq_cst` mappings) and **MUST NOT** delete, duplicate, split, or reorder atomic operations in violation of the model. Cross-architecture memory-model correctness is an M4–M6 acceptance item.

> **Note (informative):** The absence of a default ordering argument directly reflects the explicit-first principle; the success/failure ordering constraint on `compare_exchange` ensures that the failure path never introduces stronger synchronization than the success path.

### 3.5 Synchronization Primitives and Message Passing (Standard Library Summary) (REQ-CONC-14, formerly §5)

- `Mutex<T>`: `lock() -> LockResult<MutexGuard<'_, T>>`, `try_lock()`; the guard unlocks on drop; `RwLock<T>` offers read/write guards; `Condvar` is used with a `Mutex`; `Barrier`; `Once`/`OnceLock` (initialize exactly once and publish safely).
- **Poisoning**: under `panic=unwind`, a panic while holding a lock guard marks the lock poisoned, and later `lock()` returns `Err(PoisonError<Guard>)`, which callers must handle explicitly (`into_inner` or `unwrap`); under `panic=abort` the process terminates and no observable poisoned state exists. Poisoning is a library convention, not a memory-safety mechanism.
- **Channels**: `std::sync::mpsc` provides multi-producer single-consumer channels; `Sender<T>: Send` (transferable across threads when `T: Send`); `Receiver<T>` is not `Clone`, not `Sync`, but is `Send` when `T: Send`; `sync_channel(n)` is bounded; ownership of sent values transfers through the channel and the receiver takes ownership.
- Combinations of atomic smart pointers (such as `Arc`) with locks must satisfy the `Send`/`Sync` table; lock-free data structures belong to the `libs/concurrency` official libraries and require deterministic stress testing plus model-checking/fuzzing.

> **Note (informative):** This section gives a semantic summary of standard library concurrency APIs; the concrete API list is frozen in the standard library milestones.

### 3.6 `async`/`await` and Ownership (REQ-CONC-15, formerly §6)

- `async fn`, `async` blocks, `async move` blocks, and `.await` desugar to state-machine futures implementing the `Future` trait; the core language introduces no implicit boxing or heap allocation, and future size is known at compile time.
- `Future`: `fn poll(self: Pin<&mut Self>, cx: &mut Context<'_>) -> Poll<Self::Output>`; `Poll<T> = Ready(T) | Pending`; `Context` holds a `Waker`. A future that returned `Ready` must not be polled again (a library-contract violation, the executor's responsibility).
- **The executor is an optional part of the standard library and is replaceable**: `std` defines `Future`, `Waker`, `Context`, `block_on`, and the basic `spawn`/`JoinHandle` contract; work-stealing, timers, and IO reactors live in executors/official libraries. **A program that does not use `async` does not link an executor.** Without the `threads` target feature, `std`'s multithreaded executor is unavailable; bare-metal/real-time targets may disable `async` entirely or use heap-free coroutines from a library, without linking an executor.
- **Unified ownership rules**: borrows inside `async` blocks follow the same rules as synchronous code; locals live across `.await` are stored in the state machine; `move` blocks capture by value; a future must not outlive the values it borrows (uniform borrow checking). A future's `Send` is derived structurally: it is `Send` only if every value held across an `.await` is `Send`. Multithreaded executors require `F: Future + Send + 'static`; single-threaded executors may accept non-`Send` futures; which executor is chosen determines the call-site bound and must be explicit.
- **Cancellation**: dropping a future cancels it at the current `.await` point, and destructors run per `04-memory`; the cancel safety of an `async fn` must be documented (`# Cancel safety` / `# 取消安全`), checked by lint.
- **Task panic propagation**: under `panic=unwind`, the task boundary catches the unwind, stores the panic payload in the `JoinHandle`, and awaiting that handle yields `JoinError` (detached tasks discard the error, reported only via an explicit panic hook); under `panic=abort`, a task panic terminates the whole process. Panics **MUST NOT** unwind across task boundaries. Structured concurrency primitives (such as task scopes) follow the same rule.
- In 0.1.0, trait methods **MUST NOT** be written `async fn` directly; async trait methods are expressed via associated types or return-position `impl Future`, whose concrete form is frozen in the standard library specification.

> **Note (informative):** The zero-cost property of `async` comes from state machines and `Pin`, not threads or heap allocation; the executor choice does not affect the type of the future value itself, but determines the `Send`/lifetime bounds required at call sites.

### 3.7 Target Features and Conditional Compilation (REQ-CONC-16, formerly §7)

Concurrency-related target features (full list in `11-conditional-compilation`): `threads`, `atomic.8`, `atomic.16`, `atomic.32`, `atomic.64`, `atomic.128`, `atomic.fence`. Programs query them via `target::has(...)` and `@cfg(...)`; code not matching `@cfg` does not undergo type checking or code generation (but must still parse).

## 4. Process

This chapter describes the process for applying this specification and adds no semantic rules.

1. Derive and check the `Send`/`Sync` auto traits.
2. Validate legal memory orders for atomics and constraints on synchronization primitives.
3. Check ownership and `Send` constraints across `await` in async state machines.

- **REQ-CONC-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-CONC-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

This document introduces no error codes of its own. The codes cited in §3 are all registered in the [error-code registry](../diagnostics/codes.en.md); the registry is authoritative for their meaning:

`LI-CONC-0001`, `LI-CONC-0002`, `LI-CONC-0003`

## 6. Permissions

This module defines no runtime capabilities and adds no permission kinds.

- **REQ-CONC-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Paired clauses and headings | Clause ID sets equal across languages; heading depth sequences identical | Run the check script in §9 | All documents | Exact counts; any miss fails | Any mismatch fails the gate |
| Error-code citations | Every cited code is registered | Run the check script in §9 | All error codes | Exact counts | Any unregistered code fails the gate |
| Performance thresholds | None in this document | Given by `BENCH-*` clauses of the [benchmark specification](../benchmarks/README.md) | Per benchmark spec | Per benchmark spec | Unmeasured claims MUST NOT be reported as passing |

- **BENCH-CONC-01**: This document has 12 clauses and 7 contract subsections; the counts **MUST** be equal in both languages. Measured by the §9 script over all documents; fallback is failure on unequal counts.

## 8. Compatibility and Versions

- This document is frozen at M0 (`spec_version: 0.1.0`, status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-CONC-80**: Version changes **MUST** record evidence per the [gate specification](../gates/README.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-CONC-01 | Automated script | Run the §9 script to compare clause IDs, acceptance-case IDs, and heading depth sequences across languages | Prints `ok=True` |
| AC-CONC-02 | Explicit test item | Negative `Send`/`Sync` cases are rejected; concurrent cases show identical observable results single-threaded and multi-threaded | All cases pass with no unexpected failure |
| AC-CONC-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Verification focus

The following are acceptance focus points (informative):

1. The `Send`/`Sync` table must be covered by positive and negative cases, especially `Arc`, `Mutex`/`RwLock`, lock guards, `Cell`/`RefCell`, raw pointers, and `dyn Trait` auto-trait bounds.
2. Atomic operations missing an ordering argument or using illegal ordering combinations must hit `LI-CONC-0002` and `LI-CONC-0003` respectively; when a target lacks an atomic width, failing to explicitly select a fallback type must produce compile error `LI-CONC-0001`, never silently degrading to a lock.
3. Memory-model semantics (coherence of modification order, `synchronizes-with`, `happens-before`, total `SeqCst` order, `Relaxed` without synchronization) must serve as the basis for cross-architecture tests and model checking/fuzzing; cross-architecture memory-model correctness is an M4–M6 acceptance item.
4. Data races may only be introduced by `unsafe` or FFI boundaries; safe-region constructs must statically reject non-atomic data races.
5. Task boundaries must never unwind; cancellation, task panic, and `JoinError` behavior must be verified separately under `panic=unwind` and `panic=abort`.
6. Programs not using `async` must not link an executor; without the `threads` feature, thread-spawn APIs are unavailable.

### 9.2 Acceptance check script

```sh
python3 - <<'PY'
import re, sys
en = open('docs/language/05-concurrency.en.md', encoding='utf-8').read()
zh = open('docs/language/05-concurrency.zh-CN.md', encoding='utf-8').read()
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
rc = 'REQ-CONC'
ac = 'AC-CONC'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 12
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
