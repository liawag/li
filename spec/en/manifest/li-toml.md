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

## 1. Syntax

- `li.toml` is a TOML 1.0 subset: tables, inline tables, arrays, strings (basic/literal/multiline), integers, booleans; datetimes and floating-point config values are **not** supported (their presence is a manifest error). Keys are ASCII snake_case; files must be UTF-8 with `LF` newlines.
- Unknown tables, unknown keys, duplicate keys, type mismatches, and unknown enum values are manifest errors; error codes `LI-MANIFEST-0001` (syntax), `0002` (unknown key/table), `0003` (invalid value), `0004` (path escape or missing target).
- Values may reference workspace-relative paths; absolute paths, `..` escaping the package root, or host-specific paths **MUST NOT** appear (`LI-MANIFEST-0004`).

## 2. Top Level and `[package]`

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

## 3. Targets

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
- Optional `[build]` with `script` pointing to a package-local `build.li`; build extensions run under permission constraints in a non-VM sandbox. Without `[permissions.build]` the script performs no IO or process creation.

## 4. Dependencies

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

- Source forms are mutually exclusive: `path`, `git` (must pin `rev` to a full commit hash, or resolve `tag` into the lockfile), or `version` + `index` (content-addressed index).
- Optional keys: `package` (renamed dependency), `features` (additive features), `default-features` (bool), `optional` (bool), `index`, `rev`/`tag`/`branch` (branches discouraged for Git).
- `path` dependencies must not point outside the package root or escape via symlinks; `git` dependencies must record a commit hash and content digest; cycles fail during resolution.
- `[dev-dependencies]` do not participate in published builds; `[build-dependencies]` are only for build scripts and require `[permissions.build]`.
- Target-conditioned dependency table keys must be valid `@cfg` predicates evaluated per 11; unknown predicates are `LI-CFG-0001`.

## 5. Features

```toml
[features]
default = ["std"]
std = ["dep:codec"]
simd = []
```

- Feature values are arrays of dependency strings: `dep:name` enables an optional dependency; `name/feat` enables a dependency feature; bare `name` enables a local feature or the optional dependency of the same name.
- Reserved names `core`, `alloc`, `std`, `exceptions`, `gc`, `proc-macro` must not be defined (`LI-CFG-0003`); referencing an undeclared feature or a `dep:` of a non-optional dependency is `LI-CFG-0002`.

## 6. Build Profiles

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

## 7. Permissions

```toml
[permissions]
read = ["src/**"]
network = false
exec = false

[permissions.build]
exec = ["cc"]
read = ["build.rs"]
```

- Permission sets, defaults, path/host/command restrictions, and audit rules follow `spec/permissions/`; build scripts (`build.li`) have no capabilities by default.
- Procedural-macro and build-extension permissions are separate from normal package permissions; broader declarations must be shown in the publication audit and confirmed by the signer.

## 8. Bilingual Docs and Workspaces

```toml
[workspace]
members = ["crates/core", "crates/cli"]
```

- Workspace member paths must lie within the workspace root; a member cannot also declare itself an independent workspace root.
- `readme` and the files referenced by `description`/`description-zh` must ship with the package; public library docs and API alias requirements are in `spec/bilingual/`.
