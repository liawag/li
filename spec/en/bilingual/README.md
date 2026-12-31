---
title: Bilingual Specification
document_id: LI-SPEC-BILINGUAL-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# Bilingual Specification

## 1. General

- li is **fully bilingual**: Simplified Chinese and English are both authoritative languages. Language keywords, built-in types, standard and official library APIs, errors and diagnostics, documentation, tool output, and help text **MUST** have paired Chinese and English spellings or texts; missing either language is a delivery defect.
- Bilingualism is not a translation layer: sources in either language share **the same AST/IR**, and mixing Chinese and English in one program is legal and semantically identical. Chinese and English editions are generated or verified from **one source** (source files/specification sources); two hand-maintained semantic texts that may drift are not allowed.
- Specifications and documents live in per-language trees (`zh-CN/`, `en/`) with identical relative paths; both languages are added or modified in one commit (`AGENTS.md` R2). Language-switch links point to the same relative path in the other tree.
- This specification covers: keywords and built-ins, identifiers and normalization, API aliases, errors and tool output, doc comments, example verification, confusable checks, and coverage gates.

## 2. Keywords and Built-ins

- Each keyword has **one token kind** and two spellings (Chinese/English), see 01 §4; `fn` and `函` produce identical AST/IR. A third spelling or language-dependent semantics is forbidden.
- Built-in types and built-in module names (`str`, `i32`, `target`, `Option`, `Result`, etc.) are **not** required to have Chinese/English dual names in 0.1.0 and are treated as cross-language common ASCII names; their documentation must still be bilingual. Users may alias them but must not shadow built-ins.
- Keywords may not be used as ordinary identifiers; when a keyword is needed as a name, use `r#name` / `r#拼写` (01 §3). Mixing Chinese and English keywords must not change lexical or syntactic results.
- Adding a keyword or built-in **MUST** update the Chinese and English keyword tables, grammar, this specification, and related tests together; none may be omitted.

## 3. Identifiers and Normalization

- Sources must be valid UTF-8; identifiers are Unicode NFC-normalized before interning and comparison; sources and output files need not already be NFC, and the formatter emits NFC.
- Identifiers are case-sensitive with no case folding. Chinese identifiers need no English translation.
- Non-ASCII identifiers are allowed, but FFI external symbol names **MUST** be ASCII or given an explicit ASCII name via `@link_name`/`@export(name=...)` (see 08 §3).
- Display, search, and completion use the declared normalized form; two identifiers equal after normalization (e.g. combining sequence vs precomposed character) are **the same** identifier in one scope and must produce a duplicate-definition diagnostic, never two distinct names.
- Identifier normalization does not apply to string literal contents, comments, or documentation text: they are preserved verbatim (strings are not NFC-normalized).

## 4. Bilingual API Aliases

- The two language spellings of a public API (item, inherent method, trait member) are declared with `@bilingual("alias")` (02 §8): `alias` is an identifier of the other language registered in the same namespace, resolving to **the same item**, without changing item identity, layout, ABI symbol names, or the canonical documentation anchor.
- In published libraries (including the standard library and official libraries), every public API item **MUST** provide an alias in the other language; an alias must not conflict with any existing name (`LI-BILINGUAL-0001`). A public API missing an alias is a compile error in published builds (`LI-BILINGUAL-0002`); private items are not required.
- An alias affects name resolution only: `foo` and its alias have identical types, ownership, lifetimes, and generated code; the compiler **MUST NOT** generate duplicated code or duplicated symbols for aliases.
- Trait aliases are declared on the trait member; all implementations support both spellings automatically through the same member identity; impl blocks use the canonical method name and **MUST NOT** declare separate aliases (`LI-BILINGUAL-0003`).
- The standard library may additionally provide Chinese/English prelude modules, but aliases are the single source; importing either spelling with `use` is equivalent. Documentation and completion must show both the canonical name and the other-language alias.
- Cross-language export: the `name` of `@export` **MUST** be ASCII; bilingual aliases do not affect exported symbols.

## 5. Errors, Diagnostics, and Tool Output

- Every stable error code (`LI-<CAT>-<NNNN>`) **MUST** have both `zh-CN` and `en` texts in the message catalog; missing either is a defect. Error codes, structured field names, and JSON keys remain stable ASCII independent of language.
- A structured diagnostic object carries both texts: `messages.zh-CN` and `messages.en`; human-readable rendering selects one by `--lang zh-CN|en` (or `LANG`/locale mapping), and `--bilingual` shows both. Tests **MUST NOT** assert localized text, only error codes and structured fields.
- Diagnostic labels (e.g. "here", "expected"), help text, fix suggestions, and documentation link titles **MUST** be bilingual. Source snippets display source verbatim, untranslated.
- CLI `--help`, error messages, progress, and prompts **MUST** have Chinese and English versions; `li --lang en` and `li --lang zh-CN` have identical functionality and exit codes. Machine-readable output (JSON, SARIF, LSP) uses stable ASCII field names and enum values; bilingual messages may be carried in message fields.
- Tool output language **MUST NOT** affect compilation results, cache keys, or artifact bytes; multilingual support changes presentation only.
- LSP/DAP and similar protocol messages provide Chinese and English texts or select by client locale, but diagnostic codes and structured data must always be complete.

## 6. Doc Comments

- Doc comments use `///` (outer, documents the following item) and `//!` (inner, documents the enclosing module); `////` and `//!!` are ordinary comments.
- Documentation of public items **MUST** contain both a Chinese and an English section, opened by standalone line markers:
  - `@zh-CN` starts a Chinese section and `@en` starts an English section; each may occur multiple times in a comment group (e.g. per paragraph), but both languages must occur at least once (`LI-BILINGUAL-0004`).
- Standard sections use the following paired Markdown headings, in either order but always paired: `# 安全契约`/`# Safety`, `# 取消安全`/`# Cancel safety`, `# 示例`/`# Examples`, `# 错误`/`# Errors`, `# 恐慌`/`# Panics`. A public `unsafe` function missing a bilingual safety contract is `LI-BILINGUAL-0005` (also triggers the `unsafe_missing_safety_doc` lint).
- Example code blocks use the language tag `li`; examples in the `@zh-CN` and `@en` sections must be semantically equivalent, and both are extracted, compiled, and run by doctests. Non-runnable examples are tagged `li,no_run` or `li,compile_fail`; the latter must carry the expected stable error code (`// 错误码:` / `// error:`).
- The doc generator produces Chinese and English sites from the same source, with page paths, anchors, search indexes, and language switches corresponding one-to-one; field names, type names, error codes, and parameter names are not translated; Chinese pages keep canonical API names and show aliases.
- Missing either language for public library item docs is an error in published builds (`LI-BILINGUAL-0004`); internal library items may be single-language in 0.1.0 but bilingual is recommended.

## 7. Examples and Tests

- Chinese and English versions in doc examples, specification examples, and test fixtures must be covered by the same checks: equivalent examples produce identical test outcomes (output, exit code, error codes) item by item.
- The machine check for bilingual consistency (`li bilingual-check`, provided from M8; M0 defines the rules only) **MUST** at least verify: paired keyword tables, public API alias coverage, bilingual diagnostic catalog entries, bilingual CLI help, bilingual doc comments, and one-to-one relative paths between the language trees.
- Inconsistency is a defect: failing any item during publishing/acceptance fails the gate; "translate later" is not an exemption.

## 8. Confusable Check

- The compiler compares identifiers using the UTS #39 confusable skeleton; two distinct identifiers in one scope with the same skeleton and visually similar forms trigger a `LI-LINT-0001` warning (default `warn`). It may be disabled locally with `@allow(homoglyph)`, but published libraries are checked under the default `@deny(homoglyph)`.
- The check applies to identifier tokens only, not strings or comments; reports **MUST** list the locations of both identifiers and suggest renaming.
- The confusables table is frozen with the compiler version and records that version; Unicode updates **MUST NOT** silently change compilation results of published code (new entries only appear as warnings in a new compiler minor version).
- Conflicts between keywords and natural identifiers in another language are outside this lint; they are handled by lexical rules and `r#`.

## 9. Error Codes

- `LI-BILINGUAL-0001`: conflicting or illegal alias declaration; `LI-BILINGUAL-0002`: published API missing the other-language alias; `LI-BILINGUAL-0003`: alias declared on an impl member; `LI-BILINGUAL-0004`: public documentation missing a language section; `LI-BILINGUAL-0005`: public `unsafe` API missing a bilingual safety contract. Registry in `spec/diagnostics/codes.md`.
