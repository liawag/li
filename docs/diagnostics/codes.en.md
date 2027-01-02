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

[简体中文](codes.zh-CN.md) | English

## 1. Purpose and Non-goals

This file is the authoritative registry of li stable error codes. It records each `LI-<CAT>-<NNNN>` error code and its meaning and defines code format, freezing rules, and change control. Diagnostic behavior and structured-field contracts are defined in the [diagnostics specification](README.md).

- Defines error-code format and freezing rules.
- Registers every stable error code cited in normative specification bodies and stable diagnostic codes produced by the M1 pilot implementation.
- Constrains the registration of new error codes in later milestones (Chinese and English registries, message catalog, and tests).
- Audience: compiler and toolchain implementers, diagnostic message-catalog and test maintainers, specification reviewers, and acceptance auditors.

**Non-goals:** does not specify diagnostic presentation wording, location algorithms, or ordering rules (defined by the diagnostics specification); does not imply that every listed error code is already produced by the current implementation or has passed acceptance; registration milestones and implementation coverage are recorded separately.

- **REQ-DIAG-REG-01**: This file is the single registration point for error-code entries; a stable diagnostic code **MUST** be registered in both this table and the Chinese registry before it can appear in a published build.
- **REQ-DIAG-REG-02**: This file **MUST NOT** define diagnostic wording, location algorithms, or ordering rules; those are defined by the diagnostics specification, and implementation acceptance scope is recorded separately by gate evidence.

## 2. Terminology References

### 2.1 Normative Wording and External Terms

The [glossary](../glossary/README.md) is the terminology baseline: error code, diagnostic template, and structured diagnostic data are defined there; category and stable error code are used per [diagnostics specification](README.md) §2.2 and §3. RFC 2119 wording (**MUST**, **MUST NOT**, **SHOULD**, **MAY**) is interpreted per glossary §2.1.

- **REQ-DIAG-REG-03**: Terms such as category and stable error code in this file **MUST** be used with the meanings defined in the glossary and the diagnostics specification and **MUST NOT** be given independent meanings.

### 2.2 Related Specifications

- Diagnostics specification and error behavior: [diagnostics specification](README.md)
- Bilingual specification: [bilingual specification](../bilingual/README.md)
- Manifest and lockfile specifications: [manifest specification](../manifest/README.md)
- Permission model: [permission model](../permissions/README.md)
- Acceptance gates: [acceptance gates](../gates/README.md)

## 3. Interface Contract

### 3.1 Format and Freezing Rules

- **REQ-DIAG-REG-04**: Error codes use the fixed form `LI-<CAT>-<NNNN>` (`<CAT>` is an uppercase ASCII category, `<NNNN>` a 4-digit decimal number); a frozen code **MUST NOT** be reused or change meaning.
- **REQ-DIAG-REG-05**: This table is the registry frozen at M0; error codes added in later milestones **MUST** be registered in this table and the Chinese table together, and update the message catalog and tests at the same time.
- **REQ-DIAG-REG-06**: The table also records stable diagnostic codes produced by the M1 pilot implementation; implementation coverage does not mean the corresponding milestone's full capability is accepted.
- **REQ-DIAG-REG-07**: Changing the meaning of a frozen error code **MUST** go through a specification change recorded in `笔记.md` (`AGENTS.md` R8 and diagnostics specification §4.4).
- **REQ-DIAG-REG-08**: Normative category-prefix scopes are defined in diagnostics specification §3.2; this table is the single registration point for code entries; `LI-LEX-0099` is the upper bound of the lexical error range, reserved and not corresponding to a single error.

### 3.2 Category Prefix Index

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

- **REQ-DIAG-REG-09**: Every error code in the registry **MUST** use a category prefix from this index, and each prefix **MUST** appear in the index exactly once.

## 4. Process

### 4.1 Adding an Error Code

1. Choose a category from the category prefixes in diagnostics specification §3.2 and select an unused four-digit number under that category in this table.
2. Add the entry to this table and the Chinese registry together, with clause-for-clause equivalent meanings.
3. Add both `zh-CN` and `en` message texts to the message catalog.
4. Add a test that asserts the stable error code and structured fields, not localized message text.
5. Run the checks in §7 and §9 and update the corresponding milestone gate evidence.

### 4.2 Modification, Pre-registration, and Deprecation

- A frozen error code **MUST NOT** change meaning or reuse its number; a new meaning **MUST** get a new number while the old entry is kept.
- A wording-only change **MUST NOT** change the error code and does not trigger a registry change.
- Some entries are pre-registered before the corresponding capability is implemented: `LI-PERM-*` is noted as registered in M8 and `LI-LOCK-*` as registered in M9; their behavior requirements are in the [permission model](../permissions/README.md) and [manifest specification](../manifest/README.md) respectively. A pre-registered entry is a registration placeholder only and grants no runtime capability.
- When the meaning of a frozen error code must really change, follow diagnostics specification §4.4 to record a specification change in `笔记.md`; keep the old entry at its original number and allocate a new number for the new meaning.

- **REQ-DIAG-REG-10**: Adding an error code **MUST** update the Chinese and English registries, the message catalog, and tests in the same change.
- **REQ-DIAG-REG-11**: A frozen error code **MUST NOT** change meaning, reuse its number, or be removed from the registry.

## 5. Error Codes

### 5.1 Registry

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

### 5.2 Error Behavior and Registration Notes

- **REQ-DIAG-REG-12**: Stable diagnostics **MUST** use a registered, frozen error code from this table; unregistered codes **MUST NOT** appear in published builds (see [diagnostics specification](README.md) §3.1).
- **REQ-DIAG-REG-13**: Changing diagnostic wording **MUST NOT** change the error code; changing an error code's meaning **MUST** go through a specification change recorded in `笔记.md`.
- **REQ-DIAG-REG-14**: Implementation coverage does not mean the corresponding milestone's full capability is accepted; acceptance follows the gates and evidence in [acceptance gates](../gates/README.md).

## 6. Permissions

This module defines no capability, capability-based permission, or sandbox boundary; those rules are in the [permission model](../permissions/README.md). This section only specifies change control for error-code registration:

- An error-code number is frozen once registered; only a specification change recorded and approved under §4.2 and `AGENTS.md` R8 may change its meaning (REQ-DIAG-REG-07).
- A module **MUST NOT** use an `LI-<CAT>-<NNNN>` identifier without registration; unregistered codes are barred from published builds by diagnostics specification §3.1 (REQ-DIAG-REG-12).
- A pre-registered entry is a registration placeholder only and grants no runtime capability.

## 7. Quantitative Metrics

This module defines no performance, latency, or throughput threshold. The checks below are exact structural checks over the registry: measurement is hardware-independent and uses no statistical resampling, so percentiles (P50/P95/P99) and confidence intervals do not apply.

| Check | Pass criterion | Measurement method | Sample | Hardware | Statistical basis | Fallback condition |
|---|---|---|---|---|---|---|
| Entry count and order | Chinese and English registries have equal entry counts and identical code sequences | AC-DIAG-REG-02 script | Both complete registries | Hardware-independent | Exact counts and line-by-line comparison | Documentation gate fails on any mismatch |
| Prefix index | Every error code's category prefix appears in the category index | AC-DIAG-REG-02 script | Both complete registries | Hardware-independent | Exact set inclusion | Fails on an unindexed prefix |
| Normative reference coverage | Every concrete error code cited by both diagnostics READMEs is registered | AC-DIAG-REG-02 script | Both READMEs and both registries | Hardware-independent | Exact set inclusion | Fails if any citation is unregistered |
| Bilingual message coverage | Every registered error code has `zh-CN` and `en` text in the message catalog | Extract registry codes and compare with message-catalog entries | Complete registry | Hardware-independent | Exact coverage | Fails if any code lacks either language; the message catalog is not implemented yet, so the item is TBD (blocker: messages are currently single-language and no catalog exists) |

## 8. Compatibility and Versioning

- `document_id` `LI-SPEC-DIAG-002` is stable across edits; paired front-matter fields other than `title` and `language` **MUST** stay equal.
- Error-code numbers are a stable cross-version interface: frozen entries **MUST NOT** change meaning, be reused, or be deleted; additions **MUST** use unused four-digit numbers under the corresponding category prefix.
- `LI-LEX-0099` remains reserved as the upper bound of the lexical error range; when a pre-registered capability is implemented, only the note is completed and the number and meaning are unchanged.
- The normative status, milestone, and specification version of this edition are recorded in its front matter; historical editions are superseded rather than silently rewritten.

- **REQ-DIAG-REG-15**: Error-code numbers, names, and meanings form a cross-version compatibility contract; a breaking change **MUST** be recorded under diagnostics specification §4.4 and keep the old number, and **MUST NOT** be made silently.

## 9. Acceptance Cases

Self-checks **SHOULD** extract every `LI-<CAT>-<NNNN>` cited in normative bodies and verify that each code appears in this table and in the other-language registry; both registries **SHOULD** have the same set of error codes with clause-for-clause equivalent meanings and be reachable from each other; a change adding an error code **SHOULD** include entries in both registries, `zh-CN` and `en` message-catalog texts, and a test asserting the error code; negative diagnostic tests **SHOULD** assert stable error codes and structured fields, not localized message text (see [diagnostics specification](README.md) §3.1).

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-DIAG-REG-01 | Explicit test item | Compare paired front-matter fields, heading depth sequences, entry counts, and category prefix indexes of both registries | 0 mismatches; paired table row counts equal |
| AC-DIAG-REG-02 | Executable command | Run the registry parity script below | Prints `req=15/15 codes=132/132 prefixes=30/30 ... ok=True` and exits 0 |
| AC-DIAG-REG-03 | Explicit test item | Scan both registries with the repository reserved-wording gate and resolve every relative link | 0 forbidden-wording matches, 0 dead links |
| AC-DIAG-REG-04 | Explicit test item | Review a change that adds an error code | Contains entries in both registries, `zh-CN` and `en` message-catalog texts, and a test asserting the error code; merge is blocked if any is missing |

```sh
python3 - <<'PY'
import re, sys
def read(path):
    return open(path, encoding='utf-8').read()
def rows(text):
    return re.findall(r'^\| `(LI-[A-Z]+-\d{4})` \| (.+?) \|\s*$', text, re.M)
def prefixes(text):
    return re.findall(r'^\| `(LI-[A-Z]+)` \|', text, re.M)
en = read('docs/diagnostics/codes.en.md')
zh = read('docs/diagnostics/codes.zh-CN.md')
er, zr = rows(en), rows(zh)
ec, zc = [c for c, _ in er], [c for c, _ in zr]
pe, pz = prefixes(en), prefixes(zh)
index = set(pe) | set(pz)
cited = set()
for path in ('docs/diagnostics/README.md', 'docs/diagnostics/README.zh-CN.md'):
    cited |= set(re.findall(r'LI-[A-Z]+-\d{4}', read(path)))
missing = sorted(cited - set(ec))
unindexed = sorted({c.rsplit('-', 1)[0] for c in ec} - index)
req_en = sorted(set(re.findall(r'REQ-DIAG-REG-\d+', en)))
req_zh = sorted(set(re.findall(r'REQ-DIAG-REG-\d+', zh)))
ok = (req_en == req_zh and len(req_en) == 15
      and len(ec) == len(zc) == 132 and ec == zc
      and len(pe) == len(pz) == 30 and pe == pz
      and all(m.strip() for _, m in er + zr)
      and not missing and not unindexed)
print(f'req={len(req_en)}/{len(req_zh)} codes={len(ec)}/{len(zc)} '
      f'prefixes={len(pe)}/{len(pz)} cited={len(cited)} '
      f'missing={len(missing)} unindexed={len(unindexed)} ok={ok}')
sys.exit(0 if ok else 1)
PY
```
