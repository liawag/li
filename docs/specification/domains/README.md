# Full-Domain Coverage Matrix

English | [简体中文](README.zh-CN.md)

## 1. Purpose and Non-Goals


> Abstract: This specification defines li's full-domain coverage matrix (全领域覆盖矩阵), listing the 20 top-level categories (总分类), the v1 subcategories (子分类), coverage levels L0–L3, per-level verification requirements, and gap-handling rules.

- li targets being a **full-domain language**: one language, one compiler, one type system, and one IR cover application and systems software. This matrix lists 20 **top-level categories**, their v1 subcategories, and the verification method each coverage level must meet.
- Official library (官方库) source layout is fixed as `libs/<category>/<subcategory>/<package>/li.toml + src/`; a package may use sources in other languages as explicit FFI dependencies, but official library sources are li by default. Category and subcategory names use the ASCII names in this matrix.
- The subcategory list is fixed at 1.0; adjustments are made through a public RFC and a `CHANGELOG.md` record, but **MUST NOT** remove a top-level category and **MUST NOT** delete a subcategory without a replacement. Each top-level category covers at least 4 subcategories, and every subcategory has an owning package and verification cases.
- Release gates **MUST** run full smoke acceptance for all 20 top-level categories, and a missing one fails the gate (see [Quality and Release Gates](../../development/gates.en.md)).

**Non-goals**: This specification does not define library APIs for each domain, target triples and target features, performance thresholds, or concrete test implementations; those are given by library specifications, the [Platform and Architecture Tier Matrix](../targets/README.md), the [Benchmark Specification](../../benchmarks/README.md), and [Quality and Release Gates](../../development/gates.en.md).

- **REQ-DOMAIN-02**: This document **MUST NOT** be read as granting permissions beyond §6; where documents conflict, ownership is decided per §2.2 of the [glossary](../../glossary/README.md).

## 2. Terminology

### 2.1 Normative Language and Terms

- This document uses RFC 2119 wording: **MUST** (必须) is an absolute requirement, **MUST NOT** (不得) an absolute prohibition, **SHOULD** (应该) a recommendation that may be deviated from only with a recorded reason, and **MAY** (可以) an option. 
- Terminology follows the [Glossary](../../glossary/README.md), including domain (领域), top-level category (总分类), subcategory (子分类), official library (官方库), semantic smoke (语义冒烟), and formal gate (正式门禁).
- Reading guide: library authors consult §4 to locate their category and subcategories and §3 and §5 to confirm coverage levels and verification methods; quality and gate maintainers consult §5–§6 to execute acceptance reports; platform and benchmark owners use this matrix together with the related specifications in §7.

### 2.2 Related Specifications

| Specification | Relationship to this matrix |
|---|---|
| [Glossary](../../glossary/README.md) | Authoritative definitions of domain, top-level category, subcategory, official library, and semantic smoke. |
| [Platform and Architecture Tier Matrix](../targets/README.md) | Target list and feature definitions for cross-Tier target verification. |
| [Performance, Compile-Speed, and Memory Benchmarks](../../benchmarks/README.md) | L3 benchmark and verification-environment recording basis. |
| [Quality and Release Gates](../../development/gates.en.md) | Gate requirements on matrix entries and failure handling. |
| [Language specification overview](../language/README.md) | L0 core-language capabilities and `@cfg`/target feature constraints. |

## 3. Interface Contract


### 3.1 Coverage Levels (REQ-DOMAIN-10)

| Level | Name | Definition |
|---|---|---|
| L0 | Language-expressible | Express the domain's basic data and algorithms using only the core language (no standard-library platform dependencies); verified by semantic smoke and native backend execution |
| L1 | Standard library support | Use the corresponding `std` capabilities (files, threads, network, atomics, etc.) with platform-layer tests |
| L2 | Official library coverage | At least one package under `libs/<category>/<subcategory>/<package>/` passing unit/integration tests, with bilingual docs and audit |
| L3 | Production-grade coverage | Passes property/fuzz tests (where applicable), performance benchmarks, cross-Tier target verification, ABI/security audits, and bilingual doc checks |

> Note: Coverage levels describe verification depth rather than API freeze order; the minimum verification requirements of each level are governed by this table and §5.

### 3.2 Top-Level Categories and Subcategories (20) (REQ-DOMAIN-11)

| # | Category (ASCII) | Chinese name | v1 subcategories | Primary verification |
|---|---|---|---|---|
| 1 | `system` | System | process, fs, signals, memory, os-info, cli | integration + fault injection + minimum-device run |
| 2 | `concurrency` | Concurrency | threads, sync, channels, async, atomics, parallel | stress tests + self-built loom-style model checking + thread sanitizer review (non-VM) |
| 3 | `network` | Network | sockets, http, websocket, dns, tls, quic | local loopback integration + protocol conformance vectors + fuzzing |
| 4 | `web` | Web | server, client, routing, template, middleware, forms | end-to-end HTTP tests + injection/escaping fuzzing |
| 5 | `data` | Data | json, yaml, toml, csv, xml, binary-codecs, serialization | round-trip property tests + malformed-input fuzzing + golden vectors |
| 6 | `database` | Database | sql, sqlite, postgres, mysql, redis, orm, migrations | local service/embedded engine integration outside containers + parameterized-injection tests |
| 7 | `compute` | Compute | math, linear-algebra, numeric, simulation, stats, optimization | reference numerical vectors + error-bound assertions + benchmarks |
| 8 | `ai` | AI | tensors, autodiff, inference, training, tokenizers, model-formats | numerical gradient checks + inference comparisons + memory-cap tests |
| 9 | `embedded` | Embedded | hal, gpio, uart, spi, i2c, rtos, dma | QEMU/hardware emulation or real boards + interrupt latency measurement (environment recorded) |
| 10 | `gui` | GUI | windowing, widgets, layout, rendering, events, accessibility | headless golden renders + event replay + accessibility tree checks |
| 11 | `media` | Media | image, audio, video, codecs, streaming, fonts | codec round-trips + golden media samples + streaming memory tests |
| 12 | `security` | Security | crypto, hash, mac, kdf, x509, auth, secrets, sandbox | standard test vectors + side-channel review checklist + sandbox escape tests |
| 13 | `text` | Text | unicode, regex, parsing, formatting, i18n, encoding, template | Unicode conformance tests + regex/parser fuzzing + bilingual golden files |
| 14 | `automation` | Automation | cli, config, logging, scheduling, ci, process-runner, scripting | end-to-end workflows + permission-denial cases + exit-code matrix |
| 15 | `tooling` | Tooling | compiler, lsp, formatter, linter, docs, package-manager, debugger, build | protocol conformance + self-hosting-style tool tests + fixed regression suite |
| 16 | `testing` | Testing | unit, integration, property, fuzz, snapshot, benchmark, mock | framework meta-tests + escape-detection cases + reproducibility |
| 17 | `cloud` | Cloud | http-server, rpc, queues, storage, observability, containers, serverless | local mock-service integration + fault/retry/idempotency tests |
| 18 | `game` | Game | math, ecs, input, audio, renderer, physics, asset, scripting | deterministic frame replay + physics reference vectors + performance benchmarks |
| 19 | `science` | Science | units, plotting, statistics, simulation, bio, chem, geospatial | reference dataset comparison + numerical error bounds + cross-target consistency |
| 20 | `ffi` | Foreign-function boundary | c-abi, bindgen, dynamic-loading, inline-asm, cpp-via-c, posix-bridge | C ABI conformance suite + bindgen golden outputs + unwind-boundary tests |

- `web` covers only native servers/clients and native embedding libraries generated by the self-built backend; WebAssembly or browser bytecode targets are **not** provided (see the non-VM isolation rule in the permission model). Browser-side integration uses explicit JS FFI or native service APIs.
- Integration tests for `database`, `network`, and `cloud` that need external services must use local mock servers or record the environment explicitly; network reachability must not be a default gate dependency.
- Target-specific verification for `embedded` and `game` may use hardware emulators/real boards; environments and results must be recorded ([Benchmark Specification](../../benchmarks/README.md) basis). Without a real board, mark "unverified" rather than claiming a pass.

### 3.3 General Verification Rules (REQ-DOMAIN-12)

#### §5.1 Semantic Smoke and Evidence

- Every matrix entry has at least one **semantic smoke** case (repeatable, self-checking, no human judgment): fixed input, fixed expected output/error code, explicit 0/non-zero exit code. Release gates must actually run it and record the command, output summary, and time.

#### §5.2 Undefined-Behavior Boundaries and `unsafe` Contracts

- Domains touching undefined-behavior boundaries (`system`, `concurrency`, `security`, `ffi`, `embedded`) need negative cases for `unsafe` contracts: violating a contract must be caught by tool diagnostics, sandbox denial, or expected test failure, never silently succeed.

#### §5.3 Data, Inputs, and Resource Limits

- Data-touching domains (`data`, `text`, `network`, `web`, `database`, `cloud`) need malformed/malicious input cases and resource-limit cases; deserialization and protocol parsing must not panic (终止).

#### §5.4 Numerics and Cross-Target Consistency

- Numeric domains (`compute`, `ai`, `game`, `science`) must state error bases and reference sources; strict floating-point mode (浮点严格模式) results must be independent of Tier target.

#### §5.5 Concurrency and Determinism

- Concurrent domains must provide deterministic stress/model-check cases with thread counts and durations; a single "looks fine" run is insufficient.

#### §5.6 L3 Official Library Requirements

- L3 requires at least one official library package per category with bilingual docs, audit statistics, benchmark results, and cross-target records; acceptance is judged by actual `libs/` contents and run logs.
- Current delivery: 20 top-level categories with L2 official library packages (covering at least one entry of each subcategory); L3 coverage is one package per category, listed in `libs/L3_PACKAGES.txt`, with evidence generated by `scripts/gen_l3_evidence.py`.

## 4. Process


1. Register domain libraries under the 20 top-level categories in §4.
2. Rate coverage L0–L3 per §3 and attach evidence.
3. Run semantic smoke and boundary tests per the methods in §5.
4. Record gaps in §6 and update them per version.

- **REQ-DOMAIN-40**: An implementation **MUST** apply this specification in the order above; failure at any step **MUST NOT** produce a build artifact that is subject to acceptance.

## 5. Error Codes

- **ERR-DOMAIN-01**: The error behavior listed here **MUST** be reported with the stable error code shown in §5 or registered in the [error-code registry](../diagnostics/codes.en.md); unregistered codes **MUST NOT** appear in published builds.

This document introduces no error codes of its own. The codes cited in §3 are all registered in the [error-code registry](../diagnostics/codes.en.md); the registry is authoritative for their meaning:


## 6. Permissions


- **REQ-DOMAIN-60**: No clause of this document **MUST** be read as granting file, network, process, or environment access; grant, declaration, and enforcement of permissions follow the [permission model](../permissions/README.md).

## 7. Quantitative Metrics

| Metric | Target | Measurement method | Sample | Counting rule | Fallback |
|---|---|---|---|---|---|
| Error-code citations | Every cited code is registered | Run `python3 scripts/check_docs.py` | All error codes | Exact counts | Any unregistered code fails the gate |

Coverage levels come from the current repository inventory; §5 verification has not been run for all 20 categories (TBD: full domain test sets are missing; unblocked when each category has runnable smoke and boundary cases).


## 8. Compatibility and Versions

- This document is fixed at specification version 1.0.0 (status `frozen`); semantic changes are introduced only by a new edition, with a deprecation warning at least one edition in advance.
- Error codes and error behavior are stable; adding or changing a code **MUST** update the [error-code registry](../diagnostics/codes.en.md) and stay paired across languages.
- **REQ-DOMAIN-80**: Version changes **MUST** record evidence per the [gate specification](../../development/gates.en.md); a target not declared in the target matrix **MUST NOT** be claimed as supported.

## 9. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-DOMAIN-02 | Explicit test item | All 20 categories have entries with coverage levels matching evidence; the gap list agrees with gate records | All cases pass with no unexpected failure |
| AC-DOMAIN-03 | Automated script | Check every error code cited in the body is registered | 0 unregistered codes |

### 9.1 Verification focus

- Any category without an L2 package, or without L3 coverage, fails the gate (see [Quality and Release Gates](../../development/gates.en.md)); no "fix it later" exemption exists.
- Adding a top-level category requires maintainer approval and updates to this matrix, `libs/` layout, gates, and `CHANGELOG.md`; new subcategories must update the list and tests in the same change.
- Each release acceptance report must list passing/total entries of this matrix, uncovered entries, and reasons; unrun items are marked "unverified".

**Failure modes**: a matrix entry lacking an owning package, a subcategory list without a fixed revision, tests of externally backed services depending on network reachability, `unsafe` contract violations silently accepted, or unrun items reported as passing all constitute gate failure conditions; missing L3 coverage fails the release gate.

