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

[简体中文](README.zh-CN.md) | English

## 1. Purpose and Non-goals

This specification defines the error-code contract, structured diagnostic objects, reporting and recovery behavior, tool output formats, and exit codes for li diagnostics. Error codes are machine interfaces; message text is the presentation layer. The complete error-code list is in the [error code registry](codes.en.md).

- **In scope:** applies to every diagnostic produced by compiler front ends and back ends, `li check`, `li build`, and toolchain outputs (including JSON/SARIF/LSP); specifies mandatory constraints on error codes and categories, minimum diagnostic-object fields, rendering-language selection, the error limit, deterministic ordering, privacy and bilingual requirements, error recovery and artifact atomicity, lint promotion rules, and tool exit codes.
- **Non-goals:** does not prescribe the exact wording of message-catalog entries for each error code, and does not define complete JSON/SARIF/LSP schemas.
- **Audience:** compiler and toolchain implementers, diagnostic message-catalog and localization maintainers, test authors, IDE/LSP and CI integrators, and auditors and acceptance reviewers.

- **REQ-DIAG-01**: This specification **MUST** apply to every diagnostic produced within the scope of §1; every stable diagnostic **MUST** follow the error-code, structured-field, and exit-code contract of this specification.
- **REQ-DIAG-02**: This specification **MUST NOT** be read as prescribing message wording or complete JSON/SARIF/LSP schemas; wording belongs to the presentation layer, and an output schema only needs to carry the semantic fields specified in §3.

## 2. Terminology References

### 2.1 Normative Wording and External Terms

The [glossary](../glossary/README.md) is the terminology baseline: error code, structured diagnostic data, and diagnostic template are defined there; local terms such as diagnostic are in §2.2. This specification uses RFC 2119 wording (**MUST**, **MUST NOT**, **SHOULD**, **MAY**) with the meanings defined in glossary §2.1.

### 2.2 Local Terms for This Module

| English | 中文 | Meaning |
|---|---|---|
| diagnostic | 诊断 | Report item emitted by the compiler or a tool, carrying a code, location, message, and severity. |
| stable error code | 稳定错误码 | Machine-interface identifier of the form `LI-<CAT>-<NNNN>` (see §3.1). |
| category | 类别 | The `<CAT>` segment of an error code, indicating the diagnostic area. |
| primary location | 主要位置 | File, byte offset, line, and column a diagnostic points to. |
| severity | 严重级别 | `error`, `warning`, or `note`. |
| presentation layer | 呈现层 | Human-facing message text and rendering-language selection. |
| recovery | 恢复 | Resynchronizing to a safe boundary after a lexical/syntax error and continuing. |
| truncation notice | 截断提示 | Stable notice explaining that diagnostics were truncated at the error limit. |
| lint warning | lint 警告 | Check that does not block builds by default and can be promoted to an error. |

- **REQ-DIAG-03**: Where a local term conflicts with the glossary, the glossary governs; the local terms in §2.2 are used only inside the diagnostics module and **MUST NOT** change normative definitions in the glossary.

### 2.3 Related Specifications

- Complete error-code list: [error code registry](codes.en.md)
- Bilingual requirements and doc comments: [bilingual specification](../bilingual/README.md)
- Error semantics in the language specification: [language specification 06-errors](../language/06-errors.en.md)
- Permission-denial diagnostics: [permission model](../permissions/README.md)
- Milestone acceptance gates: [acceptance gates](../gates/README.md)

## 3. Interface Contract

### 3.1 Error-Code Contract

- **REQ-DIAG-04**: Every stable diagnostic **MUST** carry an `LI-<CAT>-<NNNN>` error code (see the [error code registry](codes.en.md)); error codes are machine interfaces while message text is the presentation layer. Tests **MUST NOT** assert localized messages, only error codes and structured fields.
- **REQ-DIAG-05**: Unregistered diagnostic codes **MUST NOT** appear in published builds; a new diagnostic **MUST** register the Chinese and English registries, the message catalog, and tests together.
- **REQ-DIAG-06**: Error-code format, freezing, and reuse rules are defined in [error code registry](codes.en.md) §3; changing a code's meaning **MUST** go through a specification change recorded in `笔记.md` (process in §4.4).

### 3.2 Main Categories

The main categories and their meanings are listed below; the complete prefix index is in [error code registry](codes.en.md) §3.2.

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

The registry also records supplementary prefixes for manifests, permissions, lockfiles, and `unsafe`: `LI-MANIFEST`, `LI-PERM`, `LI-LOCK`, and `LI-UNSAFE`.

- **REQ-DIAG-07**: The category segment of a stable diagnostic's error code **MUST** be one of the 26 main categories in this section or one of the four registered supplementary prefixes above; unregistered categories **MUST NOT** be invented.

### 3.3 Diagnostic Object Fields

- **REQ-DIAG-08**: A diagnostic object **MUST** at least contain: stable error code, primary location (file, byte offset, line, column), message text in both Chinese and English, severity (`error`/`warning`/`note`), optional label and help text, optional fix suggestion, and optional related locations.

### 3.4 Rendering Language

- **REQ-DIAG-09**: Human-readable rendering selects the language via `--lang zh-CN|en`; `--bilingual` prints both languages; machine-readable output uses stable ASCII keys and enum values.

### 3.5 Machine-Readable Output

- **REQ-DIAG-10**: JSON/SARIF/LSP output **MUST** carry complete error codes, locations, and bilingual message fields for every diagnostic; the LSP `code` field uses the stable error-code string.

### 3.6 Exit Codes

- **REQ-DIAG-11**: `li check` exit codes: 0 = no errors (warnings allowed), 1 = errors present, 2 = usage or IO/internal error. `li build` writes artifacts and returns 0 only when there are no errors.

## 4. Process

### 4.1 Error Recovery and Artifact Atomicity

- **REQ-DIAG-12**: After a lexical/syntax error the parser **MUST** synchronize to a safe boundary and continue; a failed phase **MUST NOT** produce partial output artifacts (executables, object files, cache entries).

### 4.2 Error Limit and Deterministic Ordering

- **REQ-DIAG-13**: Within one compilation, after the first error the compiler **MUST** continue reporting independently discoverable later errors up to the default limit of 100; reaching the limit **MUST** emit a stable notice about truncation rather than dropping errors silently.
- **REQ-DIAG-14**: Diagnostic order **MUST** be deterministic: by file path byte order, then position, then error code; parallel compilation **MUST NOT** change the final diagnostic order.

### 4.3 Warnings and Lint Promotion

- **REQ-DIAG-15**: Warnings do not block builds by default; `@deny(name)` or the build profile may promote a lint to an error; published libraries enable the corresponding strict checks by default (see the [bilingual specification](../bilingual/README.md) and the language specification).

### 4.4 Presentation-Layer Stability and Change Steps

Diagnostic text is the presentation layer. Changes follow these steps:

1. Determine whether the change only modifies wording: wording-only changes do not change error codes and do not modify the registry.
2. For a new or changed error code, update the Chinese and English registries, the message catalog, and tests per the process in [error code registry](codes.en.md) §4.
3. To change the meaning of a frozen error code, record a specification change under `AGENTS.md` R8 and wait for the decision before editing.
4. Run the acceptance cases in §9; any failure blocks merge.

- **REQ-DIAG-16**: Changing diagnostic wording **MUST NOT** change error codes; changing an error code's meaning **MUST** go through a specification change recorded in `笔记.md`.
- **REQ-DIAG-17**: A change adding a diagnostic or changing an error code's meaning **MUST** update the Chinese and English registries, the message catalog, and tests in the same change.

## 5. Error Codes

### 5.1 Error-Behavior Summary

The table below summarizes the error behavior specified in §3–§4 to aid implementation and acceptance review; the normative clauses above govern.

| ID | Condition | Required behavior | Interface |
|---|---|---|---|
| ERR-DIAG-01 | Independently discoverable errors remain after the first error | Continue reporting up to the default limit of 100 (REQ-DIAG-13) | Compiler / `li check` |
| ERR-DIAG-02 | Default error limit of 100 reached | Emit a stable truncation notice; do not drop errors silently (REQ-DIAG-13) | Diagnostic stream |
| ERR-DIAG-03 | Lexical/syntax error | Parser synchronizes to a safe boundary and continues (REQ-DIAG-12) | Parser |
| ERR-DIAG-04 | Any phase fails | Produce no partial executable, object file, or cache entry (REQ-DIAG-12) | Build pipeline |
| ERR-DIAG-05 | Warnings only | `li check` returns 0; warnings do not block builds by default (REQ-DIAG-11, REQ-DIAG-15) | `li check` / `li build` |
| ERR-DIAG-06 | Errors present | `li check` returns 1; `li build` writes no artifact and does not return 0 (REQ-DIAG-11) | `li check` / `li build` |
| ERR-DIAG-07 | Usage, IO, or internal error | `li check` returns 2 (REQ-DIAG-11) | CLI |
| ERR-DIAG-08 | Access to an invisible item | Report only "invisible or nonexistent", leaking no existence details (REQ-DIAG-19) | `LI-VIS-*` diagnostic |
| ERR-DIAG-09 | A path appears in a diagnostic | Use a relative or mapped virtual path; never expose a host absolute path (REQ-DIAG-19) | All diagnostics |
| ERR-DIAG-10 | Parallel compilation | Final diagnostic order remains file path byte order, position, error code (REQ-DIAG-14) | Compiler |
| ERR-DIAG-11 | Unregistered diagnostic code in a published build | Must not occur; replace with a registered error code (REQ-DIAG-05) | Compiler / toolchain |

### 5.2 Error-Code Registry

The complete list is in the [error code registry](codes.en.md). The current frozen M0 entries cover all error codes cited in the specification bodies; diagnostic codes added by the M1 pilot implementation (such as `LI-PARSE-0003`…`0013` and `LI-TYPE-0001`…`0005`) are registered. The registry also contains `LI-MANIFEST-*`, `LI-PERM-*`, `LI-LOCK-*`, and `LI-UNSAFE-*` entries with notes on their registration milestones.

- **REQ-DIAG-18**: Every concrete `LI-<CAT>-<NNNN>` error code cited in normative bodies **MUST** be registered in the [error code registry](codes.en.md); when an error code is added or changed, citations and both registries **MUST** stay in sync.

## 6. Permissions

This section specifies the privacy boundary and bilingual visibility of diagnostic output; capability grants, capability-based permissions, and sandbox boundaries are owned by the [permission model](../permissions/README.md).

- **REQ-DIAG-19**: Diagnostics **MUST NOT** leak details about invisible items (`LI-VIS-*` reports only "invisible or nonexistent"); **MUST NOT** expose host absolute paths (use relative or mapped virtual paths).
- **REQ-DIAG-20**: Source snippets are shown verbatim, untranslated; labels, help, fix descriptions, and documentation link titles **MUST** be bilingual (see the [bilingual specification](../bilingual/README.md)).
- Producing, emitting, or rendering diagnostics **MUST NOT** change any permission state; this module defines no permission-denial error code, and permission-denial diagnostics are in the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

This section specifies measurable checks only and defines no performance, latency, or throughput threshold. The checks below are deterministic behavioral constraints whose measurement is independent of hardware, so percentiles (P50/P95/P99) and confidence intervals do not apply; checks that run the implementation are executed on the 4-core/8GB benchmark host or an equivalent environment. Reproduction commands are in §9.

| Check | Pass criterion | Measurement method | Sample | Hardware | Statistical basis | Fallback condition |
|---|---|---|---|---|---|---|
| Default error limit | Continue after the first error up to 100 entries; emit a stable truncation notice at the limit | Compile inputs containing 100, 101, and 150 independently discoverable errors with `li check`; count error diagnostics and check the truncation notice | Each of the three inputs run 3 times | 4-core/8GB benchmark host | Exact counts, no resampling | Gate fails if more than 100 entries appear without a notice, or reporting stops before 100; the current implementation does not enforce this limit, so the item is TBD (blocker: truncation logic not implemented) |
| Deterministic ordering | Diagnostic sequence is identical under serial and parallel execution and ordered by path byte order, position, error code | Run a multi-file project 20 times and compare line by line; when parallel compilation exists, run with 1 thread and 4 threads | An 8-file project × 20 runs | 4-core/8GB benchmark host | Full line-by-line equality | Gate fails on any order difference or ordering-key violation; while parallel compilation is unimplemented only serial determinism is verified and the parallel part is TBD (blocker: no parallel compilation) |
| Exit codes | `li check` returns 0/1/2; `li build` with errors does not return 0 and writes no artifact | Run `li check` on valid, erroneous, and usage/IO-error inputs; run `li build -o <out>` on the erroneous input and inspect the exit code and output file | 3 inputs per class, 3 runs each | 4-core/8GB benchmark host | Exact counts | Gate fails on any mismatched exit code or artifact state |
| Rendering and machine-readable output | Human-readable output selects the language via `--lang zh-CN` or `--lang en` and prints both via `--bilingual`; every JSON/SARIF/LSP diagnostic carries complete error codes, locations, and bilingual message fields | Run `li check` with `--lang zh-CN`, `--lang en`, and `--bilingual` and compare languages; inspect every JSON/SARIF/LSP diagnostic for the fields and the LSP `code` | 3 sample classes × 2 languages × 3 runs | 4-core/8GB benchmark host | Exact field comparison | Gate fails on a missing field or language mismatch; currently only the `--lang` label switch is implemented, with `--bilingual`, JSON/SARIF, and bilingual message fields absent, so the item is TBD (blocker: CLI option and message catalog not provided) |
| Category and reference completeness | Every concrete cited error code is registered; every category prefix is indexed | AC-DIAG-01 and AC-DIAG-02 scripts | Full text of both READMEs and both registries | Hardware-independent | Exact set inclusion | Documentation gate fails on an unregistered citation or unindexed prefix |
| Bilingual message coverage | Every registered error code has both zh-CN and en texts in the message catalog | Extract registry codes and compare with message-catalog entries | Complete registry | Hardware-independent | Exact coverage | Fails if any code lacks either language; the message catalog is not implemented yet, so the item is TBD (blocker: messages are currently single-language and no catalog exists) |

## 8. Compatibility and Versioning

- `document_id` `LI-SPEC-DIAG-001` is stable across edits and identifies this document independently of its file path or language edition; paired front-matter fields other than `title` and `language` **MUST** stay equal.
- The error-code format `LI-<CAT>-<NNNN>`, the meanings of frozen error codes, the exit-code semantics in §3.6, and the default error limit of 100 in §4.2 form the cross-version compatibility contract; additions may only use unused numbers, and changes follow §4.4.
- Diagnostic codes added by the M1 pilot implementation are part of the registry; later milestones only add or record changes per §4.4, never renumbering or reusing frozen error codes.
- The normative status, milestone, and specification version of this edition are recorded in its front matter; historical editions are superseded rather than silently rewritten.

- **REQ-DIAG-21**: §3.6, §4.2, and frozen error codes form a cross-version compatibility contract; a breaking change **MUST** be recorded as a specification change under §4.4 and **MUST NOT** silently change their meaning.

## 9. Acceptance Cases

Tests **SHOULD** assert only error codes and structured fields, never localized message text (consistent with REQ-DIAG-04). Message-catalog checks **SHOULD** verify that every registered error code has both `zh-CN` and `en` text; ordering and parallelism tests **SHOULD** verify diagnostic output under parallel compilation matches serial order; error-limit tests **SHOULD** cover the truncation notice at 100 entries; exit-code tests **SHOULD** cover the 0/1/2 outcomes of `li check` and that `li build` writes no artifact when errors exist. The tests above **SHOULD** actually run and have evidence recorded in the corresponding milestone gate (see [acceptance gates](../gates/README.md)).

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-DIAG-01 | Executable command | Run the documentation-parity script below | Prints `req=21/21 err=11/11 cats=26/26 codes_ok=True ok=True` and exits 0 |
| AC-DIAG-02 | Executable command | Run the registry-parity script below | Prints `codes=132/132 prefixes=30/30 ... missing=0 unindexed=0 ok=True` and exits 0 |
| AC-DIAG-03 | Explicit test item | Scan the four module documents with the repository reserved-wording gate and resolve every relative Markdown link in them | 0 forbidden-wording matches, 0 dead links, no Emoji |
| AC-DIAG-04 | Explicit test item | Run `tests/run_diagnostics.sh`; run `li check` on valid, erroneous, usage, and IO-error samples; run `li build -o <out>` on the erroneous sample | All negative samples pass; exit codes are 0/1/2/2 in order; `li build` does not return 0 and creates no output file |
| AC-DIAG-05 | Explicit test item (TBD) | Build the error-limit, parallel-ordering, bilingual-message, and rendering/machine-output samples from §7 and run the checks | Meets the §7 pass criteria; the current implementation lacks the corresponding capabilities, with blockers and unblock conditions stated in §7 |
| AC-DIAG-06 | Explicit test item | Compare the heading depth sequences and paired front-matter fields of both READMEs | 0 mismatches |

```sh
python3 - <<'PY'
import re, sys
en = open('docs/diagnostics/README.md', encoding='utf-8').read()
zh = open('docs/diagnostics/README.zh-CN.md', encoding='utf-8').read()
def fm(text):
    out = {}
    for line in text.splitlines()[1:]:
        if line.strip() == '---':
            break
        if ':' in line:
            k, v = line.split(':', 1)
            out[k.strip()] = v.strip()
    return out
def ids(text, prefix):
    return sorted(set(re.findall(prefix + r'-\d+', text)))
def heads(text):
    depth, fenced = [], False
    for line in text.splitlines():
        if line.startswith('```'):
            fenced = not fenced
            continue
        if not fenced:
            m = re.match(r'^(#{1,6})\s', line)
            if m:
                depth.append(len(m.group(1)))
    return depth
cats_en = re.findall(r'^\| `(LI-[A-Z]+)` \|', en, re.M)
cats_zh = re.findall(r'^\| `(LI-[A-Z]+)` \|', zh, re.M)
reg = set(re.findall(r'^\| `(LI-[A-Z]+-\d{4})` \|', open('docs/diagnostics/codes.en.md', encoding='utf-8').read(), re.M))
cited_en = set(re.findall(r'LI-[A-Z]+-\d{4}', en))
cited_zh = set(re.findall(r'LI-[A-Z]+-\d{4}', zh))
fe, fz = fm(en), fm(zh)
paired = ('document_id', 'status', 'milestone', 'spec_version', 'normative')
ok = (ids(en, 'REQ-DIAG') == ids(zh, 'REQ-DIAG') and len(ids(en, 'REQ-DIAG')) == 21
      and ids(en, 'ERR-DIAG') == ids(zh, 'ERR-DIAG') and len(ids(en, 'ERR-DIAG')) == 11
      and len(cats_en) == len(cats_zh) == 26 and cats_en == cats_zh
      and all(fe.get(k) == fz.get(k) for k in paired)
      and heads(en) == heads(zh)
      and cited_en <= reg and cited_zh <= reg)
print(f"req={len(ids(en,'REQ-DIAG'))}/{len(ids(zh,'REQ-DIAG'))} "
      f"err={len(ids(en,'ERR-DIAG'))}/{len(ids(zh,'ERR-DIAG'))} "
      f"cats={len(cats_en)}/{len(cats_zh)} "
      f"codes_ok={cited_en <= reg and cited_zh <= reg} ok={ok}")
sys.exit(0 if ok else 1)
PY
```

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
ok = (len(ec) == len(zc) == 132 and ec == zc
      and len(pe) == len(pz) == 30 and pe == pz
      and all(m.strip() for _, m in er + zr)
      and not missing and not unindexed)
print(f'codes={len(ec)}/{len(zc)} prefixes={len(pe)}/{len(pz)} '
      f'cited={len(cited)} missing={len(missing)} unindexed={len(unindexed)} ok={ok}')
sys.exit(0 if ok else 1)
PY
```
