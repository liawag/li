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

English | [简体中文](li-toml.zh-CN.md)

## 1. Purpose and Non-Goals

This specification defines the syntax subset of the package manifest (清单) file `li.toml`, the top-level and `[package]` fields, targets, dependencies, features, build profiles, permission declarations, workspace and bilingual documentation requirements, and the associated failure behavior and error codes. Shared constraints for manifests and lockfiles are in [`README.md`](README.md).

### 1.1 Scope

- Defines the TOML 1.0 subset accepted for `li.toml`, key and path rules, required fields, configuration tables, and their error codes.
- This specification uses RFC 2119 terms (**MUST**, **MUST NOT**, **SHOULD**, **MAY**); paragraphs marked "non-normative" (非规范说明) add no requirements.

### 1.2 Non-Goals

- Does not define the lockfile format or resolution algorithm (see [`lockfile.md`](lockfile.en.md)).
- Does not define the capability list or sandbox implementation (see [`docs/permissions/README.md`](../permissions/README.md)).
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
| 权限 | permission | Named capability plus parameter constraints, see [`docs/permissions/README.md`](../permissions/README.md). |
| 工作区 | workspace | Set of member packages aggregated by a root manifest. |

- **REQ-TOML-01**: The normative requirements of this document are the items carrying `REQ-`, `ERR-`, or `BENCH-` identifiers in §3–§8; examples and "Note (non-normative)" blocks add no requirements.
- **REQ-TOML-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

Terminology follows the [glossary](../glossary/README.md); `MUST`, `MUST NOT`, `SHOULD`, and `MAY` are interpreted per §2.1 of that document, and module-specific terms are glossed in the other language at first use.

### 2.2 Related Specifications

- [`README.md`](README.md): manifest and lockfile overview, determinism, and naming rules.
- [`lockfile.md`](lockfile.en.md): lockfile format and verification.
- [`docs/permissions/README.md`](../permissions/README.md): capability list, deny-by-default, and sandbox enforcement.
- [`docs/bilingual/README.md`](../bilingual/README.md): bilingual documentation, public API aliases, and publication checks.
- [`docs/diagnostics/codes.en.md.md`](../diagnostics/codes.en.md): error-code definitions.
- Language specification 11 (target configuration and conditional compilation): [`docs/language/11-conditional-compilation.md`](../language/11-conditional-compilation.en.md).
- Language specification 06 (error handling, panic, and allocation failure): [`docs/language/06-errors.md`](../language/06-errors.en.md).

## 3. Interface Contract

This chapter is the interface contract. Each subsection is one numbered clause `REQ-TOML-NN`; identifiers correspond one-to-one with the Chinese version. The tables, code blocks, and rule lists inside a subsection belong to that clause.

### 3.1 Syntax (REQ-TOML-10, formerly §2)

- `li.toml` is a TOML 1.0 subset: tables, inline tables, arrays, strings (basic/literal/multiline), integers, booleans; datetimes and floating-point config values are **not** supported (their presence is a manifest error). Keys are ASCII snake_case; files **MUST** be UTF-8 with `LF` newlines.
- Unknown tables, unknown keys, duplicate keys, type mismatches, and unknown enum values are manifest errors; error codes `LI-MANIFEST-0001` (syntax), `LI-MANIFEST-0002` (unknown key/table), `LI-MANIFEST-0003` (invalid value), `LI-MANIFEST-0004` (path escape or missing target).
- Values may reference workspace-relative paths; absolute paths, `..` escaping the package root, or host-specific paths **MUST NOT** appear (`LI-MANIFEST-0004`).

See §10 for the failure-condition summary.

### 3.2 Top Level and `[package]` (REQ-TOML-11, formerly §3)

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

### 3.3 Targets (REQ-TOML-12, formerly §4)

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

### 3.4 Dependencies (REQ-TOML-13, formerly §5)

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

### 3.5 Features (REQ-TOML-14, formerly §6)

```toml
[features]
default = ["std"]
std = ["dep:codec"]
simd = []
```

- Feature values are arrays of dependency strings: `dep:name` enables an optional dependency; `name/feat` enables a dependency feature; bare `name` enables a local feature or the optional dependency of the same name.
- Reserved names `core`, `alloc`, `std`, `exceptions`, `gc`, `proc-macro` **MUST NOT** be defined (`LI-CFG-0003`); referencing an undeclared feature or a `dep:` of a non-optional dependency is `LI-CFG-0002`.

### 3.6 Build Profiles (REQ-TOML-15, formerly §7)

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

### 3.7 Permissions (REQ-TOML-16, formerly §8)

```toml
[permissions]
read = ["src/**"]
network = false
exec = false

[permissions.build]
exec = ["cc"]
read = ["build.rs"]
```

- Permission sets, defaults, path/host/command restrictions, and audit rules follow [`docs/permissions/README.md`](../permissions/README.md); build scripts (`build.li`) have no capabilities by default.
- Procedural-macro and build-extension permissions are separate from normal package permissions; broader declarations **MUST** be shown in the publication audit and confirmed by the signer.

### 3.8 Workspaces and Bilingual Documentation (REQ-TOML-17, formerly §9)

```toml
[workspace]
members = ["crates/core", "crates/cli"]
```

- Workspace member paths **MUST** lie within the workspace root; a member **MUST NOT** also declare itself an independent workspace root.
- `readme` and the files referenced by `description`/`description-zh` **MUST** ship with the package; public library docs and API alias requirements are in [`docs/bilingual/README.md`](../bilingual/README.md).

## 4. Process

This chapter describes the process for applying this specification and adds no semantic rules.

1. Parse the TOML subset, rejecting duplicate keys and unknown tables.
2. Parse `[package]`, targets, and dependencies per the field contract in §3.
3. Parse features, build profiles, permissions, and workspace settings.
4. Emit a normalized manifest object for lockfile generation and builds.

- **REQ-TOML-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-TOML-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

### 5.1 Failure Behavior and Error Codes (ERR-TOML-01, formerly §10)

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
- A build script without `[permissions.build]` **MUST NOT** receive any IO or process-creation capability; capability denial follows the permission model (from M8 it reports `LI-PERM-*`; see [`docs/permissions/README.md`](../permissions/README.md)).
- When manifest parsing or validation fails, **MUST NOT** produce build artifacts; from M9, `li manifest check` performs unified validation (see [`README.md`](README.md) §4.1).

## 6. Permissions

This module defines no runtime capabilities and adds no permission kinds.

- **REQ-TOML-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Paired clauses and headings | Clause ID sets equal across languages; heading depth sequences identical | Run the check script in §9 | All documents | Exact counts; any miss fails | Any mismatch fails the gate |
| Error-code citations | Every cited code is registered | Run the check script in §9 | All error codes | Exact counts | Any unregistered code fails the gate |
| Performance thresholds | None in this document | Given by `BENCH-*` clauses of the [benchmark specification](../benchmarks/README.md) | Per benchmark spec | Per benchmark spec | Unmeasured claims MUST NOT be reported as passing |

- **BENCH-TOML-01**: This document has 13 clauses and 8 contract subsections; the counts **MUST** be equal in both languages. Measured by the §9 script over all documents; fallback is failure on unequal counts.

## 8. Compatibility and Versions

- This document is frozen at M0 (`spec_version: 0.1.0`, status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-TOML-80**: Version changes **MUST** record evidence per the [gate specification](../gates/README.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-TOML-01 | Automated script | Run the §9 script to compare clause IDs, acceptance-case IDs, and heading depth sequences across languages | Prints `ok=True` |
| AC-TOML-02 | Explicit test item | Every field and value constraint in §3–§9 has valid and invalid samples, and invalid samples hit the matching code in the §5 table | All cases pass with no unexpected failure |
| AC-TOML-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Verification focus

- Syntax negative tests **should** cover unknown keys/tables (`LI-MANIFEST-0002`), duplicate keys, type mismatches and unknown enum values (`LI-MANIFEST-0003`), datetime and float values, non-UTF-8 input, and `CRLF` newlines.
- Path tests **should** cover absolute paths, `..` escaping the package root, host-specific paths, and symlink escapes, asserting `LI-MANIFEST-0004`.
- Feature tests **should** cover reserved-name rejection (`LI-CFG-0003`), undeclared feature references, and `dep:` of non-optional dependencies (`LI-CFG-0002`), plus the `dep:name`/`name/feat`/bare `name` spellings.
- Dependency tests **should** cover mutual exclusion of the three source forms, the full-commit-hash requirement for Git, `path` cycle rejection, and `@cfg` predicate validation (`LI-CFG-0001`).
- Profile tests **should** cover bare-metal target conflict with `panic = "unwind"` (`LI-TARGET-0003`) and profile values entering provenance and cache keys.
- Permission and workspace tests **should** cover build-script default lack of capabilities, publication-audit display of broader permissions with signer confirmation, and rejection of workspace member paths escaping the root.

### 9.2 Acceptance check script

```sh
python3 - <<'PY'
import re, sys
en = open('docs/manifest/li-toml.en.md', encoding='utf-8').read()
zh = open('docs/manifest/li-toml.zh-CN.md', encoding='utf-8').read()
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
rc = 'REQ-TOML'
ac = 'AC-TOML'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 13
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
