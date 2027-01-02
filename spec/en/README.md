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

## Abstract

This directory holds the normative specifications (规范性规范) of li. They are living documents: M0 freezes version 0.1.0; after that, every change **MUST** be recorded in `笔记.md` and applied to both the Chinese and English files (same relative path under `zh-CN/` and `en/`).

## 1. Scope, Non-Goals, and Audience

### 1.1 Scope

This index registers every specification document under `spec/`, defines the document metadata format, normative terminology, normative-force precedence, and recommended reading order, and lists planned documents to be added by later milestones.

### 1.2 Non-Goals

This index does not restate the technical clauses of individual specifications. Interpretation and application of clauses follow the corresponding specification text; precedence among documents is defined in §6.

### 1.3 Audience and Reading Guide

The audience includes compiler and runtime implementers, toolchain and package-management implementers, specification reviewers, auditors, and documentation maintainers. Read through the order in §5 first, then locate files in the Chinese or English tree by document ID using the tables in §3 and §4.

## 2. Terminology and Document Conventions

### 2.1 Terminology

| Chinese | English | Meaning |
|---|---|---|
| 规范文档 | specification document | Markdown document beginning with YAML metadata that declares whether it has normative force. |
| 规范性 | normative | Content that uses RFC 2119 terms and binds implementations or acceptance. |
| 非规范说明 | non-normative | Explanatory, example, rationale, or verification-guidance content that adds no requirements. |
| 里程碑 | milestone | Sequentially delivered stage M0–M10 whose exit conditions are defined by gates. |
| 门禁 | gate | Acceptance condition that must be satisfied with retained evidence before a milestone completes. |
| 文档元数据 | front matter | YAML header at the top of a document declaring title, document ID, status, milestone, version, and language. |
| 规范效力 | normative force | Applicable precedence when specifications conflict. |

### 2.2 Document Metadata

Every specification document begins with a YAML header whose fields follow `AGENTS.md` R10:

| Field | Value | Purpose |
|---|---|---|
| `title` | Title text | Human-readable title; the Chinese and English editions use their own language. |
| `document_id` | `LI-SPEC-<AREA>-<NNN>` | Unique document identifier. |
| `status` | `draft`, `frozen`, `stable`, `superseded` | Specification lifecycle status. |
| `milestone` | `M0`–`M10` | Milestone that introduced the specification. |
| `spec_version` | Semantic version | Specification version corresponding to the introducing milestone. |
| `normative` | `true` or `false` | Whether the document has normative force. |
| `language` | `zh-CN` or `en` | Document language. |

### 2.3 Normative Language and Bilingual Correspondence

Every normative clause uses RFC 2119 terms: **MUST**, **MUST NOT**, **SHOULD**, **MAY** (see §6 and `AGENTS.md` R9). Paragraphs marked "non-normative" (非规范说明) add no requirements. The Chinese and English files live at identical relative paths and correspond clause for clause; a missing language is a delivery defect (`AGENTS.md` R2).

## 3. Specifications Frozen at M0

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

## 4. Specifications Added at M4

| Document ID | Topic | Chinese | English | Status |
|---|---|---|---|---|
| LI-SPEC-LINKER-001 | Object file format and linker specification | [linker/README.md](../zh-CN/linker/README.md) | [linker/README.md](linker/README.md) | frozen |

## 5. Specifications Added at M7

| Document ID | Topic | Chinese | English | Status |
|---|---|---|---|---|
| LI-SPEC-STDLIB-001 | C standard library and POSIX compatibility layer specification | [stdlib/README.md](../zh-CN/stdlib/README.md) | [stdlib/README.md](stdlib/README.md) | frozen |

## 6. Reading Order

1. Glossary → 2. Gates → 3. Language specification (00–11) → 4. Bilingual specification → 5. Domains, targets, benchmarks → 6. Diagnostics, manifest/lockfile, permissions.

Role-based starting points are listed below (non-normative):

| Role | Suggested start | Follow-up reading |
|---|---|---|
| Compiler/runtime implementer | Language specification (00–11) | Bilingual, diagnostics, permissions, gates |
| Package management and toolchain implementer | Manifest and lockfile, permissions | Diagnostics, targets, domains |
| Specification reviewer and auditor | Glossary, gates | All specifications and the error-code registry |

## 7. Normative Force and Precedence

- Every specification uses RFC 2119 terms: **MUST**, **MUST NOT**, **SHOULD**, **MAY**.
- Precedence on conflict: gates (`gates`) > language specification > other specifications > this index.
- Measurement bases for benchmark numbers are defined in `spec/benchmarks/`; milestone contents are defined in `spec/gates/`.
- Paragraphs marked "non-normative" (非规范说明) provide explanation, examples, and verification guidance; they add no requirements and do not weaken other clauses.

## 8. Versioning, Changes, and Language Synchronization

- M0 freezes version 0.1.0; after that, every change **MUST** be recorded in `笔记.md` and applied to both the Chinese and English files (same relative path under `zh-CN/` and `en/`).
- A new specification document **MUST** be registered in this index with its document ID, topic, Chinese/English link targets, and status.
- The Chinese and English editions live at identical relative paths and are clause-for-clause equivalent; cross-language links point to the same relative path in the other language tree (`AGENTS.md` R2).

## 9. Later-Milestone Additions (M10 Status)

The planned specification items to be added by later milestones were delivered at M10 as follows (non-normative; implementation records in [`docs/en/m8.md`](../../docs/en/m8.md), [`docs/en/m9.md`](../../docs/en/m9.md), [`docs/en/m10.md`](../../docs/en/m10.md)):

| Planned document | Milestone | M10 status |
|---|---|---|
| Target description format (machine-readable `targets/database`) | M6 | Target descriptions are implemented by `include/li/target_desc.h` and the M6 target-description pipeline; see [`docs/en/m6.md`](../../docs/en/m6.md) |
| Package index protocol and binding generation | M8–M9 | Manifest, lockfile, content-addressed package management, and a local pluggable index follow [`manifest/`](manifest/README.md); see [`docs/en/m8.md`](../../docs/en/m8.md) and [`docs/en/m9.md`](../../docs/en/m9.md). Cross-language bindings are covered by language specification 08 and the FFI tests |
| Tool protocol and format specifications (LSP/DAP, formatting, doc comments) | M8–M10 | The toolchain implements `li-lsp`, `li-dap`, `li-fmt`, `li-lint`, and `li-doc`; see [`docs/en/m8.md`](../../docs/en/m8.md) |

All three items remain governed by existing specifications (language, manifest, permissions, bilingual, diagnostics) plus the milestone implementation records; no separate normative document was frozen for them.

## 10. Conformance Checks and Related Documents (Non-Normative)

- The specification self-checks are defined by the M0 gate: every stable error code cited in the documents is registered in [`diagnostics/codes.md`](diagnostics/codes.md), no forbidden wording appears in the body, no VM-isolation specification directory or VM-mandate wording remains, and internal Markdown links resolve (see [`gates/README.md`](gates/README.md)).
- Directory completeness and milestone ordering are defined in [`gates/README.md`](gates/README.md); terminology is defined in [`glossary/README.md`](glossary/README.md); the documentation index is in [`docs/en/README.md`](../../docs/en/README.md).
