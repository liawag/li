# Lockfile Specification

English | [简体中文](lockfile.zh-CN.md)

## 1. Purpose and Non-Goals

This specification defines the format, structure, ordering rules, source forms, update and verification requirements, and error codes of the lockfile (锁文件) `li.lock`, guaranteeing reproducibility and auditability of dependency resolution. Shared constraints for manifests and lockfiles are in [`README.md`](README.md).

### 1.1 Scope

- Defines the fixed filename of `li.lock`, its TOML subset, top-level structure, field semantics, deterministic ordering, source forms, and checksums.
- Specifies build-time verification, explicit updates, release bundling, and rejection of malicious lockfiles.
- This specification uses RFC 2119 terms (**MUST**, **MUST NOT**, **SHOULD**, **MAY**).

### 1.2 Non-Goals

- Does not define manifest `li.toml` syntax and fields (see [`li-toml.md`](li-toml.en.md)).
- Does not define the dependency resolver's version-selection algorithm or index protocol (to be added by later specifications).
- Does not define the capability list or sandbox enforcement (see [`docs/specification/permissions/README.md`](../permissions/README.md)).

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

- **REQ-LOCK-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

Terminology follows the [glossary](../../glossary/README.md); `MUST`, `MUST NOT`, `SHOULD`, and `MAY` are interpreted per §2.1 of that document, and module-specific terms are glossed in the other language at first use.

### 2.2 Related Specifications

- [`README.md`](README.md): manifest and lockfile overview, determinism, and naming rules.
- [`li-toml.md`](li-toml.en.md): manifest syntax and fields.
- [`docs/specification/permissions/README.md`](../permissions/README.md): permission declarations, lockfile summaries, and auditing.
- [`docs/specification/diagnostics/codes.en.md.md`](../diagnostics/codes.en.md): `LI-LOCK-*`, `LI-MANIFEST-*`, `LI-CFG-*`, and `LI-PERM-*` entries.
- [`docs/development/gates.en.md`](../../development/gates.en.md): package-management and ecosystem gate.

## 3. Interface Contract


### 3.1 Format and Document Structure (REQ-LOCK-10)

#### §2.1 Format and Generation Rules

- The lockfile is always named `li.lock`, uses a TOML 1.0 subset, is UTF-8 with `LF` newlines; the top level allows only `lock-version`, `[[package]]`, `[[root]]`, and `[metadata]`.
- `lock-version = 1`. Lockfiles **MUST** be tool-generated and **MUST NOT** be hand-edited; readers/editors **MUST** tolerate field reordering, while writers **MUST** normalize in the order below.
- The lockfile records: every resolved package (including transitive dependencies) with name, version, source, content checksum, enabled features, dependency edges, target triple and target description hash, build profile and semantic options, permission summary, and signer information.
- Lockfiles **MUST NOT** contain timestamps, hostnames, absolute paths, environment variables, or network metadata; re-resolution of identical inputs **MUST** be byte-identical.

#### §2.2 Top-Level Keys

| Key | Form | Purpose |
|---|---|---|
| `lock-version` | Integer | Lockfile format version; currently `1`. |
| `[[root]]` | Array of tables | One root resolution record per build target. |
| `[[package]]` | Array of tables | One record per resolved package (including transitive dependencies). |
| `[metadata]` | Table | Lockfile metadata (such as the signer). |

#### §2.3 Example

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

#### §2.4 Ordering and Normalization

- Ordering: `[[root]]` by the byte order of `name`, `version`, `target`; `[[package]]` by `name`, `version`, `source`; `dependencies` and `features` in ascending byte order.

#### §2.5 Source Forms and Checksums

- `source` forms: `index+<url>` (content-addressed index), `git+<url>?rev=<commit>`, `path+<relative-path>` (relative to package root, no `..` escape); `checksum` is a content digest and path dependencies **MUST** also carry checksums (preventing silent changes; enforced).

#### §2.6 Root Entries

- `[[root]]` records the resolution for each build target; one lockfile may hold multiple roots (workspace members/multiple targets). `target-desc-hash` and target feature set guarantee cross-target reproducibility.

#### §2.7 Dependency Edges

- Dependency edges in `dependencies` use `<name> <version>` (version is mandatory when multiple versions of a name coexist); optional dependencies appear only when enabled and are listed in `features`.

### 3.2 Updates and Verification (REQ-LOCK-11)

#### §3.1 Build-Time Verification

- At build time `li` **MUST** verify: the lockfile agrees with the manifest, all checksums match, signers are valid (signature verification on by default), and the target description hash exists and matches the current toolchain's target description. Any failure rejects the build with a stable error code.

#### §3.2 Explicit Updates

- Only an explicit update command (`li update`) may rewrite the lockfile; content **MUST NOT** change when dependencies are unchanged. Adding dependencies, enabling new features, or changing targets **MUST** produce a lock diff shown in the audit.
- A signed lockfile (carrying `lock-signature`) **MUST NOT** be silently rewritten without `--key`: when the resolved result is byte-identical to the existing lockfile body before `[metadata]`, the original file is kept and `unchanged: <lockpath>` is printed; otherwise the update is rejected with `LI-LOCK-0003` and re-signing requires `--key`.

#### §3.3 Publication

- Published packages **MUST** ship their lockfile (or the index records the corresponding lock digest); `li publish` **MUST** verify the lockfile signature.

#### §3.4 Malicious Lockfiles

- Malicious lockfiles (path escape, checksum mismatch, invalid signature, dependency cycles, duplicate packages) **MUST** be rejected, and error messages **MUST NOT** leak host absolute paths.

## 4. Process


1. Read `li.toml` and the existing lockfile.
2. Parse sources, checksums, and the dependency graph.
3. Sort per the normalization rules in §2.4 and emit a deterministic byte sequence.
4. Verify lockfile-manifest consistency; mismatch fails per §3.1.

- **REQ-LOCK-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-LOCK-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

### 5.1 Error Codes (ERR-LOCK-01)

- Lockfile IO, parsing, verification, and update use `LI-LOCK-*` ; pre-resolution manifest and naming errors keep `LI-MANIFEST-*` and `LI-CFG-*`. New error codes **MUST** be registered in the Chinese and English [`diagnostics/codes.md`](../diagnostics/codes.en.md) together.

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

## 6. Permissions


- **REQ-LOCK-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Error-code citations | Every cited code is registered | Run `python3 scripts/check_docs.py` | All error codes | Exact counts | Any unregistered code fails the gate |


## 8. Compatibility and Versions

- This document is fixed at specification version 1.0.0 (status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-LOCK-80**: Version changes **MUST** record evidence per the [gate specification](../../development/gates.en.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-LOCK-02 | Explicit test item | Repeated generation from the same input yields identical bytes; tampered checksums and removed entries are rejected | All cases pass with no unexpected failure |
| AC-LOCK-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Verification focus

- Determinism tests **should** fix the manifest, dependency contents, and index snapshot, resolve repeatedly, and compare `li.lock` byte for byte; they **should** check byte-order sorting of `[[root]]`, `[[package]]`, `dependencies`, and `features` and `LF` newlines.
- Filtering tests **should** confirm the lockfile contains no timestamps, hostnames, absolute paths, environment variables, or network metadata.
- Build-verification tests **should** cover each item: lockfile/manifest disagreement (`LI-LOCK-0002`), checksum mismatch, invalid or missing signature (signature verification on by default), missing or mismatched target description hash (`LI-LOCK-0003`), and lockfile parse or version error (`LI-LOCK-0001`).
- Update tests **should** confirm the lockfile is not rewritten when dependencies are unchanged, and that adding dependencies, enabling new features, or changing targets produces a lock diff shown in the audit.
- Security tests **should** cover rejection of malicious lockfiles (path escape, checksum mismatch, invalid signature, dependency cycles, duplicate packages) without leaking host absolute paths.
- Release tests **should** verify published packages ship their lockfile (or index-recorded lock digest) and that `li publish` verifies the lockfile signature.

