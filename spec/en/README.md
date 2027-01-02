---
title: Specification Index
document_id: LI-SPEC-INDEX-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# li Specification Index

This directory holds the normative specifications of li. They are living documents: M0 freezes version 0.1.0; after that, every change must be recorded in `笔记.md` and applied to both the Chinese and English files (same relative path under `zh-CN/` and `en/`).

## Specifications frozen at M0

| Document ID | Topic | Chinese | English | Status |
|---|---|---|---|---|
| LI-SPEC-GLOSSARY-001 | Glossary | [glossary/README.md](../zh-CN/glossary/README.md) | [glossary/README.md](glossary/README.md) | frozen |
| LI-SPEC-LANG-000 | Language specification overview and index | [language/README.md](../zh-CN/language/README.md) | [language/README.md](language/README.md) | frozen |
| LI-SPEC-LANG-010 | Lexical structure and tokens | [language/01-lexical.md](../zh-CN/language/01-lexical.md) | [language/01-lexical.md](language/01-lexical.md) | frozen |
| LI-SPEC-LANG-020 | Syntax and grammar | [language/02-grammar.md](../zh-CN/language/02-grammar.md) | [language/02-grammar.md](language/02-grammar.md) | frozen |
| LI-SPEC-LANG-030 | Type system | [language/03-types.md](../zh-CN/language/03-types.md) | [language/03-types.md](language/03-types.md) | frozen |
| LI-SPEC-LANG-040 | Ownership, borrowing, and memory model | [language/04-memory.md](../zh-CN/language/04-memory.md) | [language/04-memory.md](language/04-memory.md) | frozen |
| LI-SPEC-LANG-050 | Concurrency and atomics | [language/05-concurrency.md](../zh-CN/language/05-concurrency.md) | [language/05-concurrency.md](language/05-concurrency.md) | frozen |
| LI-SPEC-LANG-060 | Error handling, panic, and allocation failure | [language/06-errors.md](../zh-CN/language/06-errors.md) | [language/06-errors.md](language/06-errors.md) | frozen |
| LI-SPEC-LANG-070 | Generics, traits, macros, and compile-time evaluation | [language/07-generics-traits-macros.md](../zh-CN/language/07-generics-traits-macros.md) | [language/07-generics-traits-macros.md](language/07-generics-traits-macros.md) | frozen |
| LI-SPEC-LANG-080 | FFI, ABI, and system boundaries | [language/08-ffi.md](../zh-CN/language/08-ffi.md) | [language/08-ffi.md](language/08-ffi.md) | frozen |
| LI-SPEC-LANG-090 | Numerics, strings, reflection, and serialization | [language/09-numerics-strings.md](../zh-CN/language/09-numerics-strings.md) | [language/09-numerics-strings.md](language/09-numerics-strings.md) | frozen |
| LI-SPEC-LANG-100 | Modules, visibility, and entry points | [language/10-modules-entry.md](../zh-CN/language/10-modules-entry.md) | [language/10-modules-entry.md](language/10-modules-entry.md) | frozen |
| LI-SPEC-LANG-110 | Target configuration and conditional compilation | [language/11-conditional-compilation.md](../zh-CN/language/11-conditional-compilation.md) | [language/11-conditional-compilation.md](language/11-conditional-compilation.md) | frozen |
| LI-SPEC-BILINGUAL-001 | Bilingual specification | [bilingual/README.md](../zh-CN/bilingual/README.md) | [bilingual/README.md](bilingual/README.md) | frozen |
| LI-SPEC-DOMAINS-001 | Full-domain coverage matrix | [domains/README.md](../zh-CN/domains/README.md) | [domains/README.md](domains/README.md) | frozen |
| LI-SPEC-TARGETS-001 | Platform and architecture tier matrix | [targets/README.md](../zh-CN/targets/README.md) | [targets/README.md](targets/README.md) | frozen |
| LI-SPEC-BENCH-001 | Performance, compile-speed, and memory benchmarks (v1) | [benchmarks/README.md](../zh-CN/benchmarks/README.md) | [benchmarks/README.md](benchmarks/README.md) | frozen |
| LI-SPEC-DIAG-001 | Diagnostics specification | [diagnostics/README.md](../zh-CN/diagnostics/README.md) | [diagnostics/README.md](diagnostics/README.md) | frozen |
| LI-SPEC-DIAG-002 | Error code registry | [diagnostics/codes.md](../zh-CN/diagnostics/codes.md) | [diagnostics/codes.md](diagnostics/codes.md) | frozen |
| LI-SPEC-MANIFEST-001 | Manifest and lockfile overview | [manifest/README.md](../zh-CN/manifest/README.md) | [manifest/README.md](manifest/README.md) | frozen |
| LI-SPEC-MANIFEST-010 | `li.toml` specification | [manifest/li-toml.md](../zh-CN/manifest/li-toml.md) | [manifest/li-toml.md](manifest/li-toml.md) | frozen |
| LI-SPEC-MANIFEST-020 | Lockfile specification | [manifest/lockfile.md](../zh-CN/manifest/lockfile.md) | [manifest/lockfile.md](manifest/lockfile.md) | frozen |
| LI-SPEC-PERM-001 | Permission model | [permissions/README.md](../zh-CN/permissions/README.md) | [permissions/README.md](permissions/README.md) | frozen |
| LI-SPEC-GATES-001 | M0–M10 acceptance gates | [gates/README.md](../zh-CN/gates/README.md) | [gates/README.md](gates/README.md) | frozen |

The M0 milestone record is in [`docs/en/README.md`](../../docs/en/README.md).

## Specifications Added at M4

| Document ID | Topic | Chinese | English | Status |
|---|---|---|---|---|
| LI-SPEC-LINKER-001 | Object file format and linker specification | [linker/README.md](../zh-CN/linker/README.md) | [linker/README.md](linker/README.md) | frozen |

## Reading Order

1. Glossary → 2. Gates → 3. Language specification (00–11) → 4. Bilingual specification → 5. Domains, targets, benchmarks → 6. Diagnostics, manifest/lockfile, permissions.

## Normative Force

- Every specification uses RFC 2119 terms: **MUST**, **MUST NOT**, **SHOULD**, **MAY**.
- Precedence on conflict: gates (`gates`) > language specification > other specifications > this index.
- Measurement bases for benchmark numbers are defined in `spec/benchmarks/`; milestone contents are defined in `spec/gates/`.

## Specifications not yet written (added by later milestones)

| Planned document | Milestone | Note |
|---|---|---|
| Standard library API specifications (core/alloc/std, C standard library, POSIX) | M2–M7 | Per-module specifications and error codes |
| Target description format (machine-readable `targets/database`) | M6 | Companion to the tier matrix |
| Package index protocol and binding generation | M8–M9 | Cross-language wrapping, signing, auditing |
| Tool protocol and format specifications (LSP/DAP, formatting, doc comments) | M8–M10 | Self-built, compatible with standard protocols |
