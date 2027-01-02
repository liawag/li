---
title: Documentation Index
document_id: LI-DOC-INDEX-001
status: stable
milestone: M0
spec_version: 0.1.0
normative: false
language: en
---

# Documentation Index

This directory holds non-normative documents and milestone records; normative specifications live under [`spec/en/`](../../spec/en/README.md). Chinese edition: [`docs/zh-CN/README.md`](../zh-CN/README.md).

## 1. Purpose and Audience

This index explains how documents are organized under `docs/en/` and `docs/zh-CN/`, lists the documents, and points to reading paths for maintainers, reviewers, and release staff. All documents in this directory are non-normative (`normative: false`); normative clauses and precedence are governed by the specifications under `spec/` and the gates.

| Reader | Suggested sections | Focus |
|---|---|---|
| Maintainers and implementers | §2, §3 | Document locations, milestone records, related specification entry points |
| Reviewers and auditors | §3, §4 | Milestone evidence, known limitations, metadata rules |
| Release staff | §3 | Repository entries and historical milestone records |

## 2. Directory Conventions and Non-Goals

- Documents are stored in per-language trees, never in per-milestone directories; the Chinese and English files at the same relative path are clause-for-clause equivalent and are modified in the same commit (`AGENTS.md` R2).
- Milestone records are files, not directories, named `m0.md`, `m1.md`, …; later milestones add `mN.md` by the same rule.
- This index does not restate specification clauses and does not replace the gates; normative force and precedence are defined in [`spec/en/README.md`](../../spec/en/README.md) §6.

## 3. Document Index

| Document | Description |
|---|---|
| [`m0.md`](m0.md) | M0 specification-freeze milestone record: deliverables, key decisions, acceptance evidence, and known limitations |
| [`m1.md`](m1.md) | M1 basic compiler frontend milestone record: deliverables, gate evidence, build and release, known limitations |
| [`m2.md`](m2.md) | M2 type system and ownership milestone record: deliverables, scope decision, gate evidence, and known limitations |
| [`m3.md`](m3.md) | M3 self-built IR and all-domain semantic smoke milestone record: deliverables, decisions, gate evidence, and known limitations |
| [`m4.md`](m4.md) | M4 first native backend x86_64 milestone record: deliverables, design contracts, acceptance evidence, and known limitations |
| [`m5.md`](m5.md) | M5 optimizer and performance work milestone record (frozen, 0.6.0, `v0.6.0`): optimization pipeline, benchmark suite, measured gate evidence, R8 decisions, and acceptance record |
| [`m6.md`](m6.md) | M6 multi-architecture and cross-compilation milestone record (frozen, 0.7.0, `v0.7.0`): target description pipeline, `@cfg`, Tier 1/2 backends, linker format extensions, defect fixes, verification evidence, and gate §8 mapping |
| [`m7.md`](m7.md) | M7 C standard library, POSIX compatibility layer, and FFI boundary milestone record (frozen, 0.8.0, `v0.8.0`): self-built machine-code compatibility layer, FFI validation/interface description/symbol mangling, cross-language C ABI and golden vectors, defect fixes, verification evidence, and gate §9 mapping |
| [`m8.md`](m8.md) | M8 official libraries, toolchain, and capability sandbox milestone record (frozen, 0.9.0, `v0.9.0`): 134 packages across 20 categories, `li-fmt`/`li-lint`/`li-doc`/`li-lsp`/`li-dap` with standalone executables, `li bilingual-check`, seccomp-BPF sandbox and audit, gate §10 mapping |
| [`m9.md`](m9.md) | M9 manifests, lockfiles, package management, and documentation site milestone record (frozen, 0.10.0, `v0.10.0`): strict TOML subset, Ed25519/SHA-256/SHA-512, `.liar` content addressing, publish/install/offline/tamper rejection, audit, site generation and checking, gate §11 mapping |
| [`m10.md`](m10.md) | M10 final acceptance milestone record (frozen, 1.0.0, `v1.0.0`): 20 L3 three-target evidence, cold-compile/peak-memory/incremental measurements, minimum device line and 418-point allocation-failure injection, security audit, full regression, gate §12 mapping, and scope deviations |
| [`../../AGENTS.md`](../../AGENTS.md) | Working rules (Chinese and English side by side) |
| Local notes (not distributed with the repository) | Live notes, decision log, and progress |
| [`../../README.md`](../../README.md) | Repository English entry |

## 4. Document Status and Metadata

Every document in this directory starts with YAML metadata declaring `document_id`, `status`, `milestone`, `spec_version`, `normative`, and `language`; field rules are in [`AGENTS.md`](../../AGENTS.md) R10. The index status is `stable`, and completed milestone records have status `frozen`.

## 5. Related Documents

- [`spec/en/README.md`](../../spec/en/README.md): specification master index.
- [`spec/en/gates/README.md`](../../spec/en/gates/README.md): M0–M10 acceptance gates.
- [`docs/zh-CN/README.md`](../zh-CN/README.md): Chinese documentation index.
- [`AGENTS.md`](../../AGENTS.md): working rules.
