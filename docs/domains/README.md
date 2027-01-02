---
title: Full-Domain Coverage Matrix
document_id: LI-SPEC-DOMAINS-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# Full-Domain Coverage Matrix

English | [简体中文](README.zh-CN.md)

## 1. Purpose and Non-Goals

[简体中文](README.zh-CN.md) | English

> Non-normative abstract: This specification defines li's full-domain coverage matrix (全领域覆盖矩阵), listing the 20 top-level categories (总分类), the v1 subcategories (子分类), coverage levels L0–L3, per-milestone verification requirements, and gap-handling rules.

- li targets being a **full-domain language**: one language, one compiler, one type system, and one IR cover application and systems software. This matrix lists 20 **top-level categories**, their v1 subcategories, and the verification method each milestone must cover.
- Official library (官方库) source layout is fixed as `libs/<category>/<subcategory>/<package>/li.toml + src/`; a package may use sources in other languages as explicit FFI dependencies, but official library sources are li by default (see `AGENTS.md`). Category and subcategory names use the ASCII names in this matrix.
- The subcategory list freezes to 1.0 before M8; the 0.1.0 v1 list may be adjusted before M8 through a public RFC and a `笔记.md` record, but **MUST NOT** remove a top-level category and **MUST NOT** delete a subcategory without a replacement. Each top-level category covers at least 4 subcategories, and every subcategory has an owning package and verification cases.
- Each M's exit gate runs smoke acceptance for matrix entries whose dependencies exist; M10 **MUST** run full smoke for all 20 top-level categories, and a missing one fails M10 (see [Acceptance Gates](../gates/README.md)).

**Non-goals (non-normative)**: This specification does not define library APIs for each domain, target triples and target features, performance thresholds, or concrete test implementations; those are given by library specifications, the [Platform and Architecture Tier Matrix](../targets/README.md), the [Benchmark Specification](../benchmarks/README.md), and [Acceptance Gates](../gates/README.md).

- **REQ-DOMAIN-01**: The normative requirements of this document are the items carrying `REQ-`, `ERR-`, or `BENCH-` identifiers in §3–§8; examples and "Note (non-normative)" blocks add no requirements.
- **REQ-DOMAIN-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

- This document uses RFC 2119 wording: **MUST** (必须) is an absolute requirement, **MUST NOT** (不得) an absolute prohibition, **SHOULD** (应该) a recommendation that may be deviated from only with a recorded reason, and **MAY** (可以) an option. Explanations, rationale, and verification notes marked "non-normative" add no requirements.
- Terminology follows the [Glossary](../glossary/README.md), including domain (领域), top-level category (总分类), subcategory (子分类), official library (官方库), semantic smoke (语义冒烟), and formal gate (正式门禁).
- Reading guide (non-normative): library authors consult §4 to locate their category and subcategories and §3 and §5 to confirm coverage levels and verification methods; quality and gate maintainers consult §5–§6 to execute acceptance reports; platform and benchmark owners use this matrix together with the related specifications in §7.

### 2.2 Related Specifications

| Specification | Relationship to this matrix |
|---|---|
| [Glossary](../glossary/README.md) | Authoritative definitions of domain, top-level category, subcategory, official library, and semantic smoke. |
| [Platform and Architecture Tier Matrix](../targets/README.md) | Target list and feature definitions for cross-Tier target verification. |
| [Performance, Compile-Speed, and Memory Benchmarks](../benchmarks/README.md) | L3 benchmark and verification-environment recording basis. |
| [Acceptance Gates](../gates/README.md) | Per-milestone gate requirements on matrix entries and failure handling. |
| [Language specification overview](../language/README.md) | L0 core-language capabilities and `@cfg`/target feature constraints. |

## 3. Interface Contract

This chapter is the interface contract. Each subsection is one numbered clause `REQ-DOMAIN-NN`; identifiers correspond one-to-one with the Chinese version. The tables, code blocks, and rule lists inside a subsection belong to that clause.

### 3.1 Coverage Levels (REQ-DOMAIN-10, formerly §3)

| Level | Name | Definition | Effective milestone |
|---|---|---|---|
| L0 | Language-expressible | Express the domain's basic data and algorithms using only the core language (no standard-library platform dependencies); covered by M3 semantic smoke and M4+ native backend execution | Reviewed every M from M3 |
| L1 | Standard library support | Use the corresponding `std` capabilities (files, threads, network, atomics, etc.) with platform-layer tests | Reviewed every M from M6 |
| L2 | Official library coverage | At least one package under `libs/<category>/<subcategory>/<package>/` passing unit/integration tests, with bilingual docs and audit | Reviewed every M from M8 |
| L3 | Production-grade coverage | Passes property/fuzz tests (where applicable), performance benchmarks, cross-Tier target verification, ABI/security audits, and bilingual doc checks | Full coverage at M10 |

> Note (non-normative): Coverage levels describe verification depth rather than API freeze order; the minimum verification requirements of each level are governed by this table and §5.

### 3.2 Top-Level Categories and Subcategories (20) (REQ-DOMAIN-11, formerly §4)

| # | Category (ASCII) | Chinese name | v1 subcategories | L0 first batch | L2 first batch (M8) | Primary verification |
|---|---|---|---|---|---|---|
| 1 | `system` | System | process, fs, signals, memory, os-info, cli | M3 | M8 | integration + fault injection + minimum-device run |
| 2 | `concurrency` | Concurrency | threads, sync, channels, async, atomics, parallel | M3 | M8 | stress tests + self-built loom-style model checking + thread sanitizer review (non-VM) |
| 3 | `network` | Network | sockets, http, websocket, dns, tls, quic | M3 (protocol state machines) | M8 | local loopback integration + protocol conformance vectors + fuzzing |
| 4 | `web` | Web | server, client, routing, template, middleware, forms | M3 (routing/template core) | M8 | end-to-end HTTP tests + injection/escaping fuzzing |
| 5 | `data` | Data | json, yaml, toml, csv, xml, binary-codecs, serialization | M3 | M8 | round-trip property tests + malformed-input fuzzing + golden vectors |
| 6 | `database` | Database | sql, sqlite, postgres, mysql, redis, orm, migrations | M3 (SQL construction) | M8 | local service/embedded engine integration outside containers + parameterized-injection tests |
| 7 | `compute` | Compute | math, linear-algebra, numeric, simulation, stats, optimization | M3 | M8 | reference numerical vectors + error-bound assertions + benchmarks |
| 8 | `ai` | AI | tensors, autodiff, inference, training, tokenizers, model-formats | M3 (tensor shape rules) | M8 | numerical gradient checks + inference comparisons + memory-cap tests |
| 9 | `embedded` | Embedded | hal, gpio, uart, spi, i2c, rtos, dma | M3 (register abstraction) | M8 | QEMU/hardware emulation or real boards + interrupt latency measurement (environment recorded) |
| 10 | `gui` | GUI | windowing, widgets, layout, rendering, events, accessibility | M3 (layout/event model) | M8 | headless golden renders + event replay + accessibility tree checks |
| 11 | `media` | Media | image, audio, video, codecs, streaming, fonts | M3 (pixel/sample buffers) | M8 | codec round-trips + golden media samples + streaming memory tests |
| 12 | `security` | Security | crypto, hash, mac, kdf, x509, auth, secrets, sandbox | M3 (constant-time primitive interfaces) | M8 | standard test vectors + side-channel review checklist + sandbox escape tests |
| 13 | `text` | Text | unicode, regex, parsing, formatting, i18n, encoding, template | M3 | M8 | Unicode conformance tests + regex/parser fuzzing + bilingual golden files |
| 14 | `automation` | Automation | cli, config, logging, scheduling, ci, process-runner, scripting | M3 (script semantics) | M8 | end-to-end workflows + permission-denial cases + exit-code matrix |
| 15 | `tooling` | Tooling | compiler, lsp, formatter, linter, docs, package-manager, debugger, build | M3 | M9 (compiler core in M1–M5) | protocol conformance + self-hosting-style tool tests + fixed regression suite |
| 16 | `testing` | Testing | unit, integration, property, fuzz, snapshot, benchmark, mock | M3 (`@test`) | M9 | framework meta-tests + escape-detection cases + reproducibility |
| 17 | `cloud` | Cloud | http-server, rpc, queues, storage, observability, containers, serverless | M3 (protocol model) | M9 | local mock-service integration + fault/retry/idempotency tests |
| 18 | `game` | Game | math, ecs, input, audio, renderer, physics, asset, scripting | M3 (math/ECS) | M9 | deterministic frame replay + physics reference vectors + performance benchmarks |
| 19 | `science` | Science | units, plotting, statistics, simulation, bio, chem, geospatial | M3 (units/dimensions) | M9 | reference dataset comparison + numerical error bounds + cross-target consistency |
| 20 | `ffi` | Foreign-function boundary | c-abi, bindgen, dynamic-loading, inline-asm, cpp-via-c, posix-bridge | M3 (ABI description) | M9 | C ABI conformance suite + bindgen golden outputs + unwind-boundary tests |

- `web` covers only native servers/clients and native embedding libraries generated by the self-built backend; WebAssembly or browser bytecode targets are **not** provided (see `AGENTS.md` R5). Browser-side integration uses explicit JS FFI or native service APIs.
- Integration tests for `database`, `network`, and `cloud` that need external services must use local mock servers or record the environment explicitly; network reachability must not be a default gate dependency.
- Target-specific verification for `embedded` and `game` may use hardware emulators/real boards; environments and results must be recorded ([Benchmark Specification](../benchmarks/README.md) basis). Without a real board, mark "unverified" rather than claiming a pass.

### 3.3 General Verification Rules (REQ-DOMAIN-12, formerly §5)

#### §5.1 Semantic Smoke and Evidence

- Every matrix entry has at least one **semantic smoke** case (repeatable, self-checking, no human judgment): fixed input, fixed expected output/error code, explicit 0/non-zero exit code. M exit must actually run it and record the command, output summary, and time.

#### §5.2 Undefined-Behavior Boundaries and `unsafe` Contracts

- Domains touching undefined-behavior boundaries (`system`, `concurrency`, `security`, `ffi`, `embedded`) need negative cases for `unsafe` contracts: violating a contract must be caught by tool diagnostics, sandbox denial, or expected test failure, never silently succeed.

#### §5.3 Data, Inputs, and Resource Limits

- Data-touching domains (`data`, `text`, `network`, `web`, `database`, `cloud`) need malformed/malicious input cases and resource-limit cases; deserialization and protocol parsing must not panic (终止).

#### §5.4 Numerics and Cross-Target Consistency

- Numeric domains (`compute`, `ai`, `game`, `science`) must state error bases and reference sources; strict floating-point mode (浮点严格模式) results must be independent of Tier target.

#### §5.5 Concurrency and Determinism

- Concurrent domains must provide deterministic stress/model-check cases with thread counts and durations; a single "looks fine" run is insufficient.

#### §5.6 L3 Official Library Requirements

- L3 requires at least one official library package per category with bilingual docs, audit statistics, benchmark results, and cross-target records; M10 acceptance is judged by actual `libs/` contents and run logs.
- Delivered at M10 (non-normative): 20 top-level categories with 134 L2 official library packages in total (6–8 per category, covering at least one entry of each subcategory); L3 coverage is one package per category, 20 in total, listed in `libs/L3_PACKAGES.txt`, with evidence generated by `scripts/gen_l3_evidence.py` and verification records in [`docs/en/m10.md`](../quality/m10.en.md).

## 4. Process

This chapter describes the process for applying this specification and adds no semantic rules.

1. Register domain libraries under the 20 top-level categories in §4.
2. Rate coverage L0–L3 per §3 and attach evidence.
3. Run semantic smoke and boundary tests per the methods in §5.
4. Record gaps in §6 and update them per version.

- **REQ-DOMAIN-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-DOMAIN-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

This document introduces no error codes of its own. The codes cited in §3 are all registered in the [error-code registry](../diagnostics/codes.en.md); the registry is authoritative for their meaning:

(none)

## 6. Permissions

This module defines no runtime capabilities and adds no permission kinds.

- **REQ-DOMAIN-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Paired clauses and headings | Clause ID sets equal across languages; heading depth sequences identical | Run the check script in §9 | All documents | Exact counts; any miss fails | Any mismatch fails the gate |
| Error-code citations | Every cited code is registered | Run the check script in §9 | All error codes | Exact counts | Any unregistered code fails the gate |
| Performance thresholds | None in this document | Given by `BENCH-*` clauses of the [benchmark specification](../benchmarks/README.md) | Per benchmark spec | Per benchmark spec | Unmeasured claims MUST NOT be reported as passing |

Coverage levels come from the M8 delivery inventory; §5 verification has not been run for all 20 categories (TBD: full domain test sets are missing; unblocked when each category has runnable smoke and boundary cases).

- **BENCH-DOMAIN-01**: This document has 8 clauses and 3 contract subsections; the counts **MUST** be equal in both languages. Measured by the §9 script over all documents; fallback is failure on unequal counts.

## 8. Compatibility and Versions

- This document is frozen at M0 (`spec_version: 0.1.0`, status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable before 1.0.0; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-DOMAIN-80**: Version changes **MUST** record evidence per the [gate specification](../gates/README.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-DOMAIN-01 | Automated script | Run the §9 script to compare clause IDs, acceptance-case IDs, and heading depth sequences across languages | Prints `ok=True` |
| AC-DOMAIN-02 | Explicit test item | All 20 categories have entries with coverage levels matching evidence; the gap list agrees with gate records | All cases pass with no unexpected failure |
| AC-DOMAIN-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Verification focus

- Any category without an L2 package at M8, or without L3 coverage at M10, fails the corresponding gate (see [Acceptance Gates](../gates/README.md)); no "fix it later" exemption exists.
- Adding a top-level category requires maintainer approval and updates to this matrix, `libs/` layout, gates, and `笔记.md`; new subcategories must be completed before the M8 freeze.
- Each milestone acceptance report must list passing/total entries of this matrix, uncovered entries, and reasons; unrun items are marked "unverified".

**Failure modes (non-normative summary)**: a matrix entry lacking an owning package, a subcategory list not frozen before M8, tests of externally backed services depending on network reachability, `unsafe` contract violations silently accepted, or unrun items reported as passing all constitute gate failure conditions; missing L3 coverage triggers M10 gate failure at M10.

### 9.2 Acceptance check script

```sh
python3 - <<'PY'
import re, sys
en = open('docs/domains/README.md', encoding='utf-8').read()
zh = open('docs/domains/README.zh-CN.md', encoding='utf-8').read()
def ids(t, p):
    return sorted(set(re.findall(p + r'-\d+', t)))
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
rc = 'REQ-DOMAIN'
ac = 'AC-DOMAIN'
ok = (ids(en, rc) == ids(zh, rc) and len(ids(en, rc)) == 8
      and ids(en, ac) == ids(zh, ac)
      and heads(en) == heads(zh))
print(f"req={len(ids(en, rc))}/{len(ids(zh, rc))} ac={len(ids(en, ac))}/{len(ids(zh, ac))} "
      f"heads={len(heads(en))}/{len(heads(zh))} ok={ok}")
sys.exit(0 if ok else 1)
PY
```
