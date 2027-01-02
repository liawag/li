# ADR-0003: Single Documentation Tree with Paired Files

English | [简体中文](0003-single-docs-tree.zh-CN.md)

## 1. Status

Accepted.

## 2. Context

The repository previously kept mirror documentation trees per language and dated progress records. The mirrors duplicated links and drifted in structure, while progress records mixed delivery narration with normative content. Contributors and tooling had to resolve two path trees and could not tell which parts were normative contracts.

## 3. Decision

- Keep one documentation tree under `docs/`, grouped by topic: `specification/`, `architecture/`, `development/`, `benchmarks/`, `adr/`, and `glossary/`.
- Store each document as a pair in the same directory: `README.md` with `README.zh-CN.md`, or `<name>.en.md` with `<name>.zh-CN.md`. `README.en.md` is not used.
- Do not keep dated progress records as documentation. Durable technical facts belong in the module that owns them; release history belongs in `CHANGELOG.md`; architectural decisions belong in `adr/`.
- Store paired files in the same commit and check pairing, links, headings, wording, and error-code registration in `scripts/check_docs.py` and `li bilingual-check`.

## 4. Consequences

- Every document has exactly one canonical path; language switching points to the paired file in the same directory.
- Repository links, tooling, and tests use the single tree; removed legacy paths must not be referenced.
- Progress narration is not accepted as specification content; new durable decisions are recorded as ADRs or specification clauses.
