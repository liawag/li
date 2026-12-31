---
title: Diagnostics Specification
document_id: LI-SPEC-DIAG-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# Diagnostics Specification

## 1. Error Codes and Categories

- Every stable diagnostic **MUST** carry an `LI-<CAT>-<NNNN>` error code (see `codes.md`); codes are machine interfaces, while message text is presentation. Tests **MUST NOT** assert localized messages, only error codes and structured fields.
- Main categories: `LI-LEX` (lexical), `LI-PARSE` (syntax), `LI-ATTR` (attributes), `LI-TYPE` (types), `LI-OWN` (ownership), `LI-BORROW` (borrows/lifetimes), `LI-CONC` (concurrency/atomics), `LI-ERR` (exceptions), `LI-PANIC` (runtime panic), `LI-MEM` (allocator), `LI-FFI` (FFI/ABI), `LI-TARGET` (target configuration), `LI-ARITH` (arithmetic/conversion), `LI-ENC` (encoding), `LI-SERDE` (serialization), `LI-REFL` (reflection), `LI-TRAIT` (trait impls), `LI-MACRO` (declarative macros), `LI-PROC` (procedural macros), `LI-CTFE` (compile-time evaluation), `LI-MOD` (modules/entry), `LI-VIS` (visibility), `LI-NAME` (name resolution), `LI-CFG` (conditional compilation), `LI-BILINGUAL` (bilingual), `LI-LINT` (lint warnings).
- Unregistered diagnostic codes **MUST NOT** appear in published builds; a new diagnostic **MUST** be registered in both Chinese and English registries, the message catalog, and tests together.

## 2. Structured Diagnostics

- A diagnostic object **MUST** at least contain: stable error code, primary location (file, byte offset, line, column), message text in both Chinese and English, severity (`error`/`warning`/`note`), optional label and help text, optional fix suggestion, and optional related locations.
- Human-readable rendering selects the language via `--lang zh-CN|en`; `--bilingual` prints both languages; machine-readable output uses stable ASCII keys and enum values.
- After the first error, compilation **MUST** continue to report independently discoverable later errors up to the default limit of 100; reaching the limit emits a stable notice about truncation rather than dropping errors silently.
- Diagnostic order **MUST** be deterministic: by file path byte order, then position, then error code; parallel compilation must not change the final diagnostic order.

## 3. Semantics and Contracts

- Diagnostics **MUST NOT** leak details about invisible items (`LI-VIS-*` reports only "invisible or nonexistent"); **MUST NOT** expose host absolute paths (use relative or mapped virtual paths).
- Source snippets are shown verbatim, untranslated; labels, help, fix descriptions, and documentation link titles must be bilingual (see `spec/bilingual/`).
- Recovery: after a lexical/syntax error the parser **MUST** synchronize to a safe boundary and continue; a failed phase must not produce partial output artifacts (executables, object files, cache entries).
- Warnings do not block builds by default; `@deny(name)` or the build profile may promote a lint to an error; published libraries enable the corresponding strict checks by default (see `spec/bilingual/` and the language specification).

## 4. Tool Output

- `li check` exit codes: 0 = no errors (warnings allowed), 1 = errors present, 2 = usage or IO/internal error. `li build` writes artifacts and returns 0 only when there are no errors.
- JSON/SARIF/LSP output carries complete error codes, locations, and bilingual message fields per diagnostic; the LSP `code` field uses the stable error code string.
- Diagnostic text is presentation: changing wording must not change error codes; changing a code's meaning requires a specification change recorded in `笔记.md`.

## 5. Error Code Registry

The complete list is in [`codes.md`](codes.md). The current frozen M0 entries cover all error codes cited in the specification bodies; diagnostic codes added by the M1 pilot implementation (such as `LI-PARSE-0003`…`0013` and `LI-TYPE-0001`…`0005`) are registered.
