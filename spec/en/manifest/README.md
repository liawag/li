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

## 1. Roles

- The **manifest** `li.toml` declares package identity, targets (library/binaries), dependencies, features, build profiles, permissions, and license; it is the package's single authoritative configuration. Detailed syntax is in [`li-toml.md`](li-toml.md).
- The **lockfile** `li.lock` records the exact resolved dependency graph, sources, checksums, feature sets, and target configuration for one resolution, guaranteeing reproducible builds and auditing; detailed format is in [`lockfile.md`](lockfile.md).
- Dependency sources are **decentralized by default**: local paths, Git commits, or content-addressed packages (pluggable indexes). Every source enters the lockfile with content checksums; signature verification is on by default (per `AGENTS.md`).
- Package layout: package root contains `li.toml`, optional `li.lock`, `src/`, optional `build.li`, `tests/`, `benches/`, `examples/`; official libraries follow `libs/<category>/<subcategory>/<package>/li.toml + src/`.

## 2. Normative Requirements

- Manifests and lockfiles **MUST** be valid UTF-8 and **MUST** pass `li manifest check` (from M9); unknown fields are errors rather than ignored (preventing typos from silently taking effect).
- Target names are unique within a package; package names match `[a-z][a-z0-9_-]*` with length 1–64; multiple versions of a same-named package in one graph follow lockfile rules and are allowed only when declared explicitly.
- Features are additive boolean switches; a `default` feature may be declared; optional dependencies implicitly create same-named features; reserved feature names (`core`, `alloc`, `std`, `exceptions`, `gc`, `proc-macro`) must not be user-defined (`LI-CFG-0003`).
- Permission declarations (`[permissions]`) are bound to the lockfile, build provenance, and audit records; undeclared capabilities are denied by default (see `spec/permissions/`).
- Licensing: compiler/core toolchain Apache-2.0; standard library Apache-2.0 OR MIT; commercial layer separately licensed; the manifest `license` field must be an SPDX expression; signing and supply-chain auditing carry no paywall.

## 3. Determinism

- Manifest-to-lockfile resolution **MUST** be deterministic: the same manifest, dependency contents, and index snapshot produce a byte-identical `li.lock` (packages sorted by name/version/source, newlines normalized to `LF`).
- Lockfiles must not record timestamps, hostnames, absolute paths, or network metadata; they must not be rewritten automatically when dependencies have not changed.
- If the lockfile and manifest disagree during a build, the build **MUST** fail and require an explicit lock update; silent dependency upgrades are forbidden.

## 4. Versions and Compatibility

- `edition` is the language edition (e.g. `2026`), decoupled from compiler versions; breaking language changes arrive through new editions.
- Package versions follow semantic versioning; the `version` field matches release metadata; manifest format version is declared by `manifest-version`.
- Procedural-macro packages set `proc-macro = true` and may only be dynamically loaded over the stable ABI and executed in a non-VM sandbox; build extensions run in a controlled manner through `build.li` and declared permissions.
