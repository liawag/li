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

## 1. Format and Role

- The lockfile is always named `li.lock`, uses a TOML 1.0 subset, is UTF-8 with `LF` newlines; the top level allows only `lock-version`, `[[package]]`, `[[root]]`, and `[metadata]`.
- `lock-version = 1`. Lockfiles **MUST** be tool-generated and must not be hand-edited; readers/tools must tolerate field reordering, while writers must normalize in the order below.
- The lockfile records: every resolved package (including transitive dependencies) with name, version, source, content checksum, enabled features, dependency edges, target triple and target description hash, build profile and semantic options, permission summary, and signer information.
- Lockfiles contain no timestamps, hostnames, absolute paths, environment variables, or network metadata; re-resolution of identical inputs must be byte-identical.

## 2. Structure

```toml
lock-version = 1

[[root]]
name = "example"
version = "0.1.0"
target = "x86_64-unknown-linux-gnu"
target-desc-hash = "sha256:..."
profile = "release"
features = ["default", "std"]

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
```

- Ordering: `[[root]]` by the byte order of `name`, `version`, `target`; `[[package]]` by `name`, `version`, `source`; `dependencies` and `features` in ascending byte order.
- `source` forms: `index+<url>` (content-addressed index), `git+<url>?rev=<commit>`, `path+<relative-path>` (relative to package root, no `..` escape); `checksum` is a content digest and path dependencies **MUST** also carry checksums (preventing silent changes; enforced from M9).
- `[[root]]` records the resolution for each build target; one lockfile may hold multiple roots (workspace members/multiple targets). `target-desc-hash` and target feature set guarantee cross-target reproducibility.
- Dependency edges in `dependencies` use `<name> <version>` (version is mandatory when multiple versions of a name coexist); optional dependencies appear only when enabled and are listed in `features`.

## 3. Updates and Verification

- At build time `li` **MUST** verify: the lockfile agrees with the manifest, all checksums match, signers are valid (signature verification on by default), and the target description hash exists and matches the current toolchain's target description. Any failure rejects the build with a stable error code.
- Only an explicit update command (`li update`, implemented in M9) may rewrite the lockfile; content must not change when dependencies are unchanged. Adding dependencies, enabling new features, or changing targets must produce a lock diff shown in the audit.
- Published packages must ship their lockfile (or the index records the corresponding lock digest); `li publish` must verify the lockfile signature.
- Malicious lockfiles (path escape, checksum mismatch, invalid signature, dependency cycles, duplicate packages) must be rejected, and error messages must not leak host absolute paths.

## 4. Error Codes (from M9)

- Lockfile IO, parsing, verification, and update use `LI-LOCK-*` (registered in M9); pre-resolution manifest and naming errors keep `LI-MANIFEST-*` and `LI-CFG-*`. New error codes must be registered in the Chinese and English `diagnostics/codes.md` together.
