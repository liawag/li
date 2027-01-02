---
title: Target Configuration and Conditional Compilation
document_id: LI-SPEC-LANG-110
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# 11 Target Configuration and Conditional Compilation

English | [简体中文](11-conditional-compilation.zh-CN.md)

## 1. Purpose and Non-Goals

This document (`LI-SPEC-LANG-110`) is a normative specification of li language 0.1.0. It defines target triples (目标三元组) and machine-readable target descriptions (目标描述), target features (目标特性), structured conditional-compilation predicates (`@cfg`, `@cfg_attr`), package feature (包特性) switches, and query cache-key and build-reproducibility constraints. It is frozen at M0; the concrete file format of the target description database is frozen in M6.

- Target triples as Tier matrix index keys; how the target description content digest enters all cache keys and build provenance (构建来源证明).
- Namespaces and availability semantics of target features, and the prohibition on substituting host features for target features.
- Allowed inputs, syntax forms, determinism, and error classification of conditional-compilation predicates.
- Evaluation timing of `@cfg` and `@cfg_attr`, deletion semantics, and ordering relative to macro expansion.
- Additivity of package features, unification, reserved names, and the external interface description link.
- Required inputs of query cache keys and byte-level reproducibility requirements.

- Register, calling-convention, or ABI details of concrete target triples are not defined here; they are defined by the [Tier matrix](../targets/README.md) and target descriptions.
- Conditional compilation is not implemented as a text preprocessor; text token replacement, include directives, and grammar changes are not provided.
- The complete syntax of `li.toml` is not defined here; manifest fields follow the [li.toml specification](../manifest/li-toml.en.md).
- The machine-readable file format of the target description database is not defined here (frozen in M6).

- Compiler frontend and macro-expansion implementers: read §§2–3 and [02-grammar.md](02-grammar.en.md) §8.
- Compiler driver, cache, and target-description maintainers: read §§1, 5 and the [Tier matrix](../targets/README.md), [lockfile specification](../manifest/lockfile.en.md).
- Package authors and build engineers: read §§2–4 and the [li.toml specification](../manifest/li-toml.en.md).
- Audit and gate reviewers: read §§5, 6, 8 and the [permission model](../permissions/README.md), [diagnostics specification](../diagnostics/README.md).

- **REQ-CFG-01**: The normative requirements of this document are the items carrying `REQ-`, `ERR-`, or `BENCH-` identifiers in §3–§8; examples and "Note (non-normative)" blocks add no requirements.
- **REQ-CFG-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

This document follows the RFC 2119 terms of `AGENTS.md` R9: **MUST**, **MUST NOT**, **SHOULD**, **MAY**. Sections 1–6 are normative clauses; paragraphs marked "Note (non-normative)", code examples, and the summaries, verification guidance, and links in sections 7–9 introduce no new requirements.

| Term | 中文 | Meaning |
|---|---|---|
| target triple | 目标三元组 | A target identifier of the form `<arch>-<vendor>-<os>-<abi>`, the Tier matrix index key. |
| target description | 目标描述 | The machine-readable target attributes and feature set, with a content digest. |
| target feature | 目标特性 | A boolean capability declared by the target description, grouped by namespace. |
| conditional compilation | 条件编译 | The mechanism that retains or removes syntax-tree nodes based on explicit build configuration. |
| package feature | 包特性 | An additive boolean switch declared in `[features]` of the manifest. |
| build profile | 构建档位 | One of `debug`, `release`, or `aggressive`. |
| query cache key | 查询缓存键 | The key identifying the complete input set of a query result. |
| cross-compilation | 交叉编译 | Compilation producing artifacts for a different target platform on a host platform. |

### 2.2 Related Specifications

- [01-lexical.md](01-lexical.en.md): token and attribute lexical foundations.
- [02-grammar.md](02-grammar.en.md): allowed positions and grammar of `@cfg` and `@cfg_attr`.
- [07-generics-traits-macros.md](07-generics-traits-macros.en.md): procedural-macro declaration, query caching, and reproducibility.
- [08-ffi.md](08-ffi.en.md): external interface descriptions recording features and `@cfg` conditions.
- [09-numerics-strings.md](09-numerics-strings.en.md): semantics of `float.*` and `simd.*` target features.
- [Tier matrix](../targets/README.md), [li.toml specification](../manifest/li-toml.en.md), [lockfile specification](../manifest/lockfile.en.md), [permission model](../permissions/README.md), [diagnostics specification](../diagnostics/README.md), [error-code registry](../diagnostics/codes.en.md), [gates specification](../gates/README.md).

## 3. Interface Contract

This chapter is the interface contract. Each subsection is one numbered clause `REQ-CFG-NN`; identifiers correspond one-to-one with the Chinese version. The tables, code blocks, and rule lists inside a subsection belong to that clause.

### 3.1 Target Identity and Target Descriptions (REQ-CFG-10, formerly §1)

- Each compilation target is uniquely determined by a **target triple** (of the form `<arch>-<vendor>-<os>-<abi>`) and a machine-readable **target description**. The target triple is the index key of the Tier matrix (`docs/targets/`); target descriptions are shipped with the self-built toolchain and include: architecture, bit width, endianness, ABI, OS family, pointer width, available target features, default layout parameters, and supported targets and execution environments.
- Full target triple examples: `x86_64-unknown-linux-gnu`, `aarch64-apple-darwin`, `x86_64-pc-windows-msvc`, `riscv64gc-unknown-none-elf`, `thumbv7em-none-eabihf` (bare metal).
- **Target features** are a namespaced set of boolean capabilities declared by the target description:

| Feature family | Meaning |
|---|---|
| `threads` | Operating-system thread support exists |
| `atomic.8`, `atomic.16`, `atomic.32`, `atomic.64`, `atomic.128`, `atomic.fence` | Atomic instructions of that width and fences |
| `float.f16`, `float.f32`, `float.f64`, `float.f128` | Hardware or toolchain-enabled software float support |
| `simd.64`, `simd.128`, `simd.256`, `simd.512` | Fixed-width SIMD availability (affects code generation only, never semantics; see [09-numerics-strings.md](09-numerics-strings.en.md) §4) |
| `unwind` | The target supports a non-local unwinding runtime |
| `alloc`, `std` | The target has the self-built global allocator and the full standard library platform layer |
| `os`, `bare_metal`, `uefi`, etc. | System capability flags |

- A target description has a content digest (hash); the digest enters all cache keys and build provenance. The compiler **MUST NOT** substitute host features for target features (when cross-compiling, target and host differ).

```li
/* 中文：目标查询示例（非规范）：target::has("float.f128") 与 @cfg(target_has("float.f128")) 使用相同查询结果。 */
/* English: Target query example (non-normative): target::has("float.f128") and @cfg(target_has("float.f128")) use the same query result. */
```

The code block only illustrates the query form; actual `target::*` queries are in §2.

### 3.2 Build Configuration and Predicates (REQ-CFG-11, formerly §2)

- Conditional-compilation predicates (CFG predicates) read only **explicit build configuration**: the selected target triple and target description, package feature set (`[features]` in `li.toml`), build profile, and explicit options. They **MUST NOT** implicitly read host environment variables, hostname, time, randomness, or the network.
- Predicate syntax (inside `@cfg(...)` and `@cfg_attr(...)`):

| Predicate form | Semantics | Error behavior |
|---|---|---|
| `all(p1, p2, ...)` | All true; empty `all()` is true | Syntax error or unknown predicate is `LI-CFG-0001` |
| `any(p1, p2, ...)` | Any true; empty `any()` is false | Syntax error or unknown predicate is `LI-CFG-0001` |
| `not(p)` | Logical negation | Syntax error or unknown predicate is `LI-CFG-0001` |
| `feature = "name"` | Package feature enabled; `name` **MUST** be declared in the manifest (or be an implicit optional-dependency feature) | Undeclared is `LI-CFG-0002` |
| `target_os`, `target_arch`, `target_family`, `target_env`, `target_vendor`, `target_abi` with `= "..."` | Exact match against the target description | Wrong argument type is `LI-CFG-0001` |
| `target_endian = "little" \| "big"` | Target endianness | Wrong argument type is `LI-CFG-0001` |
| `target_pointer_width = "16" \| "32" \| "64" \| "128"` | Target pointer width | Wrong argument type is `LI-CFG-0001` |
| `target_has("feature.name")` | Target feature exists | Unknown feature name is `LI-CFG-0001` |
| `panic = "abort" \| "unwind"` | Panic strategy of the current build profile | Wrong argument type is `LI-CFG-0001` |
| `unwind = "true" \| "false"` | Unwinding strategy of the current build profile | Wrong argument type is `LI-CFG-0001` |
| `profile = "debug" \| "release" \| "aggressive"` | Build profile | Wrong argument type is `LI-CFG-0001` |
| `test = "true" \| "false"` | Test build | Wrong argument type is `LI-CFG-0001` |
| `proc_macro = "true" \| "false"` | Whether the current target is compiled as a procedural-macro package | Wrong argument type is `LI-CFG-0001` |

- Predicate short-circuit evaluation results **MUST** be deterministic: the same configuration inputs yield the same result on any machine at any time. Unknown predicates, wrong argument types, and syntax errors are `LI-CFG-0001`.
- `target::has("name")` is a constant function or constant expression in the built-in `target` module returning the same value as `@cfg(target_has("name"))`; `target::os()`, `target::arch()`, `target::endian()`, `target::pointer_width()`, and `target::features()` return compile-time constant descriptions for use in runtime code and generic bounds. Unknown feature names also report `LI-CFG-0001`.

```li
@cfg(all(target_os = "linux", feature = "std"))
fn linux_std_init() { }

@cfg(any(target_arch = "x86_64", target_arch = "aarch64"))
fn desktop_entry() { }

@cfg(not(target_has("float.f128")))
fn fallback_math() { }
```

The example only shows predicate composition forms; predicates may read only the explicit build configuration listed in §2.

### 3.3 `@cfg` and `@cfg_attr` (REQ-CFG-12, formerly §3)

- `@cfg(pred)` may appear on items, statements, and match arms ([02-grammar.md](02-grammar.en.md) §8). If true, the node is kept and undergoes post-parse name resolution, type checking, and code generation; if false, the node is **removed** and its interior undergoes no name resolution, type checking, borrow checking, or code generation.
- A removed node **MUST** still pass lexing and parsing; lexical or syntax errors are not ignored because `@cfg` is false. Semantic errors (unresolved names, type errors, borrow errors) inside removed nodes are not reported.
- `@cfg_attr(pred, attr)` is equivalent to writing `attr` when `pred` is true and to nothing when false. `attr` **MUST** be a legal built-in attribute; `@cfg_attr` may nest and may generate `@cfg`, expanded outside-in. It **MUST NOT** be used to generate procedural-macro attributes.
- Multiple `@cfg` on one node combine by logical AND. Order of `@cfg` and macro expansion: declarative macros expand first to produce nodes, then `@cfg` and `@cfg_attr` are evaluated on the nodes; macro invocations removed by `@cfg` are not expanded.
- `@cfg` on a `use` item removes the import with the item; on a statement, the enclosing block must remain valid after removal; on a match arm, remaining arms must pass exhaustiveness checking again.
- Conditional compilation **MUST NOT** change grammar, keywords, or token meanings and is **not** a text preprocessor: no macro-style token replacement or include directives. Cross-platform code should switch at item/statement/match-arm granularity with `@cfg`.

```li
@cfg(feature = "std")
use std::io::File;

@cfg_attr(feature = "std", inline)
fn helper() { }
```

The example only shows the spelling of `@cfg` and `@cfg_attr`; when `@cfg` is false the node must still pass lexing and parsing but does not undergo semantic checking.

### 3.4 Package Features (REQ-CFG-13, formerly §4)

- Package features are declared under `[features]` in `li.toml`; each feature is a boolean switch, disabled by default, and a package may declare a `default` feature enabled by default. Features are **additive**: enabling one feature **MUST NOT** require disabling another (no negative features).
- Dependencies may specify enabled features (`features = [...]`); feature unification runs over the resolved dependency graph. The same package may have different feature sets under different build targets; the exact resolved feature set per target enters the lockfile, build provenance, and cache keys.
- Optional dependencies implicitly create a same-named feature; the `dep:name` syntax disables the implicit feature (concrete manifest syntax in the [li.toml specification](../manifest/li-toml.en.md)).
- Enabling an undeclared feature is `LI-CFG-0002`; standard-library reserved feature names (`core`, `alloc`, `std`, `exceptions`, `gc`, `proc-macro`, etc.) are declared by the standard library specification, and user packages **MUST NOT** redefine reserved names (`LI-CFG-0003`).
- Feature switches can change exported symbols, layout, and behavior; a published package's external interface description **MUST** record the features and `@cfg` conditions the interface requires, and linking selects the matching interface description under the resolved feature set (see [08-ffi.md](08-ffi.en.md) §6).

```toml
[features]
default = ["std"]
std = []
simd = ["dep:simd-backend"]
```

The example only illustrates `[features]` syntax; reserved-name and undeclared-feature errors are in §6.

### 3.5 Caching and Reproducibility (REQ-CFG-14, formerly §5)

- Query cache keys **MUST** include:

| Input category | Required content |
|---|---|
| Sources and dependencies | Compilation-unit source content hashes; dependency package source IDs, versions, and feature sets |
| Target | Target triple, target-description hash, target feature set |
| Conditions and options | Current `@cfg` evaluation results; build profile; semantically relevant options |
| Toolchain and mode | Compiler version and protocol version; `--test` and `--proc-macro` flags |

- Any build input absent from the cache key is a defect; the compiler **MUST NOT** cache query results incompatible across configurations.
- Given the same sources, dependencies, target description, feature set, and options, build outputs **MUST** be byte-for-byte reproducible (timestamps, paths, and host information must not enter artifacts except under explicit debug options and never in published artifacts).
- Parallel and incremental compilation **MUST NOT** change `@cfg` evaluation results; target configuration is immutable within a compilation unit.

## 4. Process

This chapter describes the process for applying this specification and adds no semantic rules.

1. Read the target description and package features declared in the manifest.
2. Evaluate `@cfg` and `@cfg_attr` predicates.
3. Strip items that do not satisfy predicates and check the remaining code.
4. Compute and validate deterministic cache keys.

- **REQ-CFG-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-CFG-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

### 5.1 Errors (ERR-CFG-01, formerly §6)

| Error code | Triggering condition | Diagnostic requirement |
|---|---|---|
| `LI-CFG-0001` | Predicate syntax error, unknown predicate, wrong argument type, or unknown target feature | Point at the predicate; suggest available target features or feature names when available |
| `LI-CFG-0002` | Enabling or referencing an undeclared package feature | Point at the predicate; suggest available feature names when available |
| `LI-CFG-0003` | User package redefines a reserved feature name | Point at the reserved-name definition in the manifest |
| `LI-CFG-0004` | Nonexistent target triple, or missing or digest-mismatched target description | Point at the target triple or target-description reference |

Errors **MUST** point at the predicate and offer available target-feature or feature-name suggestions when available.

## 6. Permissions

This module defines no runtime capabilities and adds no permission kinds.

Target queries and `@cfg` read only compiler built-in target descriptions and manifest declarations, granting no build-time file or network access.

- **REQ-CFG-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Paired clauses and headings | Clause ID sets equal across languages; heading depth sequences identical | Run the check script in §9 | All documents | Exact counts; any miss fails | Any mismatch fails the gate |
| Error-code citations | Every cited code is registered | Run the check script in §9 | All error codes | Exact counts | Any unregistered code fails the gate |
| Performance thresholds | None in this document | Given by `BENCH-*` clauses of the [benchmark specification](../benchmarks/README.md) | Per benchmark spec | Per benchmark spec | Unmeasured claims MUST NOT be reported as passing |

- **BENCH-CFG-01**: This document has 10 clauses and 5 contract subsections; the counts **MUST** be equal in both languages. Measured by the §9 script over all documents; fallback is failure on unequal counts.

## 8. Compatibility and Versions

- This document is frozen at M0 (`spec_version: 0.1.0`, status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-CFG-80**: Version changes **MUST** record evidence per the [gate specification](../gates/README.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-CFG-01 | Automated script | Run the §9 script to compare clause IDs, acceptance-case IDs, and heading depth sequences across languages | Prints `ok=True` |
| AC-CFG-02 | Explicit test item | `@cfg` truth-table and cache-key determinism cases cover §2–§5 | All cases pass with no unexpected failure |
| AC-CFG-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Verification focus

The following are testable checks derived from normative clauses; they are verification guidance and add no requirements. Gate requirements are governed by the [gates specification](../gates/README.md).

| Verification area | Clauses | Verification method (suggested) |
|---|---|---|
| Target descriptions and digests | §1 | Check target-description fields and content digest; verify the digest enters cache keys and build provenance; verify host features are not substituted during cross-compilation. |
| Target feature namespaces | §1 | Check query results for `threads`, `atomic.*`, `float.*`, `simd.*`, `unwind`, `alloc`/`std`, and system capability flags. |
| Predicate semantics and determinism | §2 | Test empty `all()` true, empty `any()` false, `not`, short-circuiting, unknown predicate and unknown target feature hitting `LI-CFG-0001`, and deterministic results. |
| `target::*` queries | §2 | Compare `target::has("name")` with `@cfg(target_has("name"))`; test unknown feature names hitting `LI-CFG-0001`. |
| `@cfg` deletion semantics | §3 | Verify removed nodes still pass lexing and parsing, report no semantic errors, and do not expand macro calls; verify match arms re-check exhaustiveness. |
| `@cfg_attr` | §3 | Test nesting, generating `@cfg`, outside-in expansion; reject illegal built-in attributes and procedural-macro attribute generation. |
| Package features | §4 | Verify additivity, dependency unification, implicit optional-dependency features and `dep:name`, undeclared features hitting `LI-CFG-0002`, and reserved-name conflicts hitting `LI-CFG-0003`. |
| Caching and reproducibility | §5 | Check all required cache-key inputs; compare repeated builds byte for byte; compare `@cfg` results under parallel and incremental builds; target configuration is immutable. |
| Errors and diagnostics | §6 | Assert error locations and available suggestions for the four `LI-CFG-*` classes. |

### 9.2 Acceptance check script

```sh
python3 - <<'PY'
import re, sys
en = open('docs/language/11-conditional-compilation.en.md', encoding='utf-8').read()
zh = open('docs/language/11-conditional-compilation.zh-CN.md', encoding='utf-8').read()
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
rc = 'REQ-CFG'
ac = 'AC-CFG'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 10
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
