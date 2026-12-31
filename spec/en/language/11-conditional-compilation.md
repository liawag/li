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

## 1. Target Identity and Target Descriptions

- Each compilation target is uniquely determined by a **target triple** (of the form `<arch>-<vendor>-<os>-<abi>`) and a machine-readable **target description**. The target triple is the index key of the Tier matrix (`spec/targets/`); target descriptions are shipped with the self-built toolchain and include: architecture, bit width, endianness, ABI, OS family, pointer width, available target features, default layout parameters, and supported targets and execution environments.
- Full target triple examples: `x86_64-unknown-linux-gnu`, `aarch64-apple-darwin`, `x86_64-pc-windows-msvc`, `riscv64gc-unknown-none-elf`, `thumbv7em-none-eabihf` (bare metal).
- **Target features** are a namespaced set of boolean capabilities declared by the target description:
  - `threads`: operating-system thread support exists;
  - `atomic.8`, `atomic.16`, `atomic.32`, `atomic.64`, `atomic.128`, `atomic.fence`: atomic instructions of that width and fences;
  - `float.f16`, `float.f32`, `float.f64`, `float.f128`: hardware or toolchain-enabled software float support;
  - `simd.64`, `simd.128`, `simd.256`, `simd.512`: fixed-width SIMD availability (affects code generation only, never semantics, see 09 §4);
  - `unwind`: the target supports a non-local unwinding runtime;
  - `alloc`, `std`: the target has the self-built global allocator and the full standard library platform layer;
  - `os`, `bare_metal`, `uefi`, and similar system capability flags.
- A target description has a content digest (hash); the digest enters all cache keys and build provenance. The compiler **MUST NOT** substitute host features for target features (when cross-compiling, target and host differ).

## 2. Build Configuration and Predicates

- Conditional-compilation predicates (CFG predicates) read only **explicit build configuration**: the selected target triple and target description, package feature set (`[features]` in `li.toml`), build profile, and explicit options. They **MUST NOT** implicitly read host environment variables, hostname, time, randomness, or the network.
- Predicate syntax (inside `@cfg(...)` and `@cfg_attr(...)`):
  - `all(p1, p2, ...)`, `any(p1, p2, ...)`, `not(p)`; empty `all()` is true and empty `any()` is false;
  - `feature = "name"`: package feature enabled; `name` **MUST** be declared in the manifest (or be an implicit optional-dependency feature), otherwise `LI-CFG-0002`;
  - `target_os = "..."`, `target_arch = "..."`, `target_family = "..."`, `target_env = "..."`, `target_vendor = "..."`, `target_abi = "..."`: exact match against the target description;
  - `target_endian = "little" | "big"`, `target_pointer_width = "16" | "32" | "64" | "128"`;
  - `target_has("feature.name")`: target feature exists; an unknown feature name is `LI-CFG-0001`;
  - `panic = "abort" | "unwind"`, `unwind = "true" | "false"`: the current build profile's unwinding strategy;
  - `profile = "debug" | "release" | "aggressive"`: build profile;
  - `test = "true" | "false"`: test build;
  - `proc_macro = "true" | "false"`: whether the current target is compiled as a procedural-macro package.
- Predicate evaluation **MUST** be deterministic: the same configuration inputs yield the same result on any machine at any time. Unknown predicates, wrong argument types, and syntax errors are `LI-CFG-0001`.
- `target::has("name")` is a constant function/constant expression in the built-in `target` module returning the same value as `@cfg(target_has("name"))`; `target::os()`, `target::arch()`, `target::endian()`, `target::pointer_width()`, and `target::features()` return compile-time constant descriptions for use in runtime code and generic bounds. Unknown feature names also report `LI-CFG-0001`.

## 3. `@cfg` and `@cfg_attr`

- `@cfg(pred)` may appear on items, statements, and match arms (02 §8). If true, the node is kept and undergoes post-parse name resolution, type checking, and code generation; if false, the node is **removed** and its interior undergoes no name resolution, type checking, borrow checking, or code generation.
- A removed node **MUST** still pass lexing and parsing; lexical/syntax errors are not ignored because `@cfg` is false. Semantic errors (unresolved names, type errors, borrow errors) inside removed nodes are not reported.
- `@cfg_attr(pred, attr)` is equivalent to writing `attr` when `pred` is true and to nothing when false. `attr` **MUST** be a legal built-in attribute; `@cfg_attr` may nest and may generate `@cfg`, expanded outside-in. It **MUST NOT** generate procedural-macro attributes.
- Multiple `@cfg` on one node combine by logical AND. Order of `@cfg` and macro expansion: declarative macros expand first to produce nodes, then `@cfg` and `@cfg_attr` are evaluated on the nodes; macro invocations removed by `@cfg` are not expanded.
- `@cfg` on a `use` item removes the import with the item; on a statement, the enclosing block must remain valid after removal; on a match arm, remaining arms must pass exhaustiveness checking again.
- Conditional compilation **MUST NOT** change grammar, keywords, or token meanings and is **not** a text preprocessor: no macro-style token replacement or include directives. Cross-platform code switches at item/statement/match-arm granularity with `@cfg`.

## 4. Package Features

- Package features are declared under `[features]` in `li.toml`; each feature is a boolean switch, disabled by default, and a package may declare a `default` feature enabled by default. Features are **additive**: enabling one **MUST NOT** require disabling another (no negative features).
- Dependencies may specify enabled features (`features = [...]`); feature unification runs over the resolved dependency graph. The same package may have different feature sets under different build targets; the exact resolved feature set per target enters the lockfile, build provenance, and cache keys.
- Optional dependencies implicitly create a same-named feature; the `dep:name` syntax disables the implicit feature (concrete manifest syntax in `manifest/li-toml.md`).
- Enabling an undeclared feature is `LI-CFG-0002`; standard-library reserved feature names (`core`, `alloc`, `std`, `exceptions`, `gc`, `proc-macro`, etc.) are declared by the standard library specification, and user packages **MUST NOT** redefine reserved names (`LI-CFG-0003`).
- Feature switches can change exported symbols, layout, and behavior; a published package's external interface description **MUST** record the features and `@cfg` conditions the interface requires, and linking selects the matching interface description under the resolved feature set (see 08 §6).

## 5. Caching and Reproducibility

- Query cache keys **MUST** include: compilation-unit source content hashes, dependency package source IDs/versions/feature sets, target triple and target-description hash, target feature set, the current `@cfg` evaluation results, build profile and semantically relevant options, compiler version and protocol version, and `--test`/`--proc-macro` flags.
- Any build input absent from the cache key is a defect; the compiler **MUST NOT** cache query results incompatible across configurations.
- Given the same sources, dependencies, target description, feature set, and options, build outputs **MUST** be byte-for-byte reproducible (timestamps, paths, and host information must not enter artifacts except under explicit debug options and never in published artifacts).
- Parallel and incremental compilation **MUST NOT** change `@cfg` evaluation results; target configuration is immutable within a compilation unit.

## 6. Errors

- `LI-CFG-0001`: predicate syntax error/unknown predicate/unknown target feature; `LI-CFG-0002`: undeclared package feature; `LI-CFG-0003`: reserved feature name conflict; `LI-CFG-0004`: nonexistent target triple or missing/digest-mismatched target description. Errors must point at the predicate and offer available target-feature/feature-name suggestions when available.
