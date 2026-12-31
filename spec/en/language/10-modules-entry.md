---
title: Modules, Visibility, and Entry Points
document_id: LI-SPEC-LANG-100
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# 10 Modules, Visibility, and Entry Points

## 1. Packages, Targets, and Modules

- A **package** is the unit of publishing and dependency declared by one `li.toml`; a package may contain at most one library target (`[lib]`) and any number of binary targets (`[[bin]]`). Each target is an independent **compilation unit** (crate) whose root module is given by the manifest's `path` (see the manifest specification).
- A **module** is a namespace and visibility boundary. Modules may be defined inline (`mod foo { ... }`) or by an external file (`mod foo;`).
- External module resolution: for a parent module at `path/to/bar.li`, `mod foo;` looks for `path/to/foo.li` then `path/to/foo/mod.li`; for the root module, `mod foo;` looks in the root file's directory by the same rule. Multiple candidates or none is `LI-MOD-0001`.
- Module files **MUST** be UTF-8; the file name is the module identifier's NFC form plus `.li`. Module identifiers follow 01 §3 and may be non-ASCII.
- Declaring the same module twice is `LI-MOD-0002`; inline and external modules must not share a name. Modules may refer to each other's items (name resolution has no acyclicity requirement), but module `init` dependencies **MUST** be acyclic (§4).
- A module's items are visible to its child modules by default and not to outside modules unless the visibility rules of §2 are met.

## 2. Visibility

- Every item and struct field **MUST** carry explicit visibility (02 §2):
  - `pub`: visible to any dependent package (if the enclosing module is externally reachable);
  - `pub(pkg)`: visible to all targets within the current package;
  - `pub(super)`: visible to the parent module and its descendants;
  - `priv`: visible only to the current module and its descendants.
- Enum variants inherit the enum's visibility and carry none; struct fields are independent; tuple struct fields are checked at construction and field access; trait items and trait-impl items carry no visibility (trait items are public with the trait).
- Every segment of a path **MUST** be visible; accessing an invisible item is `LI-VIS-0001`. If a type is visible but its field is not, field access/construction is `LI-VIS-0002`. Diagnostics **MUST NOT** leak details of invisible items (report "invisible or nonexistent").
- `use` imports are private by default; `pub use` re-exports. A re-export **MUST** respect the original item's visibility and cannot make a `priv` item public (`LI-VIS-0003`).
- Visibility is checked after macro expansion and name resolution; procedural macros cannot bypass visibility (their output is checked as ordinary code).

## 3. Paths and Imports

- Paths: `crate::` refers to the current compilation unit's root; `self::` the current module; `super::` the parent (using `super` in the root module is `LI-NAME-0001`); `Self::` inside the current impl/type; a bare path resolves from the current module scope and prelude; external packages start with a package alias (`alias::path`).
- `use` trees support aliases (`as`), globs (`::*`), and groups (`::{self, ...}`); a glob import conflicting with a local item is shadowed by the local item, two conflicting glob imports are `LI-NAME-0002`, and an explicit import conflict is `LI-NAME-0003`. Unused imports trigger a lint (warning by default).
- Package names and module names **MUST** be unique in their namespaces; shared type/value namespace rules for functions, types, constants, statics, and modules are frozen in the M1 resolution specification, but duplicate items **MUST** report `LI-NAME-0004`.
- Package name syntax: `[a-z][a-z0-9_-]*`, length 1–64; package aliases are identifiers (non-ASCII aliases may refer to ASCII-named dependencies). An alias **MUST NOT** conflict with the current package name or reserved standard-library names (`LI-NAME-0005`).
- The automatically imported **prelude** contains only stable `core` fundamentals (`Option`, `Result`, `Some`, `None`, `Ok`, `Err`, common traits, etc.), whose exact list is frozen in the standard library specification; explicit imports may shadow prelude items.
- Name resolution results enter the query cache; cache keys include dependency versions/source IDs, feature flags, and the package graph.

## 4. Module Initialization

- Statics allow only constant initialization or zero initialization; the language has **no** implicit global constructors or static initialization running in link order.
- A module needing runtime initialization **MUST** declare one `init` item: `init name() [throws E | -> Result<(), E>] { ... }`; at most one `init` per module (`LI-MOD-0003`). `init` must not be `async` and takes no parameters.
- Initialization order is determined by **explicitly declared dependencies**: if module A's `init` calls or accesses non-constant state of module B, A **MUST** declare `B` via manifest/module dependency (see the manifest specification); initialization runs in dependency topological order, with ties broken by bytewise module path. A cycle is `LI-MOD-0004`.
- Startup sequence for `@entry(main)`, `@entry(task)`, and `@entry(script)`: runtime startup → run `init` of reachable modules in topological order → call the entry function. If an `init` returns `Err` or throws an uncaught exception, the startup adapter prints a stable diagnostic code and exits non-zero without entering the entry function.
- `@entry(bare)` runs no module `init` and depends on no standard library runtime; bare-metal startup code performs only target-defined minimal setup (stack, BSS zeroing, etc.) and jumps to the entry.
- After an initialization failure **no** further `init` or entry **MUST** run; completed initializations are not required to be destructed in reverse (consistent with panic rules, see 06).
- A library target's `init` does not run automatically when the library is depended on; only executable targets' startup sequences run it; a depended-on library may expose explicit initialization functions for the caller to invoke from its own `init`.

## 5. Entry Points

- Every executable target **MUST** have exactly one entry function marked `@entry(kind)`; zero entries is `LI-MOD-0005`, multiple entries is `LI-MOD-0006`. Library targets declare no entry (declaring one is `LI-MOD-0007`).
- An entry function **MUST** be a free function in the root module (not a method, generic, or `extern` import); signatures are checked by kind:

| Kind | Signature requirement | Caller and behavior |
|---|---|---|
| `main` | No parameters; returns `()`, `i32`, or `Result<(), E>`; may declare `throws E` | OS/platform startup adapter; `i32` is the exit code, `Ok(())`/`()` exits 0, `Err` and uncaught exceptions exit non-zero with a stable diagnostic |
| `bare` | No parameters, returns `!` (or a diverging `loop`); may be `unsafe`; links no standard library runtime | Bare-metal/kernel startup code jumps directly to it; no unwinding, no allocator; `panic=abort` is mandatory |
| `task` | No parameters; `async fn` or returns `impl Future<Output = ()>`; may `throws` | Target runtime/executor creates the main task and drives it to completion; uncaught panics follow the task-boundary rules of 06 |
| `script` | No parameters; returns `()`, `i32`, or `Result<(), E>`; may `throws` | Entry for script mode (a shebang first line is allowed, see 01 §1); arguments are obtained through explicit standard library APIs |

- The standard `@entry(main)` implementation initializes the self-built minimal runtime (arguments, environment, exit, stack protection), then calls module initializers; the core language itself requires no runtime, and unused portions of the runtime are removed by the linker.
- `main`/`script`/`task` may declare `throws` (only when the exceptions feature is enabled, see 06); exceptions escaping the entry are reported by the startup adapter with a stable code and a non-zero exit.
- Entry functions **MUST NOT** be called explicitly (`LI-MOD-0008`); the same prohibition applies to `bare`/`task`. Tests may call ordinary functions directly from `@test` functions.
- Entry points do not alter ownership rules: parameters are constructed by the runtime and owned by the entry; threads, allocators, environment variables, files, and network access remain constrained by `spec/permissions/`.
- Library targets without an entry may be depended on by other targets; an executable target may depend on library targets and call their public non-entry functions through explicit paths.
