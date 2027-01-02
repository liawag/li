---
title: Glossary
document_id: LI-SPEC-GLOSSARY-001
status: frozen
milestone: M0
spec_version: 0.1.0
normative: true
language: en
---

# Glossary / 术语表

[简体中文](../../zh-CN/glossary/README.md) | English

> Non-normative abstract: This document is the terminology baseline of the li specification system. It lists the Chinese and English names and definitions of core concepts for uniform reference by all specifications, implementations, tests, and documentation.

## 1. Scope and Normative Force

- This table is the authoritative definition of terms used across the li specification system. Where any specification or document uses these terms, this table governs. The Chinese edition mirrors every row in the same order; rows are ordered alphabetically by the English term.
- The normative status, milestone, and version of this document are given by the front matter; interpretation of its normative requirements follows the RFC 2119 wording conventions of `AGENTS.md` R9.
- This table defines terms only and does not by itself specify language grammar, runtime behavior, diagnostic codes, or milestone gates; those constraints are given by the specifications that cite these terms.

## 2. Reading Guide and Entry Conventions

- Rows are ordered alphabetically by English term; each row gives the English term, the Chinese term, and the definition. The Chinese and English editions correspond one-to-one in row order and entries.
- Monospace text (such as `repr(C)` and `repr(li-stable)`) denotes literal syntax, attribute names, or API names and is not translated.
- On first use in specifications and documents, a term from this table is given together with its name in the other language (`AGENTS.md` §4); later occurrences in the same document may use one language only.
- Specification names, paths, and error codes appearing in definitions use the authoritative spelling of the cited specification.

### 2.1 Normative Language

This table and the specifications citing it use RFC 2119 wording: **MUST** (必须) denotes an absolute requirement, **MUST NOT** (不得) an absolute prohibition, **SHOULD** (应该) a recommendation that may be deviated from only with a recorded reason, and **MAY** (可以) an option. The term "prohibited item / MUST NOT" (禁止项) refers to absolute prohibitions under this convention.

## 3. Normative Term Table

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
| capability-based permissions | 能力式权限 | Permission model that denies by default and grants item by item; see `spec/permissions/`. |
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
| error code | 错误码 | Version-stable diagnostic identifier; format in `spec/diagnostics/`. |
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
| benchmark host | 基准机 | Host with 4 cores / 8GB used for formal M5 and M10 performance, compile-speed, and memory acceptance. |
| homoglyph / confusable | 同形异义 | Distinct code point sequences that look the same or similar after NFC; triggers a lint warning, not a hard error. |
| host platform | 宿主平台 | Platform running the compiler, as opposed to the target platform. |
| incremental compile | 增量编译 | Reusing previous query results and recomputing only affected parts; target <100ms (4-core/8GB benchmark host). |
| pluggable index | 可插拔索引 | Replaceable package index implementation; a package name is only meaningful within an index namespace. |
| interior mutability | 内部可变性 | Mutating data behind a shared reference through explicit, auditable safe abstractions. |
| layout description | 布局描述 | Machine-readable description of type sizes, alignment, field offsets, and endianness; enters the external interface description, lockfile, and build provenance. |
| lifetime | 生命周期 | Static region in which a reference is valid; verified by the borrow checker, with elision rules that are safety-equivalent. |
| lifetime elision | 生命周期省略 | Compiler completion of lifetime parameters per explicit rules without weakening borrow checking. |
| manifest | 清单 | `li.toml`: declarative package metadata, dependencies, build profiles, targets, features, permissions, and exported interfaces; no arbitrary embedded build scripts. |
| MAJOR.MINOR.PATCH | 主版本 / 次版本 / 补丁 | Semantic version numbers; M0–M9 map to 0.1.0–0.10.0, M10 releases 1.0.0. |
| medium dependency tree | 中等依赖树 | Dependency shape of the 1M-line / 500–1000-package benchmark; depth and branching frozen in the M0 benchmark list. |
| minimal runtime | 最小运行时 | Smallest self-built runtime support for native binary startup and basic services; no GC, no implicit constructors. |
| minimum device line | 最低设备线 | 1 core / 512MB device; proves no OOM, graceful degradation, and recoverable allocation failure. |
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
| runtime type information | 运行时类型信息 | Not generated by default; explicitly annotated, generated on demand, trimmable, and audited. |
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

## 4. Change Control and Verification

- When a term definition in this table is modified, the Chinese and English editions **MUST** be modified together in the same commit, keeping entries and row order one-to-one (`AGENTS.md` R2).
- A term definition that touches a hard constraint of the original decision **MUST NOT** be changed unilaterally; conflicts are recorded as pending confirmation under `AGENTS.md` R8.
- Verification notes (non-normative): consistency checks for this document cover field-by-field equality of front matter except title and language, equal entry count and order between Chinese and English, error codes and paths in definitions pointing to registered documents, all Markdown links resolving, and absence of forbidden wording.

## 5. Related Specifications

| Specification | Relationship to this document |
|---|---|
| [Specification index](../README.md) | Reading order and precedence of specifications. |
| [Language specification overview](../language/README.md) | Concrete grammar and semantic constraints for language terms. |
| [Bilingual specification](../bilingual/README.md) | How terms are presented in bilingual documentation and diagnostics. |
| [Diagnostics specification](../diagnostics/README.md) and [error code registry](../diagnostics/codes.md) | Authoritative registration of error-code terms and stable identifiers. |
| [Permission model](../permissions/README.md) | Normative source for capability, capability-based permission, and sandbox terms. |
| [Acceptance gates](../gates/README.md) | Normative source for formal gates, deliverables, and milestone evidence requirements. |
