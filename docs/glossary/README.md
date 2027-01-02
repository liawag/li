---
title: Glossary
document_id: LI-SPEC-GLOSSARY-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# Glossary

[简体中文](README.zh-CN.md) | English

## 1. Purpose and Non-goals

This table is the terminology baseline of the li documentation set. It assigns each core concept one canonical English name, one canonical Chinese name, and one definition so specifications, implementation notes, tests, and diagnostics refer to the same concept with the same wording.

- **In scope:** canonical term names and definitions; RFC 2119 wording conventions (§2.1); table layout and paired-row rules (§3); change control (§4); structural checks and acceptance cases (§6–§8).
- **Non-goals:** this document does not specify grammar, type rules, runtime behavior, diagnostic-code formats, permission enforcement, or numeric performance thresholds. Those rules belong to the modules listed in §2.2.

- **REQ-GLOSSARY-01**: Normative specifications, implementation notes, tests, and diagnostics **MUST** use the term names and definitions in §3.2; where another document conflicts with a term definition, this table governs.
- **REQ-GLOSSARY-02**: This document **MUST NOT** introduce rules outside terminology; grammar, runtime, diagnostic, permission, and threshold rules are owned by the modules in §2.2.

## 2. Normative Terminology and References

### 2.1 Normative Wording

This table and the specifications citing it use RFC 2119 wording: **MUST** (必须) denotes an absolute requirement, **MUST NOT** (不得) an absolute prohibition, **SHOULD** (应该) a recommendation that may be deviated from only with a recorded reason, and **MAY** (可以) an option. The term "prohibited item / MUST NOT" (禁止项) refers to absolute prohibitions under this convention.

- **REQ-GLOSSARY-03**: Requirement keywords in every specification **MUST** be interpreted with the RFC 2119 meanings defined in this section.

### 2.2 Authoritative References

| Module | Document | Rules owned |
|---|---|---|
| Language | [Language specification overview](../language/README.md) | Grammar, types, memory, concurrency, errors, generics, FFI, numerics, modules, conditional compilation |
| Bilingual | [Bilingual specification](../bilingual/README.md) | Paired-language presentation of terms, diagnostics, documentation, and tool output |
| Diagnostics | [Diagnostics specification](../diagnostics/README.md) and [error code registry](../diagnostics/codes.en.md) | Diagnostic format, stable error-code registry, exit codes |
| Permissions | [Permission model](../permissions/README.md) | Capabilities, capability-based permissions, sandbox boundaries |
| Manifest | [Manifest specification](../manifest/README.md) | `li.toml`, lockfile, package identity, permissions declaration |
| Benchmarks | [Benchmark specification](../benchmarks/README.md) | Numeric thresholds, measurement methods, benchmark host, minimum device line |
| Gates | [Acceptance gates](../gates/README.md) | Milestone exit criteria, deliverables, evidence format |
| Domains | [Domain coverage](../domains/README.md) | 20 top-level categories, library levels, coverage evidence |
| Standard library | [Standard library and C compatibility](../stdlib/README.md) | `core`/`alloc`/`std` layers, C and POSIX compatibility layer |
| Targets | [Target matrix](../targets/README.md) | Target tiers, target description, cross-compilation |
| Linker | [Linker and object format](../linker/README.md) | LIOBJ1 object format, deterministic linking, startup code |

- **REQ-GLOSSARY-04**: A definition that refers to another rule **MUST** name the owning module in §2.2 and link to that module's document; referenced paths and error codes **MUST** use that module's authoritative spelling.

## 3. Term Table Contract and Normative Terms

### 3.1 Table Contract

- **Columns:** the English edition uses `English | 中文 | Definition`; the Chinese edition uses `中文 | English | 定义`.
- **Ordering:** rows are sorted alphabetically by the English term; both editions keep the same sequence, so row *i* of one edition corresponds to row *i* of the other.
- **Literal names:** monospace identifiers such as `repr(C)`, `repr(li-stable)`, `unsafe`, and `li.toml` denote literal syntax, attributes, or API names and are not translated.
- **Equivalence:** paired definitions need not be word-for-word translations but **MUST** cover the same scope and obligations.

- **REQ-GLOSSARY-05**: Every row **MUST** have exactly three columns in the order given above; both editions **MUST** contain the same number of rows in the same order, and each paired row **MUST** carry the same English and Chinese terms.
- **REQ-GLOSSARY-06**: Monospace identifiers, attribute names, API names, and path segments **MUST NOT** be translated.
- **REQ-GLOSSARY-07**: On first use in another document, a term **MUST** appear together with its name in the other language (`AGENTS.md` §4); later occurrences in the same document **MAY** use one language only.
- **REQ-GLOSSARY-08**: A definition that refers to a numeric target **MUST** defer the number and its measurement method to the cited BENCH clause in the benchmarks module; this table **MUST NOT** state standalone numeric thresholds.

### 3.2 Normative Term Table

| English | 中文 | Definition |
|---|---|---|
| alignment | 对齐 | Modulus constraint that the address of a type or field must satisfy. |
| allocator | 分配器 | Component providing memory allocation and deallocation; the global allocator is replaceable and collections take explicit allocator parameters. |
| append-only | 只追加不删 | Rule that historical records such as notes and the category table only grow and are never deleted. |
| arena | 区域 | Explicit memory mode and allocator whose lifetime is bound to a scope and which frees in bulk. |
| atomic type | 原子类型 | Concurrency primitive type with explicit memory ordering (seq_cst, acquire-release, relaxed). |
| backend | 后端 | Component that lowers IR to target code and performs instruction selection, register allocation, and target-format emission. |
| build extension | 构建扩展 | Controlled, sandboxed build plugin; runs in a non-VM sandbox, receives only explicitly granted capabilities, and is audited. |
| build profile | 优化档位 | `debug`, `release`, `aggressive`; default `release`; profile and optimization options enter the lockfile and build provenance. |
| build provenance | 构建来源证明 | Verifiable record of sources, toolchain, options, sandbox policy, granted capabilities, unsafe statistics, and artifact hashes. |
| interpreter / bytecode | 解释器 / 字节码 | M3's self-built IR interpreter and internal encoding, used only as a development-time semantic smoke and test tool; never part of the delivered runtime, never a VM, and not the delivered execution mode for scripts or REPLs. |
| no virtual machine | 禁止虚拟机 | li provides no VM runtime, ships no bytecode, and uses no VM as sandbox or acceptance environment; every program is compiled directly to a native binary by the self-built backend. |
| capability | 能力 | Explicit unit of authorization for a resource: files, network, processes, environment variables, system calls, compile-time IO, etc. |
| capability-based permissions | 能力式权限 | Permission model that denies by default and grants item by item; see [permissions specification](../permissions/README.md). |
| coherence rules | 一致性规则 | Strict rules preventing conflicting trait implementations; no interface inheritance—composition plus bounds instead. |
| cold compile | 冷编译 | Full compile from sources to artifacts after clearing project build caches; the precompiled standard library shipped with the toolchain is not part of project caches. |
| constraint solving | 约束求解 | Solving trait and generic bounds; results enter the query cache. |
| content addressing | 内容寻址 | Addressing and verifying cache entries, packages, and artifacts by content hash. |
| cross-compilation | 交叉编译 | Producing executables or libraries for another target platform from one host platform; any single platform must cross-compile every Tier target. |
| data race | 数据竞争 | Unsynchronized concurrent access to the same memory location where at least one access is a write; statically forbidden in the safe region. |
| declarative build description | 声明式构建描述 | Standard build description exported from `li.toml`; callable by external build systems and able to call external tools for cross-language dependencies. |
| declarative macro | 宏（声明式） | First-class core-language macro facility operating on syntax rules. |
| deliverable | 交付物 | Verifiable output required by a milestone's exit gate. |
| diagnostic template | 诊断模板 | Diagnostic text template generated from one source for Chinese and English, with a stable error code and structured data. |
| doc comment | 文档注释 | Structured documentation comment; Chinese and English are generated from one source and examples are extracted and verified by the test framework. |
| domain | 领域 | Application or system domain; li covers 20 versioned top-level categories and their subcategories. |
| dual authoritative | 双权威 | Chinese and English documentation are both formally authoritative, generated from one source; a missing language is a defect. |
| dynamic dispatch | 动态分发 | Selecting an implementation at runtime through explicitly annotated trait objects; never implicitly boxed. |
| dynamic linking | 动态链接 | Linking that resolves external symbols at load time; li defaults to static self-contained binaries, dynamic linking must be explicitly enabled. |
| edition | 版本世代 | Channel isolating breaking syntax/semantic changes; released as needed with at least one edition of deprecation warnings in advance. |
| endianness | 端序 | Byte order of multi-byte values; part of the target configuration. |
| entry | 入口 | Target-specific program entries: `main`, `bare`, `task`, `script` (marked with `@entry(kind)`), with unified semantics. |
| error code | 错误码 | Version-stable diagnostic identifier; format and registry in [diagnostics specification](../diagnostics/README.md) and [error code registry](../diagnostics/codes.en.md). |
| executor | 执行器 | Scheduling component of the `async` runtime; optional part of the standard library, replaceable, not linked into programs without async. |
| explicit allocator parameter | 显式分配器参数 | Mechanism by which collection and container APIs explicitly accept an allocator parameter. |
| explicit layout | 显式布局 | Field order, alignment, packing, and discriminant layout mandated via `repr(C)` or `repr(li-stable)`. |
| external interface description | 外部接口描述 | Explicit contract for FFI, assembly, and dynamic-linking boundaries: stable ASCII symbol names, ABI version, and layout description. |
| external temporary files | 外存临时文件 | Intermediate data spilled to disk by the streaming front end and chunked IR under memory pressure. |
| formal gate | 正式门禁 | Acceptance item executed directly on the 4-core/8GB benchmark host that decides whether a milestone passes. |
| full bilingualism | 全量双语 | Chinese and English spellings, APIs, errors, documentation, and tool outputs are fully equivalent; mixing is legal; one shared AST/IR. |
| full-domain coverage matrix | 全领域覆盖矩阵 | Matrix listing every top-level category, subcategory, and verification method; its smoke acceptance runs at every milestone exit. |
| fuzz target | 模糊测试目标 | Test entry receiving arbitrary input to find crashes or diagnostic defects; untrusted code, run in a non-VM sandbox. |
| geometric mean | 几何平均 | Performance aggregation; runtime speed is judged by the geometric mean under same machine, same input, same threads, same optimization level. |
| grapheme cluster | 字素簇 | User-perceived character unit; accessed through explicit APIs, never conflated with byte indexing. |
| benchmark host | 基准机 | Host with 4 cores / 8GB used for formal M5 and M10 performance, compile-speed, and memory acceptance; configuration and measurement rules are in [benchmarks](../benchmarks/README.md). |
| homoglyph / confusable | 同形异义 | Distinct code point sequences that look the same or similar after NFC; triggers a lint warning, not a hard error. |
| host platform | 宿主平台 | Platform running the compiler, as opposed to the target platform. |
| incremental compile | 增量编译 | Reusing previous query results and recomputing only affected parts; the target threshold and measurement method are defined in the [benchmarks specification](../benchmarks/README.md). |
| pluggable index | 可插拔索引 | Replaceable package index implementation; a package name is only meaningful within an index namespace. |
| interior mutability | 内部可变性 | Mutating data behind a shared reference through explicit, auditable safe abstractions. |
| layout description | 布局描述 | Machine-readable description of type sizes, alignment, field offsets, and endianness; enters the external interface description, lockfile, and build provenance. |
| lifetime | 生命周期 | Static region in which a reference is valid; verified by the borrow checker, with elision rules that are safety-equivalent. |
| lifetime elision | 生命周期省略 | Compiler completion of lifetime parameters per explicit rules without weakening borrow checking. |
| manifest | 清单 | `li.toml`: declarative package metadata, dependencies, build profiles, targets, features, permissions, and exported interfaces; no arbitrary embedded build scripts. |
| MAJOR.MINOR.PATCH | 主版本 / 次版本 / 补丁 | Semantic version numbers; M0–M9 map to 0.1.0–0.10.0, M10 releases 1.0.0. |
| medium dependency tree | 中等依赖树 | Dependency shape of the 1M-line / 500–1000-package benchmark; depth and branching frozen in the M0 benchmark list. |
| minimal runtime | 最小运行时 | Smallest self-built runtime support for native binary startup and basic services; no GC, no implicit constructors. |
| minimum device line | 最低设备线 | 1 core / 512MB device; proves no OOM, graceful degradation, and recoverable allocation failure; verification method is in [benchmarks](../benchmarks/README.md). |
| module | 模块 | Namespace unit formed automatically from directories by default; an explicit module graph is optional. |
| module initialization | 模块初始化 | Explicitly declared initialization that runs in dependency-graph order, is auditable, and propagates failure; no implicit global constructors. |
| monomorphization | 单态化 | Generic implementation generating specialized code per concrete type argument; li's default. |
| namespace | 命名空间 | Scope qualification for package names and symbols; package names are meaningful only within an index namespace. |
| non-default memory mode | 非默认内存模式 | The four explicit optional modes GC, RC, arena, manual; disabled by default, annotated per type/region, with explicit conversions across mode boundaries. |
| official library | 官方库 | Library written in li and maintained with the project under `libs/<top-level category>/<subcategory>/<package>/`. |
| orphan rule | 孤儿规则 | Coherence rule: an implementation must live in the package defining the trait or the type. |
| package | 包 | Source and metadata unit declared by one `li.toml`; the smallest unit of dependency resolution and publishing. |
| panic | 终止 | Controlled failure when an unrecoverable invariant is violated; default `panic=abort` with a zero-unwinding runtime. |
| partial evaluation | 部分求值 | Evaluating known inputs at compile time and specializing the program; bounded by step and memory limits. |
| peak memory cap | 峰值内存上限 | Configurable memory cap of the compiler process; exceeding it switches to low-memory mode instead of OOM. |
| platform abstraction layer | 平台抽象层 | Unified `std` abstraction over OS, threads, time, files, network, etc.; the syscall abstraction layer sits beneath it. |
| plugin | 插件 | Extension loaded dynamically over a stable ABI; runs in a non-VM sandbox under capability permissions. |
| precompiled standard library | 预编译标准库 | Standard library artifacts shipped with the toolchain; not cleared with project build caches. |
| procedural macro | 过程宏 | Explicit optional layer, disabled by default; sandboxed, executed in a non-VM sandbox, auditable, outside the core compile path. |
| prohibited item / MUST NOT | 禁止项 | Behavior absolutely not allowed by a specification. |
| query cache key | 查询缓存键 | Key under which a query-based compiler caches a query result: source, options, target configuration, cross-package inlining settings, and all other inputs. |
| query-based incremental compilation | 查询式增量编译 | Compilation organized as cached "query → result" units; the front end, back end, LSP, formatter, and lint share one engine. |
| recoverable allocation failure | 分配失败可恢复 | Allocation failure returns an error and allows diagnosis or degradation rather than aborting (explicit fallible API path). |
| registry / repository | 仓库（包仓库） | Package distribution facility composed of index and content storage; li has no central registry by default. |
| remote caching / remote execution | 远程缓存 / 远程执行 | Pluggable extensions, disabled by default, not blocking M9. |
| `repr(C)` | `repr(C)` | Explicit layout annotation compatible with the C ABI. |
| `repr(li-stable)` | `repr(li-stable)` | li-defined cross-version stable layout annotation for FFI, assembly, and stable ABI boundaries. |
| runtime | 运行时 | Support code needed to run a program; the core language has zero runtime, standard library runtime is optional per target and feature. |
| runtime CPU feature multiversioning | 运行时 CPU 特性多版本调度 | Dispatching standard library and hot code by CPU features at runtime; disableable, disabled by default on bare metal/real-time. |
| runtime type information | 运行时类型信息 | Static type information (RTTI) not generated by default; explicitly annotated, generated on demand, trimmable, and audited. |
| safe region / safe subset | 安全区 | Default language subset guaranteed free of UB by ownership, borrow, type, and Send/Sync checking. |
| self-built | 自研 | Implemented from scratch by this project without existing implementation code or third-party runtimes. |
| self-contained | 自包含 | Default statically linked single-file native binary with no external dynamic libraries (system calls excepted). |
| self-hosting | 自举 | State where li implements the li compiler; not a default goal, decided by the project owner when the time comes. |
| semantic smoke | 语义冒烟 | Minimal semantic verification run over every entry of the full-domain coverage matrix at each milestone exit. |
| source ID | 源 ID | Stable identifier of a package source used to disambiguate same-named packages across indexes; local path and Git sources must have one too. |
| standard library layers | 标准库分层 | `core` (no OS, no allocation), `alloc` (allocators), `std` (platform abstraction, basic services, optional async runtime); POSIX/C compatibility layer is separate. |
| standalone assembly | 独立汇编 | Separate assembly source file parsed by the self-built assembler and linked in. |
| strict IEEE 754 mode | 浮点严格模式 | Default floating-point semantics disallowing result-changing algebraic rewrites; fast-math must be explicitly annotated. |
| string | 字符串 | The single standard text type: UTF-8, byte-indexed by default with bounds checks; characters, graphemes, and normalization via explicit APIs. |
| structured diagnostic data | 结构化诊断数据 | Machine-readable diagnostic payload: stable error code, location, related code, fix suggestion, documentation link. |
| subcategory | 子分类 | Second-level category under a top-level category; first list frozen before M8. |
| syscall abstraction layer | 系统调用抽象层 | Self-built unified system call interface with zero-cost inlining; the POSIX/C compatibility layer builds on it and never depends on system libc in reverse. |
| target triple | 目标三元组 | Target identifier of the form `<arch>-<vendor>-<os>-<abi>` (environment variants allowed); the index key of the tier matrix. |
| top-level category | 总分类 | One of the 20 versioned categories under `libs/`. |
| unified AST/IR | 统一 AST/IR | One abstract syntax tree and intermediate representation shared by both Chinese and English spellings and all front ends. |
| unsafe | unsafe | Explicitly annotated block or function: relaxes only the relevant checks, never disables ownership semantics, must be auditable and countable. |
| untrusted code | 不受信任代码 | Code without explicit trust: procedural macros, build extensions, package hooks, scripts, programs under test, plugins, and fuzz targets; always executed in a non-VM capability sandbox. |
| unwinding | 展开 | Mechanism by which panic/exception propagates up the call stack running destructors; off by default, explicit enabling enters build profile and lockfile. |
| versioned stable name mangling | 版本化稳定符号修饰 | Specified internal symbol naming rule that is cross-platform stable and independent of host platform conventions. |
| zero-cost | 零开销 | Abstraction introduces no runtime overhead, or is fully eliminated when unused. |

## 4. Change Process

1. Identify the affected term rows and every document that cites them.
2. Decide whether the change touches a hard constraint of an original decision (`AGENTS.md` R8). If it does, stop, record it as a pending-confirmation item, and wait for the project owner's decision before editing.
3. Otherwise edit both editions in the same commit, preserving row order, three-column layout, and paired correspondence.
4. Run the acceptance cases in §8; any failure blocks merge.

- **REQ-GLOSSARY-09**: A change to a term name or definition **MUST** update the English and Chinese editions in the same commit and **MUST** preserve row order and paired correspondence.
- **REQ-GLOSSARY-10**: A change that conflicts with a hard constraint of an original decision **MUST NOT** be applied unilaterally; it **MUST** be recorded as a pending-confirmation item under `AGENTS.md` R8 until decided.
- **REQ-GLOSSARY-11**: A violation of §3 or §4 **MUST** fail the documentation gate and block merge.

## 5. Error Codes and Failure Behavior

- This module defines no `LI-*` diagnostic code and no runtime failure condition.
- Structural violations (wrong column count, row-count or row-order mismatch, unpaired term, dead relative link, forbidden wording, unpaired clause ID) are reported by the repository documentation checks and cause a non-zero exit status.
- Diagnostic-code semantics, registration, and exit-code conventions remain owned by the diagnostics module (§2.2).

## 6. Quantitative Checks and Measurement

This module defines no performance, latency, or throughput metric. The checks below are exact count comparisons over the complete glossary pair: the sample is the full text of both files, the measurement does not depend on hardware, and no statistical resampling applies. Therefore percentiles (P50/P95/P99), confidence intervals, and fallback thresholds are not applicable. Reproduction commands are in §8. If a future definition cites a numeric threshold, REQ-GLOSSARY-08 requires deferring that number to the benchmarks module.

| Check | Pass criterion | Measurement | Sample | Hardware |
|---|---|---|---|---|
| Term rows | 104 rows per edition; each paired row has the same two term names | AC-GLOSSARY-01 prints `rows=104/104` | Complete §3.2 table in both files | Hardware-independent |
| Clause IDs | 11 distinct REQ-GLOSSARY IDs per edition with identical sets | AC-GLOSSARY-01 prints `ids=11/11` | Both complete files | Hardware-independent |
| Forbidden wording | 0 matches for the reserved Chinese and English wording list | AC-GLOSSARY-02 test item (repository wording gate) | Both complete files | Hardware-independent |
| Links and metadata | 0 dead relative links; paired front-matter fields equal; heading depth sequences equal | AC-GLOSSARY-03 and AC-GLOSSARY-04 test items | Both complete files | Hardware-independent |

## 7. Compatibility and Versioning

- `document_id` `LI-SPEC-GLOSSARY-001` is stable across edits and identifies this document independently of its file path or language edition; paired front-matter fields other than `title` and `language` **MUST** stay equal.
- The English term is the stable lookup key used by other specifications when citing a term. Renaming or removing a term follows §4 and includes updating every citing document in the same change.
- Numeric values referenced by a term are owned and versioned by the citing module; this table does not hold an independent copy that could drift out of date.
- The normative status, milestone, and specification version of this edition are recorded in its front matter; historical editions are superseded rather than silently rewritten.

## 8. Acceptance Cases

| Case | Type | Test | Pass criterion |
|---|---|---|---|
| AC-GLOSSARY-01 | Executable command | Run the parity script below | Prints `rows=104/104 ids=11/11 ok=True` and exits 0 |
| AC-GLOSSARY-02 | Explicit test item | Scan both files with the repository reserved-wording gate | 0 matches |
| AC-GLOSSARY-03 | Explicit test item | Compare paired front-matter fields other than `title`/`language`, and compare heading depth sequences of both files | 0 mismatches, 13 headings per file with equal depths |
| AC-GLOSSARY-04 | Explicit test item | Resolve every relative Markdown link in both files against the repository tree | 0 dead links |

```sh
python3 - <<'PY'
import re, sys
en = open('docs/glossary/README.md', encoding='utf-8').read()
zh = open('docs/glossary/README.zh-CN.md', encoding='utf-8').read()
def table(text, header):
    lines = text.splitlines()
    i = lines.index(header)
    rows = []
    for line in lines[i + 2:]:
        if not line.startswith('|'):
            break
        rows.append([c.strip() for c in line.strip('|').split('|')])
    return rows
en_rows = table(en, '| English | 中文 | Definition |')
zh_rows = table(zh, '| 中文 | English | 定义 |')
ids_en = sorted(set(re.findall(r'REQ-GLOSSARY-\d+', en)))
ids_zh = sorted(set(re.findall(r'REQ-GLOSSARY-\d+', zh)))
ok = (len(en_rows) == len(zh_rows) == 104
      and all(len(r) == 3 for r in en_rows + zh_rows)
      and all(a[0] == b[1] and a[1] == b[0] for a, b in zip(en_rows, zh_rows))
      and ids_en == ids_zh and len(ids_en) == 11)
print(f'rows={len(en_rows)}/{len(zh_rows)} ids={len(ids_en)}/{len(ids_zh)} ok={ok}')
sys.exit(0 if ok else 1)
PY
```

