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

## Abstract

This specification defines the error-code contract, structured diagnostic objects, reporting and recovery behavior, tool output formats, and exit codes for li diagnostics (诊断). Error codes are machine interfaces; message text is presentation. The complete error-code list is in [`codes.md`](codes.md).

## 1. Scope, Non-Goals, and Audience

### 1.1 Scope

- Applies to all diagnostics produced by compiler frontends and backends, `li check`, `li build`, and toolchain outputs (including JSON/SARIF/LSP).
- Defines mandatory constraints on error codes and categories, minimum diagnostic-object fields, rendering-language selection, the error limit, deterministic ordering, privacy and bilingual requirements, error recovery and artifact atomicity, lint promotion rules, and tool exit codes.
- This specification uses RFC 2119 terms (**MUST**, **MUST NOT**, **SHOULD**, **MAY**); paragraphs marked "non-normative" (非规范说明) add no requirements.

### 1.2 Non-Goals

- This specification does not prescribe the exact wording of message-catalog entries for each error code; wording belongs to the presentation layer and may change without changing the error code (see §5.3).
- This specification does not define complete JSON/SARIF/LSP schemas, only the semantic fields those outputs **MUST** carry (see §5.2).

### 1.3 Audience

Compiler and toolchain implementers, diagnostic message-catalog and localization maintainers, test authors, IDE/LSP and CI integrators, and auditors and acceptance reviewers.

### 1.4 Terminology

| Chinese | English | Meaning |
|---|---|---|
| 诊断 | diagnostic | Report item emitted by the compiler or a tool, carrying a code, location, message, and severity. |
| 稳定错误码 | stable error code | Machine-interface identifier of the form `LI-<CAT>-<NNNN>` (see §2.1). |
| 类别 | category | The `<CAT>` segment of an error code, indicating the diagnostic area. |
| 主要位置 | primary location | File, byte offset, line, and column a diagnostic points to. |
| 严重级别 | severity | `error`, `warning`, or `note`. |
| 呈现层 | presentation layer | Human-facing message text and rendering-language selection. |
| 恢复 | recovery | Resynchronizing to a safe boundary after a lexical/syntax error and continuing. |
| 截断提示 | truncation notice | Stable notice explaining that diagnostics were truncated at the error limit. |
| lint 警告 | lint warning | Check that does not block builds by default and can be promoted to an error. |

## 2. Error Codes and Categories

### 2.1 Error-Code Contract

- Every stable diagnostic **MUST** carry an `LI-<CAT>-<NNNN>` error code (see [`codes.md`](codes.md)); codes are machine interfaces, while message text is presentation. Tests **MUST NOT** assert localized messages, only error codes and structured fields.
- Unregistered diagnostic codes **MUST NOT** appear in published builds; a new diagnostic **MUST** be registered in both Chinese and English registries, the message catalog, and tests together.
- Error-code format, freezing, and reuse rules are defined in [`codes.md`](codes.md) §2; changing a code's meaning **MUST** go through a specification change recorded in `笔记.md` (see §5.3).

### 2.2 Main Categories

The main categories (类别) and their meanings are:

| Category prefix | Chinese name | English name | Scope |
|---|---|---|---|
| `LI-LEX` | 词法 | lexical | Lexical analysis |
| `LI-PARSE` | 语法 | syntax | Syntax analysis |
| `LI-ATTR` | 属性 | attributes | Attribute checking |
| `LI-TYPE` | 类型 | types | Type checking |
| `LI-OWN` | 所有权 | ownership | Ownership checking |
| `LI-BORROW` | 借用/生命周期 | borrows/lifetimes | Borrow and lifetime checking |
| `LI-CONC` | 并发/原子 | concurrency/atomics | Concurrency and atomics |
| `LI-ERR` | 异常 | exceptions | Exceptions and throwing rules |
| `LI-PANIC` | 运行时 panic | runtime panic | Runtime panics |
| `LI-MEM` | 分配器 | allocator | Allocator and memory |
| `LI-FFI` | FFI/ABI | FFI/ABI | Foreign function interface and ABI |
| `LI-TARGET` | 目标配置 | target configuration | Target configuration |
| `LI-ARITH` | 算术/转换 | arithmetic/conversion | Arithmetic and type conversion |
| `LI-ENC` | 编码 | encoding | Text encoding |
| `LI-SERDE` | 序列化 | serialization | Serialization and deserialization |
| `LI-REFL` | 反射 | reflection | Reflection and type metadata |
| `LI-TRAIT` | trait 实现 | trait impls | Trait implementation checking |
| `LI-MACRO` | 声明式宏 | declarative macros | Declarative macros |
| `LI-PROC` | 过程宏 | procedural macros | Procedural macros |
| `LI-CTFE` | 编译期求值 | compile-time evaluation | Compile-time evaluation |
| `LI-MOD` | 模块/入口 | modules/entry | Modules and entry points |
| `LI-VIS` | 可见性 | visibility | Visibility checking |
| `LI-NAME` | 名字解析 | name resolution | Name resolution |
| `LI-CFG` | 条件编译 | conditional compilation | Conditional compilation and target features |
| `LI-BILINGUAL` | 双语 | bilingual | Bilingual consistency checking |
| `LI-LINT` | lint 警告 | lint warnings | Lint checks |

The registry additionally records error-code prefixes for manifests, permissions, lockfiles, and `unsafe` (see §7 and [`codes.md`](codes.md)).

## 3. Structured Diagnostics and Rendering

### 3.1 Diagnostic Object Fields

- A diagnostic object **MUST** at least contain: stable error code, primary location (file, byte offset, line, column), message text in both Chinese and English, severity (`error`/`warning`/`note`), optional label and help text, optional fix suggestion, and optional related locations.

### 3.2 Rendering Language

- Human-readable rendering selects the language via `--lang zh-CN|en`; `--bilingual` prints both languages; machine-readable output uses stable ASCII keys and enum values.

## 4. Semantics, Recovery, and Lint Policy

### 4.1 Privacy and Bilingual Content

- Diagnostics **MUST NOT** leak details about invisible items (`LI-VIS-*` reports only "invisible or nonexistent"); **MUST NOT** expose host absolute paths (use relative or mapped virtual paths).
- Source snippets are shown verbatim, untranslated; labels, help, fix descriptions, and documentation link titles **MUST** be bilingual (see [`spec/bilingual/README.md`](../bilingual/README.md)).

### 4.2 Recovery and Artifact Atomicity

- Recovery: after a lexical/syntax error the parser **MUST** synchronize to a safe boundary and continue; a failed phase **MUST NOT** produce partial output artifacts (executables, object files, cache entries).

### 4.3 Error Limit and Deterministic Ordering

- After the first error, compilation **MUST** continue to report independently discoverable later errors up to the default limit of 100; reaching the limit **MUST** emit a stable notice about truncation rather than dropping errors silently.
- Diagnostic order **MUST** be deterministic: by file path byte order, then position, then error code; parallel compilation **MUST NOT** change the final diagnostic order.

### 4.4 Warnings and Lint Promotion

- Warnings do not block builds by default; `@deny(name)` or the build profile may promote a lint to an error; published libraries enable the corresponding strict checks by default (see [`spec/bilingual/README.md`](../bilingual/README.md) and the language specification).

## 5. Tool Output and Exit Codes

### 5.1 Exit Codes

- `li check` exit codes: 0 = no errors (warnings allowed), 1 = errors present, 2 = usage or IO/internal error.
- `li build` writes artifacts and returns 0 only when there are no errors.

### 5.2 Machine-Readable Output

- JSON/SARIF/LSP output carries complete error codes, locations, and bilingual message fields per diagnostic; the LSP `code` field uses the stable error code string.

### 5.3 Presentation-Layer Stability

- Diagnostic text is presentation: changing wording **MUST NOT** change error codes; changing a code's meaning **MUST** go through a specification change recorded in `笔记.md`.

## 6. Error Behavior Summary

The table below summarizes the error behavior specified in §2–§5 to aid implementation and acceptance review; the normative text in the sections above governs.

| Condition | Required behavior | Interface |
|---|---|---|
| Independently discoverable errors remain after the first error | Continue reporting up to the default limit of 100 | Compiler/`li check` |
| Default error limit of 100 reached | Emit a stable truncation notice; do not drop errors silently | Diagnostic stream |
| Lexical/syntax error | Parser synchronizes to a safe boundary and continues | Parser |
| Any phase fails | Produce no partial executable, object file, or cache entry | Build pipeline |
| Warnings only | `li check` returns 0; warnings do not block builds by default | `li check`/`li build` |
| Errors present | `li check` returns 1; `li build` writes no artifact and does not return 0 | `li check`/`li build` |
| Usage, IO, or internal error | `li check` returns 2 | CLI |
| Access to an invisible item | Report only "invisible or nonexistent", leaking no existence details | `LI-VIS-*` diagnostic |
| A path appears in a diagnostic | Use a relative or mapped virtual path; never expose a host absolute path | All diagnostics |
| Parallel compilation | Final diagnostic order remains file path byte order, position, error code | Compiler |

## 7. Error Code Registry

The complete list is in [`codes.md`](codes.md). The current frozen M0 entries cover all error codes cited in the specification bodies; diagnostic codes added by the M1 pilot implementation (such as `LI-PARSE-0003`…`0013` and `LI-TYPE-0001`…`0005`) are registered. The registry also contains `LI-MANIFEST-*`, `LI-PERM-*`, `LI-LOCK-*`, and `LI-UNSAFE-*` entries with notes on their registration milestones.

## 8. Verification and Conformance (Non-Normative)

- Tests **should** assert only error codes and structured fields, not localized message text (consistent with §2.1).
- Message-catalog checks **should** verify that every registered error code has both a `zh-CN` and an `en` message; registry changes **should** be checked against both Chinese and English `codes.md`, the message catalog, and tests.
- Ordering and parallelism tests **should** verify that diagnostic output under parallel compilation matches serial order; error-limit tests **should** cover the truncation notice at 100 entries.
- Exit-code tests **should** cover the 0/1/2 outcomes of `li check` and that `li build` writes no artifact when errors exist.
- The tests above **should** actually run and have evidence recorded in the corresponding milestone gate (see [`spec/gates/README.md`](../gates/README.md)).

## 9. Related Specifications

- Complete error-code list: [`codes.md`](codes.md)
- Bilingual requirements and doc comments: [`spec/bilingual/README.md`](../bilingual/README.md)
- Error semantics in the language specification: [`spec/language/06-errors.md`](../language/06-errors.md)
- Permission-denial diagnostics: [`spec/permissions/README.md`](../permissions/README.md)
- Milestone acceptance gates: [`spec/gates/README.md`](../gates/README.md)
