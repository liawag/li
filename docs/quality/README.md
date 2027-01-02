---
title: Milestone Record Index
document_id: LI-DOC-INDEX-001
status: stable
milestone: M0
spec_version: 0.1.0
normative: false
language: en
---

# Milestone Record Index

English | [简体中文](README.zh-CN.md)

## 1. Purpose and Non-Goals

This directory holds li's non-normative milestone records and delivery evidence. Normative documents live in the module directories under `docs/`, indexed by the [master specification index](../README.md).

- **In scope**: naming, content requirements, and the list of milestone records (§3), non-normative force (§1.1), and how evidence maps to specification clauses (§4).
- **Out of scope**: this directory defines no technical clauses and does not replace the [gate specification](../gates/README.md); where a record conflicts with the gates, the gates prevail.

### 1.1 Normative Force

All documents in this directory are non-normative (`normative: false`); they record implementation, verification, and open items of a milestone at that time.

- **REQ-QUALITY-01**: Documents in this directory **MUST NOT** add normative requirements; any requirement that binds implementations belongs in a specification module under `docs/`.
- **REQ-QUALITY-02**: Conclusions in a milestone record **MUST** be reproducible by the verification commands or evidence of that milestone.

## 2. Terminology

### 2.1 Normative Language and Terms

Terminology follows the [glossary](../glossary/README.md); `MUST`, `MUST NOT`, `SHOULD`, and `MAY` are used only in checklists of this directory and are not normative clauses.

### 2.2 Related Specifications

- [Gate specification](../gates/README.md): milestone exit conditions and evidence format.
- [Master specification index](../README.md): list of normative documents.
- [Benchmark specification](../benchmarks/README.md): measurement rules for performance and memory thresholds.

## 3. Interface Contract

### 3.1 Document Conventions (REQ-QUALITY-10)

- Records are named by milestone and stored as a pair: `mN.md` (English) and `mN.zh-CN.md` (Chinese), for example `m10.en.md` and `m10.zh-CN.md`.
- Each record keeps YAML metadata (`document_id: LI-DOC-M<N>-001`, `normative: false`, `milestone: M<N>`).
- A record states verification results as of that milestone; later changes are described by newer records or specification clauses.

- **REQ-QUALITY-11**: Milestone records **MUST** exist as Chinese/English pairs whose heading depth sequences match.
- **REQ-QUALITY-12**: Verification conclusions **MUST** state the command, environment (4 cores/8GB), and result; checks not run **MUST** be labelled unverified.

### 3.2 Milestone Record List (REQ-QUALITY-13)

| Milestone | Version | Chinese | English |
|---|---|---|---|
| M0 | 0.1.0 | [m0.zh-CN.md](m0.zh-CN.md) | [m0.en.md](m0.en.md) |
| M1 | 0.2.0 | [m1.zh-CN.md](m1.zh-CN.md) | [m1.en.md](m1.en.md) |
| M2 | 0.3.0 | [m2.zh-CN.md](m2.zh-CN.md) | [m2.en.md](m2.en.md) |
| M3 | 0.4.0 | [m3.zh-CN.md](m3.zh-CN.md) | [m3.en.md](m3.en.md) |
| M4 | 0.5.0 | [m4.zh-CN.md](m4.zh-CN.md) | [m4.en.md](m4.en.md) |
| M5 | 0.6.0 | [m5.zh-CN.md](m5.zh-CN.md) | [m5.en.md](m5.en.md) |
| M6 | 0.7.0 | [m6.zh-CN.md](m6.zh-CN.md) | [m6.en.md](m6.en.md) |
| M7 | 0.8.0 | [m7.zh-CN.md](m7.zh-CN.md) | [m7.en.md](m7.en.md) |
| M8 | 0.9.0 | [m8.zh-CN.md](m8.zh-CN.md) | [m8.en.md](m8.en.md) |
| M9 | 0.10.0 | [m9.zh-CN.md](m9.zh-CN.md) | [m9.en.md](m9.en.md) |
| M10 | 1.0.0 | [m10.zh-CN.md](m10.zh-CN.md) | [m10.en.md](m10.en.md) |

## 4. Process

1. Collect evidence per the [gate specification](../gates/README.md) when a milestone completes.
2. Record delivery scope, defect fixes, verification results, known limits, and open items in `mN.zh-CN.md` and `mN.en.md`.
3. Register the new record in §3.2 and new specifications in §3 of the [master specification index](../README.md).
4. Before committing, run the §9 script and `scripts/check_docs.py`.

- **REQ-QUALITY-40**: Milestone record updates **MUST** be committed within the same milestone as the corresponding specification or implementation change and state the 4-core/8GB acceptance environment.

## 5. Error Codes

This directory defines no error codes. Codes cited in records follow the [error-code registry](../diagnostics/codes.en.md).

- **ERR-QUALITY-01**: Citing an unregistered error code in a record **MUST** be fixed in the record or registered in the registry first.

## 6. Permissions

This directory defines no permissions. Conclusions about sandboxing, FFI, or procedural macros follow the [permission model](../permissions/README.md).

- **REQ-QUALITY-60**: No clause of this directory **MUST** be read as granting runtime permissions.

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Paired records | 11 pairs exist with matching heading depths | Run the §9 script | All records | Exact counts | Any missing record or depth mismatch fails |
| Coverage | One record per milestone | §3.2 table count | 11 milestones | Exact counts | Fewer than 11 fails |

- **BENCH-QUALITY-01**: Denominator is the 11 milestones; measured by the §9 script over all records; fallback is failure on unequal counts.

## 8. Compatibility and Versions

- This directory is a non-normative record that accumulates with milestones; committed conclusions are not rewritten, and corrections are added as notes.
- Directory and naming conventions are stable before 1.0.0; moves or renames **MUST** fix links to the records.

- **REQ-QUALITY-80**: A directory or naming change **MUST** fix every link to this directory and rerun the §9 script.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-QUALITY-01 | Automated script | Run the §9 script to compare heading depths and pair existence | Prints `ok=True` |
| AC-QUALITY-02 | Explicit test item | Check that every link in the §3.2 table resolves | 0 missing |

```sh
python3 - <<'PY'
import re, sys
pairs = [('m%d.zh-CN.md' % i, 'm%d.en.md' % i) for i in range(11)]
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
ok = True
for zh, en in pairs:
    zh_t = open('docs/quality/' + zh, encoding='utf-8').read()
    en_t = open('docs/quality/' + en, encoding='utf-8').read()
    if heads(zh_t) != heads(en_t):
        ok = False
        print('mismatch', zh, en)
print('pairs=%d ok=%s' % (len(pairs), ok))
sys.exit(0 if ok else 1)
PY
```
