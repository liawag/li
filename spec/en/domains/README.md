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

## 1. Purpose and Structure

- li targets being a **full-domain language**: one language, one compiler, one type system, and one IR cover application and systems software. This matrix lists 20 **top-level categories**, their v1 subcategories, and the verification method each milestone must cover.
- Official library source layout is fixed as `libs/<category>/<subcategory>/<package>/li.toml + src/`; a package may use sources in other languages as explicit FFI dependencies, but official library sources are li by default (see `AGENTS.md`). Category and subcategory names use the ASCII names in this matrix.
- The subcategory list freezes to 1.0 before M8; the 0.1.0 v1 list may be adjusted before M8 through a public RFC and a `笔记.md` record, but **MUST NOT** remove a top-level category and **MUST NOT** delete a subcategory without a replacement. Each top-level category covers at least 4 subcategories, and every subcategory has an owning package and verification cases.
- Each M's exit gate runs smoke acceptance for matrix entries whose dependencies exist; M10 must run full smoke for all 20 top-level categories, and a missing one fails M10 (see `spec/gates/`).

## 2. Coverage Levels

| Level | Name | Definition | Effective milestone |
|---|---|---|---|
| L0 | Language-expressible | Express the domain's basic data and algorithms using only the core language (no standard-library platform dependencies); covered by M3 semantic smoke and M4+ native backend execution | Reviewed every M from M3 |
| L1 | Standard library support | Use the corresponding `std` capabilities (files, threads, network, atomics, etc.) with platform-layer tests | Reviewed every M from M6 |
| L2 | Official library coverage | At least one package under `libs/<category>/<subcategory>/<package>/` passing unit/integration tests, with bilingual docs and audit | Reviewed every M from M8 |
| L3 | Production-grade coverage | Passes property/fuzz tests (where applicable), performance benchmarks, cross-Tier target verification, ABI/security audits, and bilingual doc checks | Full coverage at M10 |

## 3. Top-Level Categories and Subcategories (20)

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
- Target-specific verification for `embedded` and `game` may use hardware emulators/real boards; environments and results must be recorded (`spec/benchmarks/` basis). Without a real board, mark "unverified" rather than claiming a pass.

## 4. General Verification Rules

- Every matrix entry has at least one **semantic smoke** case (repeatable, self-checking, no human judgment): fixed input, fixed expected output/error code, explicit 0/non-zero exit code. M exit must actually run it and record the command, output summary, and time.
- Domains touching undefined-behavior boundaries (`system`, `concurrency`, `security`, `ffi`, `embedded`) need negative cases for `unsafe` contracts: violating a contract must be caught by tool diagnostics, sandbox denial, or expected test failure, never silently succeed.
- Data-touching domains (`data`, `text`, `network`, `web`, `database`, `cloud`) need malformed/malicious input cases and resource-limit cases; deserialization and protocol parsing must not panic.
- Numeric domains (`compute`, `ai`, `game`, `science`) must state error bases and reference sources; strict floating-point mode results must be independent of Tier target.
- Concurrent domains must provide deterministic stress/model-check cases with thread counts and durations; a single "looks fine" run is insufficient.
- L3 requires at least one official library package per category with bilingual docs, audit statistics, benchmark results, and cross-target records; M10 acceptance is judged by actual `libs/` contents and run logs.

## 5. Gaps and Additions

- Any category without an L2 package at M8, or without L3 coverage at M10, fails the corresponding gate (see `spec/gates/`); no "fix it later" exemption exists.
- Adding a top-level category requires maintainer approval and updates to this matrix, `libs/` layout, gates, and `笔记.md`; new subcategories must be completed before the M8 freeze.
- Each milestone acceptance report must list passing/total entries of this matrix, uncovered entries, and reasons; unrun items are marked "unverified".
