---
title: Error Code Registry
document_id: LI-SPEC-DIAG-002
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# Error Code Registry

## Abstract

This file is the authoritative registry of li stable error codes. It records each `LI-<CAT>-<NNNN>` error code and its meaning and defines code format, freezing rules, and change control. Diagnostic behavior and structured-field contracts are defined in [`README.md`](README.md).

## 1. Scope, Non-Goals, and Audience

### 1.1 Scope

- Defines error-code format and freezing rules.
- Registers every stable error code cited in normative specification bodies and stable diagnostic codes produced by the M1 pilot implementation.
- Constrains registration of new error codes in later milestones (Chinese and English registries, message catalog, and tests).

### 1.2 Non-Goals

- This registry does not define diagnostic presentation wording, location algorithms, or ordering rules; those are defined in [`README.md`](README.md).
- This registry does not imply that every listed error code is already produced by the current implementation or has passed acceptance; registration milestones and implementation coverage are recorded separately.

### 1.3 Audience

Compiler and toolchain implementers, diagnostic message-catalog and test maintainers, specification reviewers, and acceptance auditors. This document uses RFC 2119 terms (**MUST**, **MUST NOT**, **SHOULD**, **MAY**).

## 2. Format, Freezing, and Change Control

- Error codes use the fixed form `LI-<CAT>-<NNNN>` (`<CAT>` is an uppercase ASCII category, `<NNNN>` a 4-digit decimal number); a frozen code **MUST NOT** be reused or change meaning.
- This table is the registry frozen at M0. Error codes added in later milestones **MUST** be registered in both this table and the Chinese table, and update the message catalog and tests together.
- The table also records stable diagnostic codes produced by the M1 pilot implementation; implementation coverage does not mean the corresponding milestone's full capability is accepted.
- Changing the meaning of a frozen error code **MUST** go through a specification change recorded in `笔记.md` (`AGENTS.md` R8 and [`README.md`](README.md) §5.3).
- Normative category-prefix scopes are defined in [`README.md`](README.md) §2.2; this table is the single registration point for code entries. `LI-LEX-0099` is the upper bound of the lexical error range, reserved and not corresponding to a single error.

## 3. Category Prefix Index

| Prefix | Chinese scope | English scope |
|---|---|---|
| `LI-ARITH` | 类型层算术或转换 | Type-level arithmetic or conversion |
| `LI-ATTR` | 属性 | Attributes |
| `LI-BILINGUAL` | 双语别名与文档 | Bilingual aliases and documentation |
| `LI-BORROW` | 借用与生命周期 | Borrows and lifetimes |
| `LI-CFG` | 条件编译与特性 | Conditional compilation and features |
| `LI-CONC` | 并发与原子 | Concurrency and atomics |
| `LI-CTFE` | 编译期求值 | Compile-time evaluation |
| `LI-ENC` | 文本编码 | Text encoding |
| `LI-ERR` | 异常与抛错 | Exceptions and throwing |
| `LI-FFI` | FFI 与 ABI | FFI and ABI |
| `LI-LEX` | 词法分析 | Lexical analysis |
| `LI-LINT` | lint 警告 | Lint warnings |
| `LI-MACRO` | 声明式宏 | Declarative macros |
| `LI-MEM` | 分配器与内存 | Allocator and memory |
| `LI-MOD` | 模块与入口 | Modules and entry points |
| `LI-NAME` | 名字解析 | Name resolution |
| `LI-OWN` | 所有权 | Ownership |
| `LI-PANIC` | 运行时 panic | Runtime panic |
| `LI-PARSE` | 语法分析 | Syntax analysis |
| `LI-PROC` | 过程宏 | Procedural macros |
| `LI-REFL` | 反射与类型元数据 | Reflection and type metadata |
| `LI-SERDE` | 序列化与反序列化 | Serialization and deserialization |
| `LI-TARGET` | 目标配置 | Target configuration |
| `LI-TRAIT` | trait 实现 | Trait implementations |
| `LI-TYPE` | 类型检查 | Type checking |
| `LI-VIS` | 可见性 | Visibility |
| `LI-MANIFEST` | 清单 | Manifest |
| `LI-PERM` | 权限 | Permissions |
| `LI-LOCK` | 锁文件 | Lockfile |
| `LI-UNSAFE` | `unsafe` 边界 | `unsafe` boundary |

## 4. Registry

| Code | Meaning |
|---|---|
| `LI-ARITH-0001` | Type-level arithmetic or conversion error |
| `LI-ATTR-0001` | Unknown attribute |
| `LI-ATTR-0002` | Invalid attribute argument |
| `LI-ATTR-0003` | Attribute in a disallowed position |
| `LI-BILINGUAL-0001` | Bilingual alias declaration conflicts or is illegal |
| `LI-BILINGUAL-0002` | Published API missing the other-language alias |
| `LI-BILINGUAL-0003` | Alias declared on an impl member |
| `LI-BILINGUAL-0004` | Public documentation missing a Chinese or English section |
| `LI-BILINGUAL-0005` | Public `unsafe` API missing a bilingual safety contract |
| `LI-BORROW-0010` | Borrow-rule violation (conflicting mutable/shared borrows) |
| `LI-BORROW-0011` | Lifetime mismatch or dangling reference |
| `LI-CFG-0001` | Unknown predicate, invalid argument, or unknown target feature |
| `LI-CFG-0002` | Undeclared package feature used or enabled |
| `LI-CFG-0003` | User package redefines a reserved feature name |
| `LI-CFG-0004` | Unknown target triple or missing/mismatched target description |
| `LI-CONC-0001` | Target lacks the requested atomic width |
| `LI-CONC-0002` | Atomic memory ordering incompatible with the operation |
| `LI-CONC-0003` | Compare-exchange failure ordering stronger than success or Release-class |
| `LI-CTFE-0001` | Compile-time evaluation exceeds step, memory, or recursion limits |
| `LI-CTFE-0002` | Compile-time evaluation performs a forbidden operation |
| `LI-CTFE-0003` | Compile-time evaluation reads uninitialized memory, goes out of bounds, or produces an invalid value |
| `LI-CTFE-0004` | Compile-time evaluation constructs an invalid `bool`/`char` encoding or another invalid value |
| `LI-ENC-0001` | Text encoding error (UTF-8 or interior NUL) |
| `LI-ERR-0001` | Exception syntax used without exception support enabled |
| `LI-FFI-0001` | Unsupported ABI name or calling convention for the target |
| `LI-FFI-0002` | Internal/external symbol or `@link_name`/`@export` conflict |
| `LI-FFI-0003` | FFI-unsafe type directly in an external interface |
| `LI-FFI-0004` | Variadic promotion or use violates ABI rules |
| `LI-FFI-0005` | Unsized struct used in FFI |
| `LI-FFI-0006` | FFI layout size or alignment overflow |
| `LI-FFI-0007` | Unaligned reference to a packed field |
| `LI-FFI-0008` | ABI version or interface description hash mismatch |
| `LI-FFI-0009` | Unknown inline-assembly constraint or unsatisfiable register allocation |
| `LI-FFI-0010` | Dynamic linking or GC/RC-across-FFI restriction violated |
| `LI-FFI-0020` | Panic or exception may unwind across an FFI boundary |
| `LI-LEX-0001` | Invalid UTF-8 sequence |
| `LI-LEX-0002` | Illegal character (including non-leading BOM and illegal characters) |
| `LI-LEX-0003` | Unterminated block comment |
| `LI-LEX-0004` | Unterminated string, character, or raw string literal |
| `LI-LEX-0005` | Malformed numeric literal (leading zero, underscore placement, unknown suffix) |
| `LI-LEX-0006` | Invalid character/byte literal (empty, multiple scalars, non-ASCII byte) |
| `LI-LEX-0007` | Invalid escape sequence (`\x`/`\u{...}` range, NUL in C string, etc.) |
| `LI-LEX-0008` | `$` outside macro definitions and transcriptions |
| `LI-LEX-0099` | Upper bound of the lexical error range (reserved, not a single error) |
| `LI-LINT-0001` | Confusable identifier warning |
| `LI-LINT-0002` | Unreachable pattern arm warning |
| `LI-LINT-0003` | Unused import warning |
| `LI-LINT-0004` | Unused local variable warning (registered in M8) |
| `LI-LINT-0005` | Unreachable statement warning (registered in M8) |
| `LI-MACRO-0001` | Declarative macro syntax error or unknown macro |
| `LI-MACRO-0002` | Macro expansion mismatch, recursion limit, or hygiene error |
| `LI-MACRO-0004` | Macro call outside the expression positions allowed in 0.1.0 |
| `LI-MEM-0001` | Infallible allocation failure aborts with a diagnostic |
| `LI-MEM-0020` | Infallible allocation API used on a target without a global allocator |
| `LI-MOD-0001` | External module not found or ambiguous |
| `LI-MOD-0002` | Duplicate module declaration |
| `LI-MOD-0003` | Multiple `init` items in one module |
| `LI-MOD-0004` | Cycle in module `init` dependencies |
| `LI-MOD-0005` | Executable target has no entry function |
| `LI-MOD-0006` | Executable target has multiple entry functions |
| `LI-MOD-0007` | Library target declares an entry or uses an unsupported entry kind |
| `LI-MOD-0008` | Explicit call to an entry function |
| `LI-MOD-0009` | Entry signature does not match the entry kind |
| `LI-NAME-0001` | Undeclared name or illegal path (e.g. `super` in the root module) |
| `LI-NAME-0002` | Two glob imports conflict |
| `LI-NAME-0003` | Explicit import conflicts with an existing name |
| `LI-NAME-0004` | Duplicate item definition in one namespace |
| `LI-NAME-0005` | Package alias conflicts with the current package name or reserved names |
| `LI-OWN-0001` | Assignment to an immutable variable or binding |
| `LI-OWN-0002` | Partial move of a type implementing `Drop` |
| `LI-OWN-0003` | Direct call to `Drop::drop` |
| `LI-PANIC-0001` | Arithmetic overflow panic |
| `LI-PANIC-0002` | Division by zero or `MIN % -1` panic |
| `LI-PANIC-0003` | Negative shift amount panic |
| `LI-PANIC-0004` | String/slice index out of bounds panic |
| `LI-PANIC-0005` | Invalid slice bounds or non-character boundary panic |
| `LI-PARSE-0001` | Missing expected token |
| `LI-PARSE-0002` | Expected expression or empty statement |
| `LI-PARSE-0003` | Missing name or explicit visibility |
| `LI-PARSE-0004` | Missing semicolon |
| `LI-PARSE-0005` | Integer literal overflows 64 bits |
| `LI-PARSE-0006` | Malformed attribute syntax |
| `LI-PARSE-0007` | Attribute unsupported in the M1 pilot |
| `LI-PARSE-0008` | Invalid visibility argument (expected `pkg` or `super`) |
| `LI-PARSE-0009` | Item kind unsupported in the M1 pilot |
| `LI-PARSE-0010` | Type unsupported in the M1 pilot |
| `LI-PARSE-0011` | `else if` unsupported in the M1 pilot |
| `LI-PARSE-0012` | Generics or `where` clause unsupported in the M1 pilot |
| `LI-PARSE-0013` | Modifiers, `throws`, or body-less functions unsupported in the M1 pilot |
| `LI-PROC-0001` | Incompatible procedural-macro protocol version |
| `LI-PROC-0002` | Non-deterministic procedural macro attempted cache hit |
| `LI-PROC-0003` | Procedural macro crashed, timed out, violated protocol, or returned invalid tokens |
| `LI-REFL-0001` | Reflection or type metadata use violates restrictions |
| `LI-SERDE-0001` | Serialization derived/implemented for an unsupported type |
| `LI-SERDE-0002` | Deserialization input exceeds depth, count, length, or byte limits |
| `LI-SERDE-0003` | Deserialization would produce an invalid invariant value |
| `LI-TARGET-0003` | Target mandates `panic=abort` but the profile requires unwinding |
| `LI-TRAIT-0001` | Orphan rule violation |
| `LI-TRAIT-0002` | Overlapping trait implementations |
| `LI-TYPE-0001` | Type mismatch |
| `LI-TYPE-0002` | Call argument count or type mismatch |
| `LI-TYPE-0003` | Function may fall off the end without returning a value |
| `LI-TYPE-0004` | Assignment target is not a variable |
| `LI-TYPE-0005` | Too many local variables for the pilot limit |
| `LI-TYPE-0006` | `break`/`continue` outside a loop |
| `LI-TYPE-0010` | Literal out of range for the target type |
| `LI-TYPE-0011` | Integer/boolean misuse or missing type annotation |
| `LI-TYPE-0020` | Type cannot be uniquely determined |
| `LI-TYPE-0021` | `_` in a disallowed signature or field position |
| `LI-TYPE-0030` | Ambiguous constraint resolution (multiple candidate impls) |
| `LI-TYPE-0031` | No candidate impl satisfies the constraint |
| `LI-TYPE-0040` | `dyn Trait` object-safety violation |
| `LI-TYPE-0050` | Non-exhaustive `match` |
| `LI-TYPE-0060` | Ill-formed type (lifetime, bounds, `Sized`, etc.) |
| `LI-TYPE-0061` | Integer `as bool` is forbidden |
| `LI-TYPE-0062` | Target lacks the requested floating-point type |
| `LI-TYPE-0063` | Redefining a reserved standard-library type name in the root namespace |
| `LI-TYPE-0070` | Borrow/ownership type-check failure |
| `LI-TYPE-0071` | Trait bound or associated type not satisfied |
| `LI-TYPE-0072` | Cross-memory-mode implicit conversion (Gc/Rc/Arc handle) |
| `LI-VIS-0001` | Access to a private/invisible item |
| `LI-VIS-0002` | Access to an invisible field |
| `LI-VIS-0003` | Re-export attempts to expose a private item |
| `LI-MANIFEST-0001` | Manifest TOML syntax error |
| `LI-MANIFEST-0002` | Unknown key or table in manifest |
| `LI-MANIFEST-0003` | Invalid manifest value or type |
| `LI-MANIFEST-0004` | Manifest path escape or missing target file |
| `LI-PERM-0001` | Permission denied or capability not declared (registered in M8) |
| `LI-LOCK-0001` | Lockfile parse or version error (registered in M9) |
| `LI-LOCK-0002` | Lockfile disagrees with manifest (registered in M9) |
| `LI-LOCK-0003` | Checksum, signature, or target description hash mismatch (registered in M9) |
| `LI-UNSAFE-0001` | Dereferencing a raw pointer outside an `unsafe` block |

## 5. Error Behavior and Registration Notes

- Stable diagnostics **MUST** use a registered, frozen error code from this table; unregistered codes **MUST NOT** appear in published builds (see [`README.md`](README.md) §2.1).
- Changing diagnostic wording **MUST NOT** change the error code; changing an error code's meaning **MUST** go through a specification change recorded in `笔记.md`.
- Some entries are pre-registered before the corresponding capability is implemented: `LI-PERM-*` is noted as registered in M8 and `LI-LOCK-*` as registered in M9; their behavior requirements are in the permission model and lockfile specification respectively.
- Implementation coverage does not mean the corresponding milestone's full capability is accepted; acceptance follows the gates and evidence in `spec/gates/`.

## 6. Verification and Conformance (Non-Normative)

- Self-checks **should** extract every `LI-<CAT>-<NNNN>` cited in normative bodies and verify that each code appears in both this table and the Chinese table.
- The Chinese and English registries **should** have the same set of error codes with clause-for-clause equivalent meanings; link checks **should** confirm the two registries are reachable from each other.
- Changes adding an error code **should** include: entries in both registries, `zh-CN` and `en` texts in the message catalog, and tests asserting the error code.
- Negative diagnostic tests **should** assert stable error codes and structured fields, not localized message text (see [`README.md`](README.md) §2.1).

## 7. Related Specifications

- Diagnostics specification and error behavior: [`README.md`](README.md)
- Bilingual specification: [`spec/bilingual/README.md`](../bilingual/README.md)
- Manifest and lockfile specifications: [`spec/manifest/README.md`](../manifest/README.md)
- Permission model: [`spec/permissions/README.md`](../permissions/README.md)
- Acceptance gates: [`spec/gates/README.md`](../gates/README.md)
