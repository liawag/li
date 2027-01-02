# Bilingual Specification

English | [简体中文](README.zh-CN.md)

## 1. Purpose and Non-Goals


> Abstract: This specification defines li's full bilingualism (全量双语) requirements, covering keywords and built-ins, identifier normalization, bilingual API aliases, diagnostics and tool output, doc comments (文档注释), example verification, confusable (同形异义) checks, and error codes.

- li is **fully bilingual**: Simplified Chinese and English are both authoritative languages. Language keywords, built-in types, standard and official library (官方库) APIs, errors and diagnostics, documentation, tool output, and help text **MUST** have paired Chinese and English spellings or texts; missing either language is a delivery defect.
- Bilingualism is not a translation layer: sources in either language share **the same AST/IR** (abstract syntax tree / intermediate representation, 抽象语法树与中间表示), and mixing Chinese and English in one program is legal and semantically identical. Chinese and English editions are generated or verified from **one source** (source files/specification sources); two hand-maintained semantic texts that may drift are not allowed.
- Specifications and documents live in one `docs/` tree; each document is paired as `README.md` + `README.zh-CN.md` or `<name>.en.md` + `<name>.zh-CN.md` in the same directory, and both languages are added or modified in one commit (the paired-document rule in the bilingual specification). Language-switch links point to the paired file in the same directory.
- This specification covers: keywords and built-ins, identifiers and normalization, API aliases, errors and tool output, doc comments, example verification, confusable checks, and coverage gates.

### 1.1 Non-Goals

The following are outside this specification: the concrete keyword and built-in inventory is defined by language specifications [01](../language/01-lexical.en.md) and [02](../language/02-grammar.en.md); concrete standard-library and official-library APIs are defined by the corresponding library specifications; the error-code registry format is defined by the [Diagnostics Specification](../diagnostics/README.md); `li bilingual-check` provides the machine check, and this specification defines the rules.

- **REQ-BILING-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

- This document uses RFC 2119 wording: **MUST** (必须) is an absolute requirement, **MUST NOT** (不得) an absolute prohibition, **SHOULD** (应该) a recommendation that may be deviated from only with a recorded reason, and **MAY** (可以) an option. Clauses using these terms are normative requirements.
- Terminology follows the [Glossary](../../glossary/README.md); key terms are given in both Chinese and English on first use in this specification.
- Reading guide: language implementers focus on §3–§8; standard-library and official-library authors on §5–§7 and §10; toolchain and documentation-site maintainers on §6–§9. Cross-reference notation `01 §4`, `02 §8`, and `08 §3` points to the corresponding sections of language specifications [01](../language/01-lexical.en.md), [02](../language/02-grammar.en.md), and [08](../language/08-ffi.en.md).

### 2.2 Related Specifications

| Specification | Relationship to this specification |
|---|---|
| [Glossary](../../glossary/README.md) | Authoritative definitions of bilingualism, confusable, and related terms. |
| [Lexical structure and tokens](../language/01-lexical.en.md) | Normative source for the keyword table, identifier rules, and §3–§4 of this specification. |
| [Syntax and grammar](../language/02-grammar.en.md) | Grammar and semantics of the `@bilingual` attribute. |
| [FFI, ABI, and system boundaries](../language/08-ffi.en.md) | Constraints on external symbol names and `@link_name`/`@export`. |
| [Diagnostics specification](../diagnostics/README.md) and [error code registry](../diagnostics/codes.en.md) | Bilingual diagnostic text, structured fields, and error-code registration. |
| [Acceptance gates](../../development/gates.en.md) | `li bilingual-check` and publication/acceptance failure conditions. |

## 3. Interface Contract


### 3.1 Keywords and Built-ins (REQ-BILING-10)

- Each keyword has **one token kind** and two spellings (Chinese/English), see [01 §4](../language/01-lexical.en.md); `fn` and `函` produce identical AST/IR. A third spelling or language-dependent semantics **MUST NOT** be introduced.
- Built-in types and built-in module names (`str`, `i32`, `target`, `Option`, `Result`, etc.) are **not** required to have Chinese/English dual names in 0.1.0 and are treated as cross-language common ASCII names; their documentation **MUST** still be bilingual. Users **MAY** alias them but **MUST NOT** shadow built-ins.
- Keywords **MUST NOT** be used as ordinary identifiers; when a keyword is needed as a name, use `r#name` / `r#拼写` ([01 §3](../language/01-lexical.en.md)). Mixing Chinese and English keywords **MUST NOT** change lexical or syntactic results.
- Adding a keyword or built-in **MUST** update the Chinese and English keyword tables, grammar, this specification, and related tests together; no component **MAY** be omitted.

### 3.2 Identifiers and Normalization (REQ-BILING-11)

- Sources **MUST** be valid UTF-8; identifiers are Unicode NFC-normalized before interning and comparison; sources and output files need not already be NFC, and the formatter emits NFC.
- Identifiers are case-sensitive with no case folding. Chinese identifiers need no English translation.
- Non-ASCII identifiers are allowed, but FFI external symbol names **MUST** be ASCII or given an explicit ASCII name via `@link_name`/`@export(name=...)` (see [08 §3](../language/08-ffi.en.md)).
- Display, search, and completion use the declared normalized form; two identifiers equal after normalization (e.g. combining sequence vs precomposed character) are **the same** identifier in one scope and **MUST** produce a duplicate-definition diagnostic, never two distinct names.
- Identifier normalization does not apply to string literal contents, comments, or documentation text: they are preserved verbatim (strings are not NFC-normalized).

### 3.3 Bilingual API Aliases (REQ-BILING-12)

- The two language spellings of a public API (item, inherent method, trait member) are declared with `@bilingual("alias")` ([02 §8](../language/02-grammar.en.md)): `alias` is an identifier of the other language registered in the same namespace, resolving to **the same item**, without changing item identity, layout, ABI symbol names, or the canonical documentation anchor.
- In published libraries (including the standard library and official libraries), every public API item **MUST** provide an alias in the other language; an alias **MUST NOT** conflict with any existing name (`LI-BILINGUAL-0001`). A public API missing an alias is a compile error in published builds (`LI-BILINGUAL-0002`); private items are not required.
- An alias affects name resolution only: `foo` and its alias have identical types, ownership, lifetimes, and generated code; the compiler **MUST NOT** generate duplicated code or duplicated symbols for aliases.
- Trait aliases are declared on the trait member; all implementations support both spellings automatically through the same member identity; impl blocks use the canonical method name and **MUST NOT** declare separate aliases (`LI-BILINGUAL-0003`).
- The standard library **MAY** additionally provide Chinese/English prelude modules, but aliases are the single source; importing either spelling with `use` is equivalent. Documentation and completion **MUST** show both the canonical name and the other-language alias.
- Cross-language export: the `name` of `@export` **MUST** be ASCII; bilingual aliases do not affect exported symbols.

### 3.4 Errors, Diagnostics, and Tool Output (REQ-BILING-13)

- Every stable error code (`LI-<CAT>-<NNNN>`) **MUST** have both `zh-CN` and `en` texts in the message catalog; missing either is a defect. Error codes, structured field names, and JSON keys remain stable ASCII independent of language.
- A structured diagnostic object carries both texts: `messages.zh-CN` and `messages.en`; human-readable rendering selects one by `--lang zh-CN|en` (or `LANG`/locale mapping), and `--bilingual` shows both. Tests **MUST NOT** assert localized text, only error codes and structured fields.
- Diagnostic labels (e.g. "here", "expected"), help text, fix suggestions, and documentation link titles **MUST** be bilingual. Source snippets display source verbatim, untranslated.
- CLI `--help`, error messages, progress, and prompts **MUST** have Chinese and English versions; `li --lang en` and `li --lang zh-CN` have identical functionality and exit codes. Machine-readable output (JSON, SARIF, LSP) uses stable ASCII field names and enum values; bilingual messages **MAY** be carried in message fields.
- Tool output language **MUST NOT** affect compilation results, cache keys, or artifact bytes; multilingual support changes presentation only.
- LSP/DAP and similar protocol messages provide Chinese and English texts or select by client locale, but diagnostic codes and structured data **MUST** always be complete.

### 3.5 Doc Comments (REQ-BILING-14)

- Doc comments use `///` (outer, documents the following item) and `//!` (inner, documents the enclosing module); `////` and `//!!` are ordinary comments.
- Documentation of public items **MUST** contain both a Chinese and an English section, opened by standalone line markers:
  - `@zh-CN` starts a Chinese section and `@en` starts an English section; each **MAY** occur multiple times in a comment group (e.g. per paragraph), but both languages **MUST** occur at least once (`LI-BILINGUAL-0004`).
- Standard sections use the following paired Markdown headings, in either order but always paired: `# 安全契约`/`# Safety`, `# 取消安全`/`# Cancel safety`, `# 示例`/`# Examples`, `# 错误`/`# Errors`, `# 恐慌`/`# Panics`. A public `unsafe` function missing a bilingual safety contract is `LI-BILINGUAL-0005` (also triggers the `unsafe_missing_safety_doc` lint).
- Example code blocks use the language tag `li`; examples in the `@zh-CN` and `@en` sections **MUST** be semantically equivalent, and both are extracted, compiled, and run by doctests. Non-runnable examples are tagged `li,no_run` or `li,compile_fail`; the latter **MUST** carry the expected stable error code (`// 错误码:` / `// error:`).
- The doc generator produces Chinese and English sites from the same source, with page paths, anchors, search indexes, and language switches corresponding one-to-one; field names, type names, error codes, and parameter names are not translated; Chinese pages keep canonical API names and show aliases.
- Missing either language for public library item docs is an error in published builds (`LI-BILINGUAL-0004`); internal library items **MAY** be single-language in 0.1.0 but bilingual is recommended.

### 3.6 Confusable Check (REQ-BILING-15)

- The compiler compares identifiers using the UTS #39 confusable skeleton; two distinct identifiers in one scope with the same skeleton and visually similar forms trigger a `LI-LINT-0001` warning (default `warn`). It **MAY** be disabled locally with `@allow(homoglyph)`, but published libraries are checked under the default `@deny(homoglyph)`.
- The check applies to identifier tokens only, not strings or comments; reports **MUST** list the locations of both identifiers and suggest renaming.
- The confusables table is frozen with the compiler version and records that version; Unicode updates **MUST NOT** silently change compilation results of published code (new entries only appear as warnings in a new compiler minor version).
- Conflicts between keywords and natural identifiers in another language are outside this lint; they are handled by lexical rules and `r#`.

### 3.7 Failure Modes and Change Control (REQ-BILING-16)

Failure modes: missing either language edition is a delivery defect; a published API missing an alias triggers `LI-BILINGUAL-0002`; an alias declared on an impl member triggers `LI-BILINGUAL-0003`; public documentation missing a language section or a public `unsafe` API missing a bilingual safety contract triggers `LI-BILINGUAL-0004`/`LI-BILINGUAL-0005`; any failing check of `li bilingual-check` fails the gate.

This specification is fixed at version 1.0.0; later modifications follow the paired-document rule in the bilingual specification (synchronized Chinese/English changes in one commit) and the change-control rule in the gate specification (no unilateral changes to hard constraints), keeping affected language specifications, the diagnostic registry, and gate entries synchronized.

## 4. Process


1. In lexing, map Chinese and English keywords to the same token kind.
2. In semantics, map Chinese and English API aliases to the same symbol.
3. Render diagnostics and tool output by language while keeping fields and error codes identical.
4. Check doc comments in pairs per §7; homoglyphs raise lint per §8.

- **REQ-BILING-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-BILING-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

### 5.1 Error Codes (ERR-BILING-01)

| Error code | Meaning |
|---|---|
| `LI-BILINGUAL-0001` | Conflicting or illegal alias declaration |
| `LI-BILINGUAL-0002` | Published API missing the other-language alias |
| `LI-BILINGUAL-0003` | Alias declared on an impl member |
| `LI-BILINGUAL-0004` | Public documentation missing a language section |
| `LI-BILINGUAL-0005` | Public `unsafe` API missing a bilingual safety contract |

Registry in the [error code registry](../diagnostics/codes.en.md).

## 6. Permissions


- **REQ-BILING-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Error-code citations | Every cited code is registered | Run `python3 scripts/check_docs.py` | All error codes | Exact counts | Any unregistered code fails the gate |


## 8. Compatibility and Versions

- This document is fixed at specification version 1.0.0 (status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-BILING-80**: Version changes **MUST** record evidence per the [gate specification](../../development/gates.en.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-BILING-02 | Explicit test item | Equivalent Chinese and English programs yield identical ASTs and IR; switching diagnostic language changes neither error codes nor field sets | All cases pass with no unexpected failure |
| AC-BILING-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Verification focus

- Chinese and English versions in doc examples, specification examples, and test fixtures **MUST** be covered by the same checks: equivalent examples produce identical test outcomes (output, exit code, error codes) item by item.
- The machine check for bilingual consistency (`li bilingual-check`, whose rules are defined by this specification) **MUST** at least verify: paired keyword tables, public API alias coverage, bilingual diagnostic catalog entries, bilingual CLI help, bilingual doc comments, and one-to-one paired files across the documentation tree.
- The `li bilingual-check --root <dir>` covers: paired keyword tables, bilingual error-code registry entries, one-to-one paired files inside the single `docs/` tree (`README.md`/`README.zh-CN.md`, `<name>.en.md`/`<name>.zh-CN.md`), bilingual CLI help, and bilingual aliases plus `@zh-CN`/`@en` doc comments for public APIs in the `libs/` official library tree; any failure exits non-zero. Test coverage: the bilingual check case in `tests/run_tools_tests.py`, plus the recorded run of `li bilingual-check --root .` passing all 5 checks.
- Inconsistency is a defect: failing any item during publishing/acceptance fails the gate; "translate later" is not an exemption.

