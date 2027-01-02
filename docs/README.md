---
title: Specification Master Index
document_id: LI-SPEC-INDEX-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# li Specification Master Index

English | [简体中文](README.zh-CN.md)

## 1. Purpose and Non-Goals

This index registers every normative document under `docs/`, describes the directory layout, metadata format, normative language, precedence, reading order, and maintenance rules.

- **In scope**: document list and status (§3), directory and naming conventions (§3.1), reading order (§4), metadata format (§2.2), and precedence (§1.1).
- **Out of scope**: this index does not restate technical clauses; the individual specifications are authoritative, and non-normative milestone records live under `docs/quality/`.

### 1.1 Normative Force and Precedence

- Every normative clause uses RFC 2119 terms: **MUST**, **MUST NOT**, **SHOULD**, **MAY**.
- Precedence on conflict: gates (`gates`) > language specifications > other specifications > this index; benchmark numbers follow `benchmarks`; milestone content follows `gates`.
- Paragraphs marked "non-normative" or `normative: false` only explain, illustrate, or guide verification; they add no requirements and weaken no clause.

- **REQ-INDEX-01**: A new or changed normative document **MUST** be registered in §3 of this index with document ID, topic, Chinese and English links, and status.
- **REQ-INDEX-02**: This index **MUST NOT** introduce technical clauses; technical rules belong to the documents listed in §3.

## 2. Terminology

### 2.1 Normative Language and Terms

Terminology follows the [glossary](glossary/README.md); `MUST`, `MUST NOT`, `SHOULD`, and `MAY` are interpreted per §2.1 of that document. Local terms used by this index:

| English | 中文 | Meaning |
|---|---|---|
| specification document | 规范文档 | A Markdown document starting with YAML metadata and declaring whether it has normative force. |
| normative | 规范性 | Content that uses RFC 2119 terms and binds implementations or acceptance. |
| non-normative | 非规范说明 | Content for explanation, examples, rationale, or verification guidance only; adds no requirements. |
| milestone | 里程碑 | Ordered delivery stages M0–M10 whose exit conditions are defined by the gates. |
| gate | 门禁 | Acceptance conditions that must hold with recorded evidence before a milestone completes. |
| front matter | 文档元数据 | The YAML header declaring title, document ID, status, milestone, version, and language. |

### 2.2 Document Metadata

Every specification starts with a YAML header whose fields follow `AGENTS.md` R10:

| Field | Values | Role |
|---|---|---|
| `title` | title text | Human-readable title, in the document's own language. |
| `document_id` | `LI-SPEC-<AREA>-<NNN>` | Unique document identifier. |
| `status` | `draft`, `frozen`, `stable`, `superseded` | Lifecycle status of the specification. |
| `milestone` | `M0`–`M10` | Milestone that introduced the specification. |
| `spec_version` | semantic version | Specification version matching the introducing milestone. |
| `normative` | `true` or `false` | Whether the document has normative force. |
| `language` | `zh-CN` or `en` | Document language. |

### 2.3 Related Specifications

- [Glossary](glossary/README.md): terminology baseline and RFC 2119 conventions.
- [Gate specification](gates/README.md): milestone exit conditions and evidence format.
- [Diagnostics specification](diagnostics/README.md) and [error-code registry](diagnostics/codes.en.md): diagnostic format, stable error codes, and exit codes.

## 3. Interface Contract

### 3.1 Directory and Naming Conventions (REQ-INDEX-10)

- One tree, `docs/`; each module has a subdirectory, and module documents are paired as `README.md` (English) and `README.zh-CN.md` (Chinese).
- Other documents are paired as `<name>.en.md` and `<name>.zh-CN.md`; the name `README.en.md` **MUST NOT** appear.
- Links to the other language point to the paired file in the same directory; cross-module links use relative paths.
- Milestone records live in `docs/quality/` and are non-normative (`normative: false`).

- **REQ-INDEX-11**: Normative documents **MUST** exist as pairs named `README.md`/`README.zh-CN.md` or `<name>.en.md`/`<name>.zh-CN.md`.
- **REQ-INDEX-12**: Relative links inside documents **MUST** resolve to existing files; links to removed legacy directories are forbidden.

### 3.2 Registry of Specification Documents (REQ-INDEX-13)

| Document ID | Topic | Chinese | English | Status |
|---|---|---|---|---|
| LI-SPEC-GLOSSARY-001 | Glossary | [glossary/README.zh-CN.md](glossary/README.zh-CN.md) | [glossary/README.md](glossary/README.md) | frozen |
| LI-SPEC-LANG-000 | Language specification overview and index | [language/README.zh-CN.md](language/README.zh-CN.md) | [language/README.md](language/README.md) | frozen |
| LI-SPEC-LANG-010 | Lexical structure and tokens | [language/01-lexical.zh-CN.md](language/01-lexical.zh-CN.md) | [language/01-lexical.en.md](language/01-lexical.en.md) | frozen |
| LI-SPEC-LANG-020 | Grammar and syntax | [language/02-grammar.zh-CN.md](language/02-grammar.zh-CN.md) | [language/02-grammar.en.md](language/02-grammar.en.md) | frozen |
| LI-SPEC-LANG-030 | Type system | [language/03-types.zh-CN.md](language/03-types.zh-CN.md) | [language/03-types.en.md](language/03-types.en.md) | frozen |
| LI-SPEC-LANG-040 | Ownership, borrowing, and memory model | [language/04-memory.zh-CN.md](language/04-memory.zh-CN.md) | [language/04-memory.en.md](language/04-memory.en.md) | frozen |
| LI-SPEC-LANG-050 | Concurrency and atomics | [language/05-concurrency.zh-CN.md](language/05-concurrency.zh-CN.md) | [language/05-concurrency.en.md](language/05-concurrency.en.md) | frozen |
| LI-SPEC-LANG-060 | Error handling, panic, and allocation failure | [language/06-errors.zh-CN.md](language/06-errors.zh-CN.md) | [language/06-errors.en.md](language/06-errors.en.md) | frozen |
| LI-SPEC-LANG-070 | Generics, traits, macros, and compile-time evaluation | [language/07-generics-traits-macros.zh-CN.md](language/07-generics-traits-macros.zh-CN.md) | [language/07-generics-traits-macros.en.md](language/07-generics-traits-macros.en.md) | frozen |
| LI-SPEC-LANG-080 | FFI, ABI, and system boundaries | [language/08-ffi.zh-CN.md](language/08-ffi.zh-CN.md) | [language/08-ffi.en.md](language/08-ffi.en.md) | frozen |
| LI-SPEC-LANG-090 | Numerics, strings, reflection, and serialization | [language/09-numerics-strings.zh-CN.md](language/09-numerics-strings.zh-CN.md) | [language/09-numerics-strings.en.md](language/09-numerics-strings.en.md) | frozen |
| LI-SPEC-LANG-100 | Modules, visibility, and entry | [language/10-modules-entry.zh-CN.md](language/10-modules-entry.zh-CN.md) | [language/10-modules-entry.en.md](language/10-modules-entry.en.md) | frozen |
| LI-SPEC-LANG-110 | Target configuration and conditional compilation | [language/11-conditional-compilation.zh-CN.md](language/11-conditional-compilation.zh-CN.md) | [language/11-conditional-compilation.en.md](language/11-conditional-compilation.en.md) | frozen |
| LI-SPEC-BILINGUAL-001 | Bilingual specification | [bilingual/README.zh-CN.md](bilingual/README.zh-CN.md) | [bilingual/README.md](bilingual/README.md) | frozen |
| LI-SPEC-DOMAINS-001 | Full-domain coverage matrix | [domains/README.zh-CN.md](domains/README.zh-CN.md) | [domains/README.md](domains/README.md) | frozen |
| LI-SPEC-TARGETS-001 | Platform and architecture Tier matrix | [targets/README.zh-CN.md](targets/README.zh-CN.md) | [targets/README.md](targets/README.md) | frozen |
| LI-SPEC-BENCH-001 | Performance, compile-speed, and memory benchmarks (first edition) | [benchmarks/README.zh-CN.md](benchmarks/README.zh-CN.md) | [benchmarks/README.md](benchmarks/README.md) | frozen |
| LI-SPEC-DIAG-001 | Diagnostics specification | [diagnostics/README.zh-CN.md](diagnostics/README.zh-CN.md) | [diagnostics/README.md](diagnostics/README.md) | frozen |
| LI-SPEC-DIAG-002 | Error-code registry | [diagnostics/codes.zh-CN.md](diagnostics/codes.zh-CN.md) | [diagnostics/codes.en.md](diagnostics/codes.en.md) | frozen |
| LI-SPEC-MANIFEST-001 | Manifest and lockfile overview | [manifest/README.zh-CN.md](manifest/README.zh-CN.md) | [manifest/README.md](manifest/README.md) | frozen |
| LI-SPEC-MANIFEST-010 | `li.toml` specification | [manifest/li-toml.zh-CN.md](manifest/li-toml.zh-CN.md) | [manifest/li-toml.en.md](manifest/li-toml.en.md) | frozen |
| LI-SPEC-MANIFEST-020 | Lockfile specification | [manifest/lockfile.zh-CN.md](manifest/lockfile.zh-CN.md) | [manifest/lockfile.en.md](manifest/lockfile.en.md) | frozen |
| LI-SPEC-PERM-001 | Permission model | [permissions/README.zh-CN.md](permissions/README.zh-CN.md) | [permissions/README.md](permissions/README.md) | frozen |
| LI-SPEC-GATES-001 | M0–M10 acceptance gates | [gates/README.zh-CN.md](gates/README.zh-CN.md) | [gates/README.md](gates/README.md) | frozen |
| LI-SPEC-LINKER-001 | Object format and linker specification | [linker/README.zh-CN.md](linker/README.zh-CN.md) | [linker/README.md](linker/README.md) | frozen |
| LI-SPEC-STDLIB-001 | C standard library and POSIX compatibility layer | [stdlib/README.zh-CN.md](stdlib/README.zh-CN.md) | [stdlib/README.md](stdlib/README.md) | frozen |

Non-normative milestone implementation records are in [quality/README.md](quality/README.md).

## 4. Process

1. Read the glossary and gates first, then the language specifications (01–11) in §3.2 order, followed by bilingual, domains, targets, benchmarks, diagnostics, manifest, permissions, linker, and standard library.
2. Reading by role (non-normative):

| Role | Start here | Continue with |
|---|---|---|
| Compiler/runtime implementers | Language specifications (01–11) | Bilingual, diagnostics, permissions, gates |
| Package manager and toolchain implementers | Manifest and lockfile, permissions | Diagnostics, targets, domains |
| Specification reviewers and auditors | Glossary, gates | All specifications and the error-code registry |

3. When changing a specification, update the Chinese and English pair in the same commit and update the status in §3.2; record milestone evidence in `docs/quality/`.

- **REQ-INDEX-40**: A specification change **MUST** update the paired Chinese and English files and the registry in the same commit; milestone records follow the evidence format of the [gate specification](gates/README.md).

## 5. Error Codes

This index defines no error codes. Stable error codes cited by specifications are registered in the [error-code registry](diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

- **ERR-INDEX-01**: Citing an unregistered error code in the index or a document **MUST** fail the gate.

## 6. Permissions

This index grants no permissions; permission kinds and enforcement follow the [permission model](permissions/README.md).

- **REQ-INDEX-60**: No clause of this index **MUST** be read as granting file, network, process, or environment access.

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Registry completeness | Every document in §3.2 exists and is paired | Run the §9 script | All entries | Exact counts | Any miss fails |
| Link validity | All relative links resolve | Run `scripts/check_docs.py` | All documents | Zero resolution failures | Any dead link fails |
| Forbidden wording | Count is zero | Run `scripts/check_docs.py` | All documents | Exact counts | Non-zero fails |

- **BENCH-INDEX-01**: Denominators are the Chinese and English entry counts; measured by the §9 script over all entries; fallback is failure on mismatch.

## 8. Compatibility and Versions

- This index is frozen at M0 (`spec_version: 0.1.0`); specification versions advance per milestone, M0=0.1.0 through M10=1.0.0.
- Metadata fields and directory conventions are stable before 1.0.0; changes **MUST** update the Chinese and English documents and the [gate specification](gates/README.md).
- **REQ-INDEX-80**: A directory or naming change **MUST** fix every affected link in the same commit and rerun the §9 script.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-INDEX-01 | Automated script | Run the §9 script to compare heading depth and clause IDs | Prints `ok=True` |
| AC-INDEX-02 | Automated script | Check that every link in §3.2 resolves and pairs exist | 0 missing |
| AC-INDEX-03 | Explicit test item | Run `scripts/check_docs.py` | 0 error / 0 warning |

```sh
python3 - <<'PY'
import re, sys
en = open('docs/README.md', encoding='utf-8').read()
zh = open('docs/README.zh-CN.md', encoding='utf-8').read()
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
ok = (ids(en, 'REQ-INDEX') == ids(zh, 'REQ-INDEX') and len(ids(en, 'REQ-INDEX')) == 9
      and ids(en, 'AC-INDEX') == ids(zh, 'AC-INDEX') and heads(en) == heads(zh))
print(f"req={len(ids(en, 'REQ-INDEX'))}/{len(ids(zh, 'REQ-INDEX'))} "
      f"ac={len(ids(en, 'AC-INDEX'))}/{len(ids(zh, 'AC-INDEX'))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
