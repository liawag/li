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

English | [简体中文](10-modules-entry.zh-CN.md)

## 1. Purpose and Non-Goals

This document (`LI-SPEC-LANG-100`) is a normative specification of li language 0.1.0. It defines the boundaries of packages, targets, and compilation units; module and external file resolution; explicit visibility; path and import resolution; module initialization order; and the signatures and startup behavior of the four entry kinds. It is frozen at M0; manifest and lockfile field syntax are defined by the manifest specification.

- The relationship among packages, library targets, binary targets, and modules; lookup and naming rules for external module files.
- Visibility scope of `pub`, `pub(pkg)`, `pub(super)`, and `priv`, path visibility, re-exports, and diagnostic information constraints.
- Path prefixes, `use` trees, glob-import conflicts, prelude, and package-alias rules.
- Declaration of module `init`, explicit-dependency topological order, failure propagation, and the rule that a library target's `init` does not run automatically.
- Signatures, startup sequences, and the prohibition on explicit calls for `main`, `bare`, `task`, and `script` entries.

- The complete field semantics, dependency resolution, and lockfile format of the manifest `li.toml` are not defined here.
- Thread, allocator, file, and network permission models are not defined here; they are constrained by the [permission model](../permissions/README.md).
- The script-mode command-line argument parsing API is not defined here; arguments are obtained through explicit standard library APIs.
- The concrete code-generation layout of module initialization is not specified.

- Compiler name-resolution and visibility implementers: read §§1–3 and [02-grammar.md](02-grammar.en.md), [01-lexical.md](01-lexical.en.md).
- Compiler driver, linking, and runtime implementers: read §§4–5 and [06-errors.md](06-errors.en.md), [08-ffi.md](08-ffi.en.md).
- Package and manifest authors: read §§1, 3, 4 and the [manifest specification](../manifest/README.md).
- Audit and gate reviewers: read §§6, 8 and the [diagnostics specification](../diagnostics/README.md).

- **REQ-MOD-01**: The normative requirements of this document are the items carrying `REQ-`, `ERR-`, or `BENCH-` identifiers in §3–§8; examples and "Note (non-normative)" blocks add no requirements.
- **REQ-MOD-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

This document follows the RFC 2119 terms of `AGENTS.md` R9: **MUST**, **MUST NOT**, **SHOULD**, **MAY**. Sections 1–5 are normative clauses; paragraphs marked "Note (non-normative)", code examples, and the summaries, verification guidance, and links in sections 6–9 introduce no new requirements.

| Term | 中文 | Meaning |
|---|---|---|
| package | 包 | The publishing and dependency unit declared by one `li.toml`. |
| compilation unit | 编译单元 (crate) | An independent compilation unit formed by one target and its root module. |
| module | 模块 | A namespace and visibility boundary. |
| visibility | 可见性 | The visibility scope of items, fields, and modules to other modules or packages. |
| prelude | 前奏 | The automatically imported set of stable `core` fundamentals. |
| module initialization | 模块初始化 | Initialization logic declared through an explicit `init` item and executed in dependency topological order. |
| entry | 入口 | A root-module free function marked `@entry(kind)`. |

### 2.2 Related Specifications

- [01-lexical.md](01-lexical.en.md): identifiers, NFC, shebang, and UTF-8 source-text rules.
- [02-grammar.md](02-grammar.en.md): module, import, item, visibility, and attribute grammar.
- [06-errors.md](06-errors.en.md): panic, exception, and task-boundary rules.
- [07-generics-traits-macros.md](07-generics-traits-macros.en.md): procedural-macro output and visibility checking.
- [08-ffi.md](08-ffi.en.md): external symbols and exported interfaces.
- [11-conditional-compilation.md](11-conditional-compilation.en.md): target configuration and cache keys.
- [Manifest and lockfile specification](../manifest/README.md), [permission model](../permissions/README.md), [diagnostics specification](../diagnostics/README.md), [gates specification](../gates/README.md).

## 3. Interface Contract

This chapter is the interface contract. Each subsection is one numbered clause `REQ-MOD-NN`; identifiers correspond one-to-one with the Chinese version. The tables, code blocks, and rule lists inside a subsection belong to that clause.

### 3.1 Packages, Targets, and Modules (REQ-MOD-10, formerly §1)

- A **package** (包) is the unit of publishing and dependency declared by one `li.toml`; a package may contain at most one library target (`[lib]`) and any number of binary targets (`[[bin]]`). Each target is an independent **compilation unit** (crate) whose root module is given by the manifest's `path` (see the [manifest specification](../manifest/README.md)).
- A **module** (模块) is a namespace and visibility boundary. Modules may be defined inline (`mod foo { ... }`) or by an external file (`mod foo;`).
- External module resolution: for a parent module at `path/to/bar.li`, `mod foo;` looks for `path/to/foo.li` and then `path/to/foo/mod.li`; for the root module, `mod foo;` looks in the root file's directory by the same rule. Multiple candidates or none is `LI-MOD-0001`.
- Module files **MUST** be UTF-8; the file name is the module identifier's NFC form plus `.li`. Module identifiers follow [01-lexical.md](01-lexical.en.md) §3 and may be non-ASCII.
- Declaring the same module twice is `LI-MOD-0002`; inline and external modules **MUST NOT** share a name. Modules may refer to each other's items (name resolution has no acyclicity requirement), but module `init` dependencies **MUST** be acyclic (§4).
- A module's items are visible to its child modules by default and not to outside modules unless the visibility rules of §2 are met.

```
src/main.li        # directory of the root module
src/foo.li         # candidate file for mod foo;
src/foo/mod.li     # candidate file for mod foo;
```

> **Note (non-normative)**: When both candidate paths exist it counts as "multiple candidates" and reports `LI-MOD-0001` per this specification; the file name uses the NFC form of the module identifier.

### 3.2 Visibility (REQ-MOD-11, formerly §2)

- Every item and struct field **MUST** carry explicit visibility ([02-grammar.md](02-grammar.en.md) §2):
  - `pub`: visible to any dependent package (if the enclosing module is externally reachable);
  - `pub(pkg)`: visible to all targets within the current package;
  - `pub(super)`: visible to the parent module and its descendants;
  - `priv`: visible only to the current module and its descendants.
- Enum variants inherit the enum's visibility and carry none; struct fields are independent; tuple struct fields are checked at construction and field access; trait items and trait-impl items carry no visibility (trait items are public with the trait).
- Every segment of a path **MUST** be visible; accessing an invisible item is `LI-VIS-0001`. If a type is visible but its field is not, field access or construction is `LI-VIS-0002`. Diagnostics **MUST NOT** leak details of invisible items (report "invisible or nonexistent").
- `use` imports are private by default; `pub use` re-exports. A re-export **MUST** respect the original item's visibility and **MUST NOT** make a `priv` item public (`LI-VIS-0003`).
- Visibility is checked after macro expansion and name resolution; procedural macros cannot bypass visibility (their output is checked as ordinary code).

| Visibility | Accessible scope |
|---|---|
| `pub` | Any dependent package (provided the enclosing module is externally reachable) |
| `pub(pkg)` | All targets within the current package |
| `pub(super)` | Parent module and its descendants |
| `priv` | Current module and its descendants |

### 3.3 Paths and Imports (REQ-MOD-12, formerly §3)

- Paths: `crate::` refers to the current compilation unit's root; `self::` the current module; `super::` the parent (using `super` in the root module is `LI-NAME-0001`); `Self::` inside the current impl or type; a bare path resolves from the current module scope and prelude; external packages start with a package alias (`alias::path`).
- `use` trees support aliases (`as`), globs (`::*`), and groups (`::{self, ...}`); a glob import conflicting with a local item is shadowed by the local item, two conflicting glob imports are `LI-NAME-0002`, and an explicit import conflict is `LI-NAME-0003`. Unused imports trigger a lint (warning by default).
- Package names and module names **MUST** be unique in their namespaces; shared type/value namespace rules for functions, types, constants, statics, and modules are frozen in the M1 resolution specification, but duplicate items **MUST** report `LI-NAME-0004`.
- Package name syntax: `[a-z][a-z0-9_-]*`, length 1–64; package aliases are identifiers (non-ASCII aliases may refer to ASCII-named dependencies). A dependency alias **MUST NOT** conflict with the current package name or reserved standard-library names (`LI-NAME-0005`).
- The automatically imported **prelude** contains only stable `core` fundamentals (`Option`, `Result`, `Some`, `None`, `Ok`, `Err`, common traits, etc.), whose exact list is frozen in the standard library specification; explicit imports may shadow prelude items.
- Name resolution results enter the query cache; cache keys include dependency versions or source IDs, feature flags, and the package graph.

| Path prefix | Meaning |
|---|---|
| `crate::` | Root of the current compilation unit |
| `self::` | Current module |
| `super::` | Parent module (using it in the root module is `LI-NAME-0001`) |
| `Self::` | Inside the current impl or type |
| `alias::` | External package addressed by package alias |
| Bare path | Resolved from the current module scope and prelude |

### 3.4 Module Initialization (REQ-MOD-13, formerly §4)

- Statics allow only constant initialization or zero initialization; the language has **no** implicit global constructors or static initialization running in link order.
- A module needing runtime initialization **MUST** declare one `init` item: `init name() [throws E | -> Result<(), E>] { ... }`; at most one `init` per module (`LI-MOD-0003`). `init` **MUST NOT** be `async` and **MUST NOT** take parameters.
- Initialization order is determined by **explicitly declared dependencies**: if module A's `init` calls or accesses non-constant state of module B, A **MUST** declare `B` via manifest or module dependency (see the [manifest specification](../manifest/README.md)); initialization runs in dependency topological order, with ties broken by bytewise module path. A cycle is `LI-MOD-0004`.
- Startup sequence for `@entry(main)`, `@entry(task)`, and `@entry(script)`: runtime startup → run `init` of reachable modules in topological order → call the entry function. If an `init` returns `Err` or throws an uncaught exception, the startup adapter prints a stable diagnostic code and exits non-zero without entering the entry function.
- `@entry(bare)` runs no module `init` and depends on no standard library runtime; bare-metal startup code performs only target-defined minimal setup (stack, BSS zeroing, etc.) and jumps to the entry.
- After an initialization failure, **MUST NOT** run any further `init` or entry; completed initializations are not required to be destructed in reverse (consistent with panic rules, see [06-errors.md](06-errors.en.md)).
- A library target's `init` does not run automatically when the library is depended on; only executable targets' startup sequences run it; a depended-on library may expose explicit initialization functions for the caller to invoke from its own `init`.

```li
init setup() -> Result<(), SetupError> {
    /* 中文：初始化逻辑在此执行；失败时启动适配器报告稳定诊断码并以非零码退出。 */
    /* English: Initialization runs here; on failure the startup adapter reports a stable diagnostic code and exits non-zero. */
    Ok(())
}
```

The example only shows the form of an `init` item; actual initialization functions must take no parameters, must not be `async`, and each module may declare at most one `init`.

### 3.5 Entry Points (REQ-MOD-14, formerly §5)

- Every executable target **MUST** have exactly one entry function marked `@entry(kind)`; zero entries is `LI-MOD-0005`, multiple entries is `LI-MOD-0006`. Library targets declare no entry (declaring one is `LI-MOD-0007`).
- An entry function **MUST** be a free function in the root module (not a method, generic, or `extern` import); signatures are checked by kind:

| Kind | Signature requirement | Caller and behavior |
|---|---|---|
| `main` | No parameters; returns `()`, `i32`, or `Result<(), E>`; may declare `throws E` | OS or platform startup adapter; `i32` is the exit code, `Ok(())`/`()` exits 0, `Err` and uncaught exceptions exit non-zero with a stable diagnostic |
| `bare` | No parameters, returns `!` (or a diverging `loop`); may be `unsafe`; links no standard library runtime | Bare-metal or kernel startup code jumps directly to it; no unwinding, no allocator; `panic=abort` is mandatory |
| `task` | No parameters; `async fn` or returns `impl Future<Output = ()>`; may `throws` | Target runtime or executor creates the main task and drives it to completion; uncaught panics follow the task-boundary rules of [06-errors.md](06-errors.en.md) |
| `script` | No parameters; returns `()`, `i32`, or `Result<(), E>`; may `throws` | Entry for script mode (a shebang first line is allowed, see [01-lexical.md](01-lexical.en.md) §1); arguments are obtained through explicit standard library APIs |

- The standard `@entry(main)` implementation initializes the self-built minimal runtime (arguments, environment, exit, stack protection), then calls module initializers; the core language itself requires no runtime, and unused portions of the runtime are removed by the linker.
- `main`/`script`/`task` may declare `throws` (only when the exceptions feature is enabled, see [06-errors.md](06-errors.en.md)); exceptions escaping the entry are reported by the startup adapter with a stable code and a non-zero exit.
- Entry functions **MUST NOT** be called explicitly (`LI-MOD-0008`); the same prohibition applies to `bare`/`task`. Tests may call ordinary functions directly from `@test` functions.
- Entry points do not alter ownership rules: parameters are constructed by the runtime and owned by the entry; threads, allocators, environment variables, files, and network access remain constrained by the [permission model](../permissions/README.md).
- Library targets without an entry may be depended on by other targets; an executable target may depend on library targets and call their public non-entry functions through explicit paths.

## 4. Process

This chapter describes the process for applying this specification and adds no semantic rules.

1. Build the module tree and determine package boundaries.
2. Resolve visibility and import paths.
3. Check import cycles and plan module initialization order.
4. Select the entry kind and validate `@entry` annotations.

- **REQ-MOD-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-MOD-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

### 5.1 Error Behavior and Diagnostics (ERR-MOD-01, formerly §6)

| Error code | Triggering condition (per this document) | Normative clause |
|---|---|---|
| `LI-MOD-0001` | Multiple candidates or no candidate for an external module | §1 |
| `LI-MOD-0002` | Same module declared twice, or inline and external modules share a name | §1 |
| `LI-MOD-0003` | More than one `init` declared in the same module | §4 |
| `LI-MOD-0004` | Cyclic module `init` dependencies | §4 |
| `LI-MOD-0005` | An executable target lacks an entry function | §5 |
| `LI-MOD-0006` | An executable target has multiple entry functions | §5 |
| `LI-MOD-0007` | A library target declares an entry | §5 |
| `LI-MOD-0008` | An entry function is called explicitly | §5 |
| `LI-NAME-0001` | Undeclared name, illegal path, or `super` in the root module | §3 |
| `LI-NAME-0002` | Two glob imports have a name conflict | §3 |
| `LI-NAME-0003` | Explicit import conflict | §3 |
| `LI-NAME-0004` | Duplicate item in the same namespace | §3 |
| `LI-NAME-0005` | Package alias conflicts with the current package name or a reserved name | §3 |
| `LI-VIS-0001` | Access to an invisible item | §2 |
| `LI-VIS-0002` | Access to or construction of an invisible field | §2 |
| `LI-VIS-0003` | Re-export attempting to expose a `priv` item | §2 |

When an entry signature does not satisfy the requirements of the §5 table, it is checked by entry-kind rules and a diagnostic is reported.

## 6. Permissions

This module defines no runtime capabilities and adds no permission kinds.

- **REQ-MOD-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Paired clauses and headings | Clause ID sets equal across languages; heading depth sequences identical | Run the check script in §9 | All documents | Exact counts; any miss fails | Any mismatch fails the gate |
| Error-code citations | Every cited code is registered | Run the check script in §9 | All error codes | Exact counts | Any unregistered code fails the gate |
| Performance thresholds | None in this document | Given by `BENCH-*` clauses of the [benchmark specification](../benchmarks/README.md) | Per benchmark spec | Per benchmark spec | Unmeasured claims MUST NOT be reported as passing |

- **BENCH-MOD-01**: This document has 10 clauses and 5 contract subsections; the counts **MUST** be equal in both languages. Measured by the §9 script over all documents; fallback is failure on unequal counts.

## 8. Compatibility and Versions

- This document is frozen at M0 (`spec_version: 0.1.0`, status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-MOD-80**: Version changes **MUST** record evidence per the [gate specification](../gates/README.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-MOD-01 | Automated script | Run the §9 script to compare clause IDs, acceptance-case IDs, and heading depth sequences across languages | Prints `ok=True` |
| AC-MOD-02 | Explicit test item | Visibility, import-cycle, and entry-kind cases cover §1–§5 | All cases pass with no unexpected failure |
| AC-MOD-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Verification focus

The following are testable checks derived from normative clauses; they are verification guidance and add no requirements. Gate requirements are governed by the [gates specification](../gates/README.md).

| Verification area | Clauses | Verification method (suggested) |
|---|---|---|
| External module resolution | §1 | Construct single-candidate, two-candidate, and zero-candidate directories, asserting `LI-MOD-0001` for two or zero candidates; verify NFC file names and the UTF-8 requirement. |
| Module duplication and naming | §1 | Declare the same module twice or share a name between inline and external modules, asserting `LI-MOD-0002`; verify cyclic item references between modules are allowed. |
| Visibility | §2 | Cover access boundaries for `pub`, `pub(pkg)`, `pub(super)`, and `priv`, asserting `LI-VIS-0001` through `0003`; confirm diagnostics do not leak invisible-item details. |
| Paths and imports | §3 | Cover path prefixes, glob and explicit import conflicts, package-alias conflicts, package-name length 1–64, and duplicate items, asserting `LI-NAME-0001` through `0005`. |
| Module initialization | §4 | Verify no implicit global constructors, topological order with bytewise tie-breaking, cycle detection `LI-MOD-0004`, no further `init` or entry after failure, and that a library target's `init` does not run automatically. |
| Entry constraints | §5 | Verify signature checks for the four entry kinds, zero/multiple entry diagnostics, library-target entry rejection, and explicit-call rejection `LI-MOD-0008`. |
| Startup sequence | §5 | For `main`/`task`/`script`, verify runtime startup, reachable module `init`, and entry call order; for `bare`, verify no `init` runs. |

### 9.2 Acceptance check script

```sh
python3 - <<'PY'
import re, sys
en = open('docs/language/10-modules-entry.en.md', encoding='utf-8').read()
zh = open('docs/language/10-modules-entry.zh-CN.md', encoding='utf-8').read()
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
rc = 'REQ-MOD'
ac = 'AC-MOD'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 10
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
