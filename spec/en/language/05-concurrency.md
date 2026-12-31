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

## 1. Model Overview

- Concurrency primitives are **native threads** (operating-system threads, provided by `std::thread`, target feature `threads`). The core language has zero runtime; threads, locks, channels, and executors are optional parts of the standard library (`std`) and are not linked when unused.
- The safe region **statically forbids data races**: ownership and borrow rules rule out unsynchronized shared mutable access, and `Send`/`Sync` bounds ensure values transferred or shared across threads are safe.
- Concurrent access to shared memory is allowed only through explicit synchronization: atomic types, `Mutex`, `RwLock`, `Once`/`OnceLock`, `Condvar`, `Barrier`, or message passing (channels/ownership transfer).
- Bare-metal and OS-less targets: `Send`/`Sync` semantics still apply; thread APIs do not exist; sharing between interrupt and main contexts must go through `unsafe` or critical-section abstractions from a library, with rules frozen in the embedded and concurrency library specifications.
- Deadlock, livelock, and starvation are not undefined behavior; the user is responsible.

## 2. `Send` / `Sync` Rules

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
- The type of an immutable `static` **MUST** be `Sync`; access to `static mut` requires `unsafe` (see 04).

## 3. Threads

- `std::thread::spawn(f)` requires `F: FnOnce() -> T + Send + 'static` and `T: Send`, returning `JoinHandle<T>`; `join(self) -> Result<T, JoinError>`, where `JoinError` means the task panicked or was cancelled, never a data race.
- **Scoped threads** `thread::scope(|s| ...)`: `s.spawn(f)` allows closures to borrow outer variables, and borrows must not outlive the scope; all unjoined threads are implicitly joined before the scope ends (panics propagate per the rules).
- Thread-local storage `thread_local!` is an explicit API; its values need not be `Send`.
- On targets without the `threads` feature, `std::thread`'s spawn APIs do not exist (compile error), while `Send`/`Sync` and synchronization primitives (spin locks, lock-free queues, etc.) remain usable.

## 4. Atomics and Memory Ordering

- Atomic types: `AtomicBool`, `AtomicU8/16/32/64`, `AtomicI8/16/32/64`, `AtomicUsize`/`AtomicIsize`, `AtomicPtr<T>`; `AtomicU128`/`AtomicI128` exist only when target feature `atomic.128` is present. An atomic type whose width is unavailable **MUST NOT** silently fall back to a lock; it is a compile error (`LI-CONC-0001`). The standard library may offer an explicitly enabled software fallback, but its type name differs from the atomic type and must be chosen explicitly.
- `AtomicPtr<T>` reads and writes preserve pointer provenance; address arithmetic and dereference follow the `unsafe` contracts of 04 and 08.
- **Memory orderings** `MemoryOrdering`: `Relaxed`, `Acquire`, `Release`, `AcqRel`, `SeqCst`. Every atomic operation **MUST** receive an explicit ordering argument, with no default; `load` accepts only `Relaxed`/`Acquire`/`SeqCst`, `store` only `Relaxed`/`Release`/`SeqCst`; other combinations are `LI-CONC-0002`.
- Operations: `load`, `store`, `swap`, `compare_exchange(current, new, success, failure)`, `compare_exchange_weak`, `fetch_add`, `fetch_sub`, `fetch_and`, `fetch_or`, `fetch_xor`, `fetch_max`, `fetch_min`, `fetch_nand` (by type availability); for compare-exchange, `failure` must not be stronger than `success` and must not be `Release`/`AcqRel` (`LI-CONC-0003`). Standalone fences: `fence(Acquire | Release | AcqRel | SeqCst)`.
- **Semantics**: the C11/C++20 memory model. Each atomic object has a modification order, and every thread observes it consistently (coherence: read-read, read-write, write-write, write-read). `synchronizes-with`: a release operation synchronizes with an acquire operation that reads the value it wrote. `happens-before` = program order + synchronizes-with + transitive closure. `SeqCst` operations admit a single total order agreed by all threads and consistent with `happens-before`. `Relaxed` guarantees only atomicity and coherence of the modification order, establishing no synchronization.
- **Data race**: two accesses by different threads to the same non-atomic memory location, at least one a write, with no `happens-before` between them, are a data race and undefined behavior. Concurrent accesses to atomic locations are well-defined by the model above and are not data races.
- The safe region excludes non-atomic data races via `Send`/`Sync` and borrow rules; only `unsafe` (including FFI boundaries) can introduce C11-style data-race UB.
- **Backend obligations**: the compiler and backends **MUST** emit correct atomic instructions and memory barriers for the target architecture (e.g. ARM/AArch64 acquire/release and `seq_cst` mappings) and **MUST NOT** delete, duplicate, split, or reorder atomic operations in violation of the model. Cross-architecture memory-model correctness is an M4–M6 acceptance item.

## 5. Synchronization Primitives and Message Passing (Standard Library Summary)

- `Mutex<T>`: `lock() -> LockResult<MutexGuard<'_, T>>`, `try_lock()`; the guard unlocks on drop; `RwLock<T>` offers read/write guards; `Condvar` is used with a `Mutex`; `Barrier`; `Once`/`OnceLock` (initialize exactly once and publish safely).
- **Poisoning**: under `panic=unwind`, a panic while holding a lock guard marks the lock poisoned, and later `lock()` returns `Err(PoisonError<Guard>)`, which callers must handle explicitly (`into_inner` or `unwrap`); under `panic=abort` the process terminates and no observable poisoned state exists. Poisoning is a library convention, not a memory-safety mechanism.
- **Channels**: `std::sync::mpsc` provides multi-producer single-consumer channels; `Sender<T>: Send` (transferable across threads when `T: Send`); `Receiver<T>` is not `Clone`, not `Sync`, but is `Send` when `T: Send`; `sync_channel(n)` is bounded; ownership of sent values transfers through the channel and the receiver takes ownership.
- Combinations of atomic smart pointers (such as `Arc`) with locks must satisfy the `Send`/`Sync` table; lock-free data structures belong to the `libs/concurrency` official libraries and require deterministic stress testing plus model-checking/fuzzing.

## 6. `async`/`await` and Ownership

- `async fn`, `async` blocks, `async move` blocks, and `.await` desugar to state-machine futures implementing the `Future` trait; the core language introduces no implicit boxing or heap allocation, and future size is known at compile time.
- `Future`: `fn poll(self: Pin<&mut Self>, cx: &mut Context<'_>) -> Poll<Self::Output>`; `Poll<T> = Ready(T) | Pending`; `Context` holds a `Waker`. A future that returned `Ready` must not be polled again (a library-contract violation, the executor's responsibility).
- **The executor is an optional part of the standard library and is replaceable**: `std` defines `Future`, `Waker`, `Context`, `block_on`, and the basic `spawn`/`JoinHandle` contract; work-stealing, timers, and IO reactors live in executors/official libraries. **A program that does not use `async` does not link an executor.** Without the `threads` target feature, `std`'s multithreaded executor is unavailable; bare-metal/real-time targets may disable `async` entirely or use heap-free coroutines from a library, without linking an executor.
- **Unified ownership rules**: borrows inside `async` blocks follow the same rules as synchronous code; locals live across `.await` are stored in the state machine; `move` blocks capture by value; a future must not outlive the values it borrows (uniform borrow checking). A future's `Send` is derived structurally: it is `Send` only if every value held across an `.await` is `Send`. Multithreaded executors require `F: Future + Send + 'static`; single-threaded executors may accept non-`Send` futures; which executor is chosen determines the call-site bound and must be explicit.
- **Cancellation**: dropping a future cancels it at the current `.await` point, and destructors run per 04; the cancel safety of an `async fn` must be documented (`# Cancel safety` / `# 取消安全`), checked by lint.
- **Task panic propagation**: under `panic=unwind`, the task boundary catches the unwind, stores the panic payload in the `JoinHandle`, and awaiting that handle yields `JoinError` (detached tasks discard the error, reported only via an explicit panic hook); under `panic=abort`, a task panic terminates the whole process. Panics **MUST NOT** unwind across task boundaries. Structured concurrency primitives (such as task scopes) follow the same rule.
- In 0.1.0, trait methods **MUST NOT** be written `async fn` directly; async trait methods are expressed via associated types or return-position `impl Future`, whose concrete form is frozen in the standard library specification.

## 7. Target Features and Conditional Compilation

Concurrency-related target features (full list in 11): `threads`, `atomic.8`, `atomic.16`, `atomic.32`, `atomic.64`, `atomic.128`, `atomic.fence`. Programs query them via `target::has(...)` and `@cfg(...)`; code not matching `@cfg` does not undergo type checking or code generation (but must still parse).
