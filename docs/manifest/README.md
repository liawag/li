---
title: Manifest and Lockfile Specification Overview
document_id: LI-SPEC-MANIFEST-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# Manifest and Lockfile Specification Overview

English | [简体中文](README.zh-CN.md)

## 1. Purpose and Non-Goals

This specification defines the division of responsibilities, shared constraints, determinism rules, and versioning rules for two package-metadata artifacts: the **manifest** (清单, `li.toml`) and the **lockfile** (锁文件, `li.lock`). Manifest syntax is specified in [`li-toml.md`](li-toml.en.md); the lockfile format is specified in [`lockfile.md`](lockfile.en.md).

### 1.1 Scope

- Defines the roles of the manifest and lockfile, package layout, dependency-source principles, naming and feature constraints, permission and license declarations, determinism requirements, and version-compatibility rules.
- Provides shared constraints for [`li-toml.md`](li-toml.en.md) and [`lockfile.md`](lockfile.en.md); the two detailed specifications refine syntax and format.
- This specification uses RFC 2119 terms (**MUST**, **MUST NOT**, **SHOULD**, **MAY**); paragraphs marked "non-normative" (非规范说明) add no requirements.

### 1.2 Non-Goals

- Does not define the complete key set of every manifest table (see [`li-toml.md`](li-toml.en.md)).
- Does not define the complete lockfile field format or update algorithm (see [`lockfile.md`](lockfile.en.md)).
- Does not define the capability list or sandbox enforcement mechanism (see [`docs/permissions/README.md`](../permissions/README.md)).

### 1.3 Audience

Package authors, package-management and dependency-resolution implementers, build-tool and audit-tool implementers, and supply-chain security and specification reviewers.

- **REQ-MAN-01**: The normative requirements of this document are the items carrying `REQ-`, `ERR-`, or `BENCH-` identifiers in §3–§8; examples and "Note (non-normative)" blocks add no requirements.
- **REQ-MAN-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

| Chinese | English | Meaning |
|---|---|---|
| 清单 | manifest | Root `li.toml` declaring package identity, targets, dependencies, features, build profiles, permissions, and license. |
| 锁文件 | lockfile | `li.lock` recording the exact dependency graph, sources, checksums, feature sets, and target configuration of one resolution. |
| 包 | package | Release or workspace unit with its own manifest and namespace. |
| 目标 | target | Library, binary, or build-script build object declared in a package. |
| 特性 | feature | Additive boolean switch used to conditionally enable code or optional dependencies. |
| 工作区 | workspace | Multiple package members aggregated by a root manifest. |
| 依赖来源 | dependency source | Local path, Git commit, or content-addressed package index used to resolve a dependency. |
| 内容寻址包 | content-addressed package | Package addressed and verified by a content digest. |
| 构建档位 | build profile | Profile configuration such as optimization, LTO, debug info, and panic strategy. |
| 构建扩展 | build extension | Build script declared through `build.li`, constrained by permissions, and executed in a non-VM sandbox. |
| 构建来源证明 | build provenance | Verifiable record of source, toolchain, options, permissions, and artifact hashes. |
| SPDX 表达式 | SPDX expression | Standard machine-readable license expression. |

### 2.2 Related Specifications

- [`li-toml.md`](li-toml.en.md): manifest syntax, top-level fields, targets, dependencies, features, build profiles, permissions, and workspaces.
- [`lockfile.md`](lockfile.en.md): lockfile format, ordering, source forms, updates, and verification.
- [`docs/permissions/README.md`](../permissions/README.md): capability list, deny-by-default, and sandbox enforcement.
- [`docs/diagnostics/codes.en.md.md`](../diagnostics/codes.en.md): `LI-MANIFEST-*`, `LI-CFG-*`, `LI-LOCK-*`, and `LI-PERM-*` entries.
- [`docs/bilingual/README.md`](../bilingual/README.md): public-library bilingual documentation and API alias requirements.
- [`docs/gates/README.md`](../gates/README.md): M8/M9 package management, audit, and signature-verification gates.

## 3. Interface Contract

This chapter is the interface contract. Each subsection is one numbered clause `REQ-MAN-NN`; identifiers correspond one-to-one with the Chinese version. The tables, code blocks, and rule lists inside a subsection belong to that clause.

### 3.1 Document Roles and Package Layout (REQ-MAN-10, formerly §3)

#### §3.1 Manifest

- The **manifest** `li.toml` declares package identity, targets (library/binaries), dependencies, features, build profiles, permissions, and license; it is the package's single authoritative configuration. Detailed syntax is in [`li-toml.md`](li-toml.en.md).

#### §3.2 Lockfile

- The **lockfile** `li.lock` records the exact resolved dependency graph, sources, checksums, feature sets, and target configuration for one resolution, guaranteeing reproducible builds and auditing; detailed format is in [`lockfile.md`](lockfile.en.md).

#### §3.3 Dependency Sources

- Dependency sources are **decentralized by default**: local paths, Git commits, or content-addressed packages (pluggable indexes). Every source enters the lockfile with content checksums; signature verification is on by default (per `AGENTS.md`).

#### §3.4 Package Layout

- Package root contains `li.toml`, optional `li.lock`, `src/`, optional `build.li`, `tests/`, `benches/`, `examples/`; official libraries follow `libs/<category>/<subcategory>/<package>/li.toml + src/`.

Illustrative layout (non-normative):

```text
<package>/
├── li.toml          # manifest (required)
├── li.lock          # lockfile (optional; generated/verified per spec for build or release)
├── src/             # source
├── build.li         # build extension (optional)
├── tests/           # tests
├── benches/         # benchmarks
└── examples/        # examples
```

### 3.2 Normative Requirements (REQ-MAN-11, formerly §4)

#### §4.1 Validation and Strict Parsing

- Manifests and lockfiles **MUST** be valid UTF-8 and **MUST** pass `li manifest check` (from M9); unknown fields are errors rather than ignored (preventing typos from silently taking effect).

#### §4.2 Naming and Multiple Versions

- Target names **MUST** be unique within a package; package names **MUST** match `[a-z][a-z0-9_-]*` with length 1–64.
- Multiple versions of a same-named package in one dependency graph follow lockfile rules: coexistence is allowed only when declared explicitly.

#### §4.3 Features

- Features are additive boolean switches; a `default` feature **MAY** be declared; optional dependencies implicitly create same-named features.
- Reserved feature names (`core`, `alloc`, `std`, `exceptions`, `gc`, `proc-macro`) **MUST NOT** be user-defined (`LI-CFG-0003`).

#### §4.4 Permissions and Licensing

- Permission declarations (`[permissions]`) **MUST** be bound to the lockfile, build provenance, and audit records; undeclared capabilities are denied by default (see [`docs/permissions/README.md`](../permissions/README.md)).
- Licensing: compiler/core toolchain Apache-2.0; standard library Apache-2.0 OR MIT; commercial layer separately licensed; the manifest `license` field **MUST** be an SPDX expression; signing and supply-chain auditing carry no paywall.

#### §4.5 Determinism

- Manifest-to-lockfile resolution **MUST** be deterministic: the same manifest, dependency contents, and index snapshot produce a byte-identical `li.lock` (packages sorted by name/version/source, newlines normalized to `LF`).
- Lockfiles **MUST NOT** record timestamps, hostnames, absolute paths, or network metadata; they **MUST NOT** be rewritten automatically when dependencies have not changed.
- If the lockfile and manifest disagree during a build, the build **MUST** fail and require an explicit lock update; silent dependency upgrades are forbidden.

#### §4.6 Versions and Compatibility

- `edition` is the language edition (e.g. `2026`), decoupled from compiler versions; breaking language changes arrive through new editions.
- Package versions follow semantic versioning; the `version` field matches release metadata; manifest format version is declared by `manifest-version`.

#### §4.7 Procedural Macros and Build Extensions

- Procedural-macro packages set `proc-macro = true` and **MUST** only be dynamically loaded over the stable ABI and executed in a non-VM sandbox.
- Build extensions **MUST** run in a controlled manner through `build.li` and declared permissions.

## 4. Process

This chapter describes the process for applying this specification and adds no semantic rules.

1. Read and strictly parse `li.toml`; unknown keys and type errors fail immediately.
2. Resolve dependency sources (path, registry, hosting source) against the lockfile.
3. Validate version requirements, features, permissions, and license declarations.
4. Generate or verify the lockfile and confirm build determinism.

- **REQ-MAN-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-MAN-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

### 5.1 Error Behavior and Error Codes (ERR-MAN-01, formerly §5)

The table below summarizes failure conditions and stable error codes for manifests and lockfiles; the detailed specifications govern.

| Failure condition | Error code | Specification location |
|---|---|---|
| Manifest TOML syntax error | `LI-MANIFEST-0001` | [`li-toml.md`](li-toml.en.md) §2 |
| Unknown key or table in manifest | `LI-MANIFEST-0002` | [`li-toml.md`](li-toml.en.md) §2 |
| Invalid manifest value/type or unknown enum value | `LI-MANIFEST-0003` | [`li-toml.md`](li-toml.en.md) §2 |
| Path escape or missing target file | `LI-MANIFEST-0004` | [`li-toml.md`](li-toml.en.md) §2 |
| Undeclared feature used/enabled, or `dep:` of a non-optional dependency | `LI-CFG-0002` | [`li-toml.md`](li-toml.en.md) §6 |
| User redefines a reserved feature name | `LI-CFG-0003` | [`li-toml.md`](li-toml.en.md) §6 |
| Lockfile parse or version error | `LI-LOCK-0001` | [`lockfile.md`](lockfile.en.md) (registered in M9) |
| Lockfile disagrees with manifest | `LI-LOCK-0002` | [`lockfile.md`](lockfile.en.md) (registered in M9) |
| Checksum, signature, or target description hash mismatch | `LI-LOCK-0003` | [`lockfile.md`](lockfile.en.md) (registered in M9) |
| Permission denied or capability not declared | `LI-PERM-0001` | [`docs/permissions/README.md`](../permissions/README.md) (registered in M8) |

Failure-behavior constraints:

- Unknown fields **MUST** be reported as errors, never ignored; path escapes **MUST** be rejected with `LI-MANIFEST-0004`.
- When the lockfile disagrees with the manifest or checksum/signature verification fails during a build, the build **MUST** fail with a stable error code and **MUST NOT** silently upgrade dependencies or rewrite the lockfile (see [`lockfile.md`](lockfile.en.md) §3).

## 6. Permissions

This module defines no runtime capabilities and adds no permission kinds.

- **REQ-MAN-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Paired clauses and headings | Clause ID sets equal across languages; heading depth sequences identical | Run the check script in §9 | All documents | Exact counts; any miss fails | Any mismatch fails the gate |
| Error-code citations | Every cited code is registered | Run the check script in §9 | All error codes | Exact counts | Any unregistered code fails the gate |
| Performance thresholds | None in this document | Given by `BENCH-*` clauses of the [benchmark specification](../benchmarks/README.md) | Per benchmark spec | Per benchmark spec | Unmeasured claims MUST NOT be reported as passing |

- **BENCH-MAN-01**: This document has 7 clauses and 2 contract subsections; the counts **MUST** be equal in both languages. Measured by the §9 script over all documents; fallback is failure on unequal counts.

## 8. Compatibility and Versions

- This document is frozen at M0 (`spec_version: 0.1.0`, status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-MAN-80**: Version changes **MUST** record evidence per the [gate specification](../gates/README.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-MAN-01 | Automated script | Run the §9 script to compare clause IDs, acceptance-case IDs, and heading depth sequences across languages | Prints `ok=True` |
| AC-MAN-02 | Explicit test item | Each of the seven requirement groups in §4 has positive and negative cases; declared permissions match the lockfile records | All cases pass with no unexpected failure |
| AC-MAN-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Verification focus

- Determinism tests **should** resolve the same manifest, dependency contents, and index snapshot repeatedly, compare `li.lock` byte for byte, and check ordering and `LF` newlines.
- Negative tests **should** cover unknown keys, duplicate keys, type mismatches, path escapes, and symlink escapes, asserting `LI-MANIFEST-*` codes.
- Feature tests **should** cover rejection of reserved feature names (`LI-CFG-0003`) and undeclared feature references (`LI-CFG-0002`).
- Lockfile tests **should** cover rejecting a manifest/lockfile disagreement without auto-rewriting, checksum mismatch, signature verification (on by default), and target-description hash matching.
- Audit tests **should** verify that permission summaries and signers enter the lockfile, build provenance, and publication audit, and that no paywall restricts signing or supply-chain auditing.

### 9.2 Acceptance check script

```sh
python3 - <<'PY'
import re, sys
en = open('docs/manifest/README.md', encoding='utf-8').read()
zh = open('docs/manifest/README.zh-CN.md', encoding='utf-8').read()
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
rc = 'REQ-MAN'
ac = 'AC-MAN'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 7
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
