# li Specification

English | [简体中文](README.zh-CN.md)

## 1. Scope and Non-Goals

This directory is the normative specification set for the li language, toolchain interfaces, and compatibility layer. It defines observable behavior and format contracts; build, test, and release procedures are in [development](../development/README.md), implementation mapping is in [architecture](../architecture/README.md), and terminology definitions are in [glossary](../glossary/README.md).

- **In scope**: lexical and grammar rules, type and memory semantics, concurrency, error behavior, generics and macros, FFI/ABI, numerics and strings, modules and entry points, conditional compilation, C/POSIX compatibility, object format and linking, diagnostics and error codes, permissions and sandbox boundaries, manifest/lockfile formats, target tiers, domain coverage, bilingual requirements, and benchmark methods.
- **Non-goals**: this index does not restate clauses from the module documents; the implementation status of each clause is tracked by tests and release gates, not by changing the specification text.

## 2. Terminology and Precedence

- Terminology and RFC 2119 wording (**MUST**, **MUST NOT**, **SHOULD**, **MAY**) follow the [glossary](../glossary/README.md).
- On conflict: the language specification governs language semantics; the [error-code registry](diagnostics/codes.en.md) governs code meanings; the [manifest](manifest/README.md) and [stdlib](stdlib/README.md) specifications govern their formats and interfaces; this index only describes organization.

## 3. Clause Identifiers

Stable clauses use `REQ-<AREA>-<NN>` for requirements, `ERR-<AREA>-<NN>` for failure conditions, `BENCH-<AREA>-<NN>` for measurable checks, and `AC-<AREA>-<NN>` for acceptance cases. A clause ID identifies the same requirement in both language editions; IDs are not renumbered when text is clarified.

## 4. Module Registry

| Module | Specification | Scope |
|---|---|---|
| Language overview | [language/README.md](language/README.md) | Versioning, conformance model, safety model, document map |
| Lexical structure | [language/01-lexical.en.md](language/01-lexical.en.md) | Source encoding, tokens, identifiers, literals, comments |
| Grammar | [language/02-grammar.en.md](language/02-grammar.en.md) | Grammar, declarations, expressions, statements, attributes |
| Type system | [language/03-types.en.md](language/03-types.en.md) | Types, inference, conversions, traits, layout |
| Memory model | [language/04-memory.en.md](language/04-memory.en.md) | Ownership, borrowing, lifetimes, allocation modes |
| Concurrency | [language/05-concurrency.en.md](language/05-concurrency.en.md) | Threads, atomics, memory ordering, async boundaries |
| Error handling | [language/06-errors.en.md](language/06-errors.en.md) | Panics, results, allocation failure, unwinding |
| Generics and macros | [language/07-generics-traits-macros.en.md](language/07-generics-traits-macros.en.md) | Generics, traits, declarative/procedural macros, CTFE |
| FFI and ABI | [language/08-ffi.en.md](language/08-ffi.en.md) | C ABI, symbol names, interface descriptions, unwind boundary |
| Numerics and strings | [language/09-numerics-strings.en.md](language/09-numerics-strings.en.md) | Integer/float semantics, text model, RTTI, serialization |
| Modules and entry | [language/10-modules-entry.en.md](language/10-modules-entry.en.md) | Packages, modules, visibility, initialization, entry points |
| Conditional compilation | [language/11-conditional-compilation.en.md](language/11-conditional-compilation.en.md) | `@cfg`, target features, build profiles |
| C library and POSIX | [stdlib/README.md](stdlib/README.md) | Compatibility symbol set, runtime object, error conventions |
| Linker and objects | [linker/README.md](linker/README.md) | LIOBJ1 object format, static linking, output formats |
| Diagnostics | [diagnostics/README.md](diagnostics/README.md) | Diagnostic objects, ordering, exit codes, rendering |
| Error codes | [diagnostics/codes.en.md](diagnostics/codes.en.md) | Registered `LI-<CAT>-<NNNN>` codes and prefixes |
| Permission model | [permissions/README.md](permissions/README.md) | Capability kinds, grants, sandbox boundary, tool IO |
| Manifest | [manifest/README.md](manifest/README.md) | `li.toml` and `li.lock` overview |
| `li.toml` | [manifest/li-toml.en.md](manifest/li-toml.en.md) | Manifest schema, fields, validation rules |
| `li.lock` | [manifest/lockfile.en.md](manifest/lockfile.en.md) | Lockfile schema, update and verification |
| Targets | [targets/README.md](targets/README.md) | Target triple format, tiers, feature tables |
| Domains | [domains/README.md](domains/README.md) | Domain coverage categories and evidence rules |
| Bilingual rules | [bilingual/README.md](bilingual/README.md) | Keyword parity, aliases, diagnostics, doc comments |
| Benchmarks | [../benchmarks/README.md](../benchmarks/README.md) | Measurement environment, methods, thresholds (TBD where unmeasured) |

## 5. Maintenance Rules

- Every document is paired in the same directory as `README.md` + `README.zh-CN.md` or `<name>.en.md` + `<name>.zh-CN.md`; `README.en.md` is not allowed.
- Both language editions change in the same commit with identical clause IDs, heading structure, and links to the paired file.
- New specifications are registered in §4 in the same change; a changed error-code meaning updates the registry and is recorded in an ADR under `docs/adr/` and in `CHANGELOG.md`.

## 6. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-SPEC-01 | Automated script | Run `python3 scripts/check_docs.py` | 0 errors |
| AC-SPEC-02 | Automated script | Run `<build>/li bilingual-check --root .` after building | Exits 0 |

`AC-SPEC-01` covers link validity, document pairing, forbidden wording, and error-code registration. `AC-SPEC-02` covers paired files and registry consistency across the repository.
