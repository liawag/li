---
title: li.toml Specification
document_id: LI-SPEC-MANIFEST-010
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# `li.toml` Specification

## Abstract

This specification defines the syntax subset of the package manifest (清单) file `li.toml`, the top-level and `[package]` fields, targets, dependencies, features, build profiles, permission declarations, workspace and bilingual documentation requirements, and the associated failure behavior and error codes. Shared constraints for manifests and lockfiles are in [`README.md`](README.md).

## 1. Scope, Non-Goals, and Audience

### 1.1 Scope

- Defines the TOML 1.0 subset accepted for `li.toml`, key and path rules, required fields, configuration tables, and their error codes.
- This specification uses RFC 2119 terms (**MUST**, **MUST NOT**, **SHOULD**, **MAY**); paragraphs marked "non-normative" (非规范说明) add no requirements.

### 1.2 Non-Goals

- Does not define the lockfile format or resolution algorithm (see [`lockfile.md`](lockfile.md)).
- Does not define the capability list or sandbox implementation (see [`spec/permissions/README.md`](../permissions/README.md)).
- Does not define target triples, target features, or the complete semantics of `@cfg` predicates (see language specification 11).

### 1.3 Audience

Package authors, manifest-parser and dependency-resolution implementers, release and audit tool implementers, and specification reviewers.

### 1.4 Terminology

| Chinese | English | Meaning |
|---|---|---|
| 清单 | manifest | The `li.toml` file at the package root. |
| 目标 | target | Library, binary, or build-script build object declared in a package. |
| 依赖来源 | dependency source | One of three mutually exclusive forms: `path`, `git`, or `version` + `index`. |
| 可选依赖 | optional dependency | Dependency declared with `optional = true` and disabled by default. |
| 特性 | feature | Additive boolean switch enabling dependencies, dependency features, or local features. |
| 构建档位 | build profile | Configuration set for optimization, LTO, debug info, panic strategy, and related options. |
| 构建脚本 / 构建扩展 | build script / build extension | Controlled build extension defined by `build.li`. |
| 权限 | permission | Named capability plus parameter constraints, see [`spec/permissions/README.md`](../permissions/README.md). |
| 工作区 | workspace | Set of member packages aggregated by a root manifest. |

## 2. Syntax

- `li.toml` is a TOML 1.0 subset: tables, inline tables, arrays, strings (basic/literal/multiline), integers, booleans; datetimes and floating-point config values are **not** supported (their presence is a manifest error). Keys are ASCII snake_case; files **MUST** be UTF-8 with `LF` newlines.
- Unknown tables, unknown keys, duplicate keys, type mismatches, and unknown enum values are manifest errors; error codes `LI-MANIFEST-0001` (syntax), `LI-MANIFEST-0002` (unknown key/table), `LI-MANIFEST-0003` (invalid value), `LI-MANIFEST-0004` (path escape or missing target).
- Values may reference workspace-relative paths; absolute paths, `..` escaping the package root, or host-specific paths **MUST NOT** appear (`LI-MANIFEST-0004`).

See §10 for the failure-condition summary.

## 3. Top Level and `[package]`

```toml
manifest-version = 1
edition = "2026"

[package]
name = "example"
version = "0.1.0"
license = "Apache-2.0 OR MIT"
description = "Example package"
authors = ["Example <dev@example.invalid>"]
repository = "https://example.invalid/example"
description-zh = "示例包"          # Chinese description (optional; recommended as a pair with description)
keywords = ["example"]
categories = ["tooling"]
```

- Required: `name`, `version`, `edition`, `license`. `name` matches `[a-z][a-z0-9_-]*` (1–64); `version` is SemVer; `license` is an SPDX expression.
- `manifest-version` is currently `1`; `edition` is currently `"2026"`.
- When `description` and `description-zh` are both present they feed bilingual docs and indexes; public packages are encouraged to provide both.

## 4. Targets

```toml
[lib]
name = "example"
path = "src/lib.li"
crate-type = ["rlib"]

[[bin]]
name = "example-cli"
path = "src/main.li"

[build]
script = "build.li"
```

- At most one `[lib]`, path defaults to `src/lib.li`; `crate-type` allows `rlib`, `staticlib`, `cdylib`; with `proc-macro = true` only the `proc-macro` type is allowed and the source is a procedural macro.
- Multiple `[[bin]]` are allowed; path defaults to `src/main.li`; `name` is unique and valid.
- Optional `[build]` with `script` pointing to a package-local `build.li`; build extensions run under permission constraints in a non-VM sandbox. Without `[permissions.build]` the script **MUST NOT** perform any IO or process creation.

## 5. Dependencies

```toml
[dependencies]
math = { path = "../math", features = ["simd"] }
codec = { version = "^1.2", index = "company", optional = true, default-features = false }
net = { git = "https://example.invalid/net", rev = "0123456789abcdef0123456789abcdef01234567" }

[dev-dependencies]
harness = { path = "../harness" }

[target.'cfg(unix)'.dependencies]
posix = { version = "0.3", index = "default" }
```

- Source forms are mutually exclusive: `path`, `git` (**MUST** pin `rev` to a full commit hash, or resolve `tag` into the lockfile), or `version` + `index` (content-addressed index).
- Optional keys: `package` (renamed dependency), `features` (additive features), `default-features` (bool), `optional` (bool), `index`, `rev`/`tag`/`branch` (branches discouraged for Git).
- `path` dependencies **MUST NOT** point outside the package root or escape via symlinks; `git` dependencies **MUST** record a commit hash and content digest; cycles fail during resolution.
- `[dev-dependencies]` do not participate in published builds; `[build-dependencies]` are only for build scripts and require `[permissions.build]`.
- Target-conditioned dependency table keys **MUST** be valid `@cfg` predicates evaluated per 11; unknown predicates are `LI-CFG-0001`.

## 6. Features

```toml
[features]
default = ["std"]
std = ["dep:codec"]
simd = []
```

- Feature values are arrays of dependency strings: `dep:name` enables an optional dependency; `name/feat` enables a dependency feature; bare `name` enables a local feature or the optional dependency of the same name.
- Reserved names `core`, `alloc`, `std`, `exceptions`, `gc`, `proc-macro` **MUST NOT** be defined (`LI-CFG-0003`); referencing an undeclared feature or a `dep:` of a non-optional dependency is `LI-CFG-0002`.

## 7. Build Profiles

```toml
[profile.debug]
opt = 0
debug-info = true
panic = "unwind"

[profile.release]
opt = 3
lto = "thin"
panic = "unwind"
debug-info = false

[profile.aggressive]
opt = 3
lto = "fat"
panic = "abort"
```

- `opt` is 0–3; `lto` is `off`/`thin`/`fat`; `debug-info` is boolean; `panic` is `unwind`/`abort`; `alloc-error` is `abort`/`panic` (see 06).
- Unknown keys are errors; profiles conflicting with the target (e.g. requiring `unwind` on bare metal) fail at compile time with `LI-TARGET-0003`. All profile values enter provenance and cache keys.

## 8. Permissions

```toml
[permissions]
read = ["src/**"]
network = false
exec = false

[permissions.build]
exec = ["cc"]
read = ["build.rs"]
```

- Permission sets, defaults, path/host/command restrictions, and audit rules follow [`spec/permissions/README.md`](../permissions/README.md); build scripts (`build.li`) have no capabilities by default.
- Procedural-macro and build-extension permissions are separate from normal package permissions; broader declarations **MUST** be shown in the publication audit and confirmed by the signer.

## 9. Workspaces and Bilingual Documentation

```toml
[workspace]
members = ["crates/core", "crates/cli"]
```

- Workspace member paths **MUST** lie within the workspace root; a member **MUST NOT** also declare itself an independent workspace root.
- `readme` and the files referenced by `description`/`description-zh` **MUST** ship with the package; public library docs and API alias requirements are in [`spec/bilingual/README.md`](../bilingual/README.md).

## 10. Failure Behavior and Error Codes

### 10.1 Error Codes

| Error code | Trigger condition | Clause |
|---|---|---|
| `LI-MANIFEST-0001` | Manifest TOML syntax error | §2 |
| `LI-MANIFEST-0002` | Unknown key or unknown table | §2 |
| `LI-MANIFEST-0003` | Invalid value/type or unknown enum value | §2 |
| `LI-MANIFEST-0004` | Path escape (absolute path, `..` escaping package root, host-specific path, symlink escape) or missing target file | §2, §5 |
| `LI-CFG-0001` | Unknown `@cfg` predicate in a target-conditioned dependency key | §5 |
| `LI-CFG-0002` | Undeclared feature referenced, or `dep:` of a non-optional dependency | §6 |
| `LI-CFG-0003` | User defines a reserved feature name | §6 |
| `LI-TARGET-0003` | Build profile conflicts with the target (e.g. requiring `unwind` on bare metal) | §7 |

### 10.2 Failure Behavior

- Unknown tables, unknown keys, duplicate keys, type mismatches, and unknown enum values **MUST** be reported as manifest errors, never ignored (preventing typos from silently taking effect).
- Absolute paths, `..` paths escaping the package root, host-specific paths, and symlink escapes **MUST** be rejected (`LI-MANIFEST-0004`).
- A build script without `[permissions.build]` **MUST NOT** receive any IO or process-creation capability; capability denial follows the permission model (from M8 it reports `LI-PERM-*`; see [`spec/permissions/README.md`](../permissions/README.md)).
- When manifest parsing or validation fails, **MUST NOT** produce build artifacts; from M9, `li manifest check` performs unified validation (see [`README.md`](README.md) §4.1).

## 11. Verification and Conformance (Non-Normative)

- Syntax negative tests **should** cover unknown keys/tables (`LI-MANIFEST-0002`), duplicate keys, type mismatches and unknown enum values (`LI-MANIFEST-0003`), datetime and float values, non-UTF-8 input, and `CRLF` newlines.
- Path tests **should** cover absolute paths, `..` escaping the package root, host-specific paths, and symlink escapes, asserting `LI-MANIFEST-0004`.
- Feature tests **should** cover reserved-name rejection (`LI-CFG-0003`), undeclared feature references, and `dep:` of non-optional dependencies (`LI-CFG-0002`), plus the `dep:name`/`name/feat`/bare `name` spellings.
- Dependency tests **should** cover mutual exclusion of the three source forms, the full-commit-hash requirement for Git, `path` cycle rejection, and `@cfg` predicate validation (`LI-CFG-0001`).
- Profile tests **should** cover bare-metal target conflict with `panic = "unwind"` (`LI-TARGET-0003`) and profile values entering provenance and cache keys.
- Permission and workspace tests **should** cover build-script default lack of capabilities, publication-audit display of broader permissions with signer confirmation, and rejection of workspace member paths escaping the root.

## 12. Related Specifications

- [`README.md`](README.md): manifest and lockfile overview, determinism, and naming rules.
- [`lockfile.md`](lockfile.md): lockfile format and verification.
- [`spec/permissions/README.md`](../permissions/README.md): capability list, deny-by-default, and sandbox enforcement.
- [`spec/bilingual/README.md`](../bilingual/README.md): bilingual documentation, public API aliases, and publication checks.
- [`spec/diagnostics/codes.md`](../diagnostics/codes.md): error-code definitions.
- Language specification 11 (target configuration and conditional compilation): [`spec/language/11-conditional-compilation.md`](../language/11-conditional-compilation.md).
- Language specification 06 (error handling, panic, and allocation failure): [`spec/language/06-errors.md`](../language/06-errors.md).
