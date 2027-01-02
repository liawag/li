---
title: Lockfile Specification
document_id: LI-SPEC-MANIFEST-020
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# Lockfile Specification

## Abstract

This specification defines the format, structure, ordering rules, source forms, update and verification requirements, and error codes of the lockfile (锁文件) `li.lock`, guaranteeing reproducibility and auditability of dependency resolution. Shared constraints for manifests and lockfiles are in [`README.md`](README.md).

## 1. Scope, Non-Goals, and Audience

### 1.1 Scope

- Defines the fixed filename of `li.lock`, its TOML subset, top-level structure, field semantics, deterministic ordering, source forms, and checksums.
- Specifies build-time verification, explicit updates, release bundling, and rejection of malicious lockfiles.
- This specification uses RFC 2119 terms (**MUST**, **MUST NOT**, **SHOULD**, **MAY**); paragraphs marked "non-normative" (非规范说明) add no requirements.

### 1.2 Non-Goals

- Does not define manifest `li.toml` syntax and fields (see [`li-toml.md`](li-toml.md)).
- Does not define the dependency resolver's version-selection algorithm or index protocol (to be added by M8–M9 specifications).
- Does not define the capability list or sandbox enforcement (see [`spec/permissions/README.md`](../permissions/README.md)).

### 1.3 Audience

Dependency-resolver and package-management implementers, build and release tool implementers, supply-chain auditors, and specification reviewers.

### 1.4 Terminology

| Chinese | English | Meaning |
|---|---|---|
| 锁文件 | lockfile | Resolution record fixed-named `li.lock`. |
| 解析 | resolution | Process determining the exact dependency graph from the manifest, dependency contents, and index snapshot. |
| 根条目 | root entry | `[[root]]`, recording the resolution of one build target. |
| 包条目 | package entry | `[[package]]`, recording one resolved package (including transitive dependencies). |
| 来源形式 | source form | `index+<url>`, `git+<url>?rev=<commit>`, or `path+<relative-path>`. |
| 校验和 | checksum | Content-addressed digest; path dependencies must carry one as well. |
| 目标描述哈希 | target description hash | Hash of the toolchain target description used for cross-target reproducibility checks. |
| 依赖边 | dependency edge | A `<name> <version>` record in `dependencies`. |
| 签名者 | signer | Identity recorded in `[metadata]` that signs the lockfile. |

## 2. Format and Document Structure

### 2.1 Format and Generation Rules

- The lockfile is always named `li.lock`, uses a TOML 1.0 subset, is UTF-8 with `LF` newlines; the top level allows only `lock-version`, `[[package]]`, `[[root]]`, and `[metadata]`.
- `lock-version = 1`. Lockfiles **MUST** be tool-generated and **MUST NOT** be hand-edited; readers/editors **MUST** tolerate field reordering, while writers **MUST** normalize in the order below.
- The lockfile records: every resolved package (including transitive dependencies) with name, version, source, content checksum, enabled features, dependency edges, target triple and target description hash, build profile and semantic options, permission summary, and signer information.
- Lockfiles **MUST NOT** contain timestamps, hostnames, absolute paths, environment variables, or network metadata; re-resolution of identical inputs **MUST** be byte-identical.

### 2.2 Top-Level Keys

| Key | Form | Purpose |
|---|---|---|
| `lock-version` | Integer | Lockfile format version; currently `1`. |
| `[[root]]` | Array of tables | One root resolution record per build target. |
| `[[package]]` | Array of tables | One record per resolved package (including transitive dependencies). |
| `[metadata]` | Table | Lockfile metadata (such as the signer). |

### 2.3 Example

```toml
lock-version = 1

[[root]]
name = "example"
version = "0.1.0"
target = "x86_64-unknown-linux-gnu"
target-desc-hash = "sha256:..."
profile = "release"
features = ["default", "std"]
permissions = ["read"]

[[package]]
name = "codec"
version = "1.2.3"
source = "index+https://example.invalid/index"
checksum = "sha256:..."        # content-addressed digest
features = ["simd"]
dependencies = ["math 0.4.1"]

[[package]]
name = "math"
version = "0.4.1"
source = "path+../math"
checksum = "sha256:..."

[metadata]
lock-signer = "li-dev"
lock-pubkey = "<64-hex-digit Ed25519 public key>"
lock-signature = "<128-hex-digit Ed25519 signature>"
```

### 2.4 Ordering and Normalization

- Ordering: `[[root]]` by the byte order of `name`, `version`, `target`; `[[package]]` by `name`, `version`, `source`; `dependencies` and `features` in ascending byte order.

### 2.5 Source Forms and Checksums

- `source` forms: `index+<url>` (content-addressed index), `git+<url>?rev=<commit>`, `path+<relative-path>` (relative to package root, no `..` escape); `checksum` is a content digest and path dependencies **MUST** also carry checksums (preventing silent changes; enforced from M9).

### 2.6 Root Entries

- `[[root]]` records the resolution for each build target; one lockfile may hold multiple roots (workspace members/multiple targets). `target-desc-hash` and target feature set guarantee cross-target reproducibility.

### 2.7 Dependency Edges

- Dependency edges in `dependencies` use `<name> <version>` (version is mandatory when multiple versions of a name coexist); optional dependencies appear only when enabled and are listed in `features`.

## 3. Updates and Verification

### 3.1 Build-Time Verification

- At build time `li` **MUST** verify: the lockfile agrees with the manifest, all checksums match, signers are valid (signature verification on by default), and the target description hash exists and matches the current toolchain's target description. Any failure rejects the build with a stable error code.

### 3.2 Explicit Updates

- Only an explicit update command (`li update`, implemented in M9) may rewrite the lockfile; content **MUST NOT** change when dependencies are unchanged. Adding dependencies, enabling new features, or changing targets **MUST** produce a lock diff shown in the audit.
- A signed lockfile (carrying `lock-signature`) **MUST NOT** be silently rewritten without `--key`: when the resolved result is byte-identical to the existing lockfile body before `[metadata]`, the original file is kept and `unchanged: <lockpath>` is printed; otherwise the update is rejected with `LI-LOCK-0003` and re-signing requires `--key`.

### 3.3 Publication

- Published packages **MUST** ship their lockfile (or the index records the corresponding lock digest); `li publish` **MUST** verify the lockfile signature.

### 3.4 Malicious Lockfiles

- Malicious lockfiles (path escape, checksum mismatch, invalid signature, dependency cycles, duplicate packages) **MUST** be rejected, and error messages **MUST NOT** leak host absolute paths.

## 4. Error Codes (from M9)

- Lockfile IO, parsing, verification, and update use `LI-LOCK-*` (registered in M9); pre-resolution manifest and naming errors keep `LI-MANIFEST-*` and `LI-CFG-*`. New error codes **MUST** be registered in the Chinese and English [`diagnostics/codes.md`](../diagnostics/codes.md) together.

| Error code | Trigger condition |
|---|---|
| `LI-LOCK-0001` | Lockfile parse or version error |
| `LI-LOCK-0002` | Lockfile disagrees with manifest |
| `LI-LOCK-0003` | Checksum, signature, or target description hash mismatch |
| `LI-MANIFEST-*`, `LI-CFG-*` | Pre-resolution manifest and naming-rule errors (existing codes) |

Failure behavior:

- Any verification failure **MUST** reject the build with a stable error code and must not continue producing output.
- A lockfile/manifest disagreement **MUST NOT** silently upgrade dependencies and **MUST** require an explicit update (see §3.2).
- Rejection messages for malicious lockfiles **MUST NOT** contain host absolute paths (see §3.4).

## 5. Verification and Conformance (Non-Normative)

- Determinism tests **should** fix the manifest, dependency contents, and index snapshot, resolve repeatedly, and compare `li.lock` byte for byte; they **should** check byte-order sorting of `[[root]]`, `[[package]]`, `dependencies`, and `features` and `LF` newlines.
- Filtering tests **should** confirm the lockfile contains no timestamps, hostnames, absolute paths, environment variables, or network metadata.
- Build-verification tests **should** cover each item: lockfile/manifest disagreement (`LI-LOCK-0002`), checksum mismatch, invalid or missing signature (signature verification on by default), missing or mismatched target description hash (`LI-LOCK-0003`), and lockfile parse or version error (`LI-LOCK-0001`).
- Update tests **should** confirm the lockfile is not rewritten when dependencies are unchanged, and that adding dependencies, enabling new features, or changing targets produces a lock diff shown in the audit.
- Security tests **should** cover rejection of malicious lockfiles (path escape, checksum mismatch, invalid signature, dependency cycles, duplicate packages) without leaking host absolute paths.
- Release tests **should** verify published packages ship their lockfile (or index-recorded lock digest) and that `li publish` verifies the lockfile signature.

## 6. Related Specifications

- [`README.md`](README.md): manifest and lockfile overview, determinism, and naming rules.
- [`li-toml.md`](li-toml.md): manifest syntax and fields.
- [`spec/permissions/README.md`](../permissions/README.md): permission declarations, lockfile summaries, and auditing.
- [`spec/diagnostics/codes.md`](../diagnostics/codes.md): `LI-LOCK-*`, `LI-MANIFEST-*`, `LI-CFG-*`, and `LI-PERM-*` entries.
- [`spec/gates/README.md`](../gates/README.md): M9 package-management and ecosystem gate.
