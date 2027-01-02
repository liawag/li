import Link from "next/link";
import { getSearchEntries } from "@/lib/docs";
import {
  PAGES,
  SITE,
  UI,
  groupLanding,
  routeFor,
  type Locale,
} from "@/lib/nav";
import { ArrowRightIcon } from "./Icons";
import CopyButton from "./CopyButton";
import SiteFooter from "./SiteFooter";
import SiteHeader from "./SiteHeader";

interface HomePageProps {
  locale: Locale;
}

const RUNTIME_BENCHMARKS = [
  { kernel: "int_loop_sum", li: "0.460", c: "0.538", rust: "0.616", cRatio: "1.169×", rustRatio: "1.338×" },
  { kernel: "fib_rec", li: "0.293", c: "0.343", rust: "0.483", cRatio: "1.172×", rustRatio: "1.649×" },
  { kernel: "arith_mix", li: "1.004", c: "1.116", rust: "1.275", cRatio: "1.111×", rustRatio: "1.270×" },
  { kernel: "branch_heavy", li: "0.554", c: "0.602", rust: "0.803", cRatio: "1.088×", rustRatio: "1.450×" },
];

const RECORD_BASE =
  "https://github.com/liawag/li/blob/main/benchmarks/results/2027-01-02-x86_64/";

const COPY = {
  en: {
    eyebrow: `Version ${SITE.version} · Native compiler toolchain`,
    title: "Everything is self-built.",
    lead: "li is a compiler and toolchain for a statically typed, bilingual language. One C11 codebase covers lexing, parsing, semantics, IR, optimization, native code generation, linking, runtime, packaging, and documentation.",
    primary: "Read the documentation",
    secondary: "View on GitHub",
    reposLabel: "Repositories",
    repoGithub: "GitHub",
    repoGitea: "Gitea mirror",
    repoCodeberg: "Codeberg mirror",
    numbersKicker: "Scale",
    numbersTitle: "A full toolchain, not a prototype wrapper.",
    numbersLead:
      "The repository ships the compiler, linker, runtime, tools, package manager, library tree, tests, and paired documentation as one auditable system.",
    numbers: [
      { value: "34,681", label: "lines of C11 in src/ and include/" },
      { value: "0", label: "virtual machines in the delivered path" },
      { value: "5", label: "native backends: x86_64, aarch64, riscv64, armv7, thumbv7em" },
      { value: "4", label: "output formats: ELF64, ELF32, PE32+, Mach-O" },
      { value: "134", label: "official library packages" },
      { value: "20", label: "top-level library domain categories" },
      { value: "134", label: "registered stable error codes" },
      { value: "25", label: "CTest suites in the release build" },
    ],
    installLabel: "Install the latest release",
    stats: [
      { value: "0", label: "virtual machines" },
      { value: "5", label: "native backends" },
      { value: "1", label: "C11 codebase" },
      { value: "2", label: "languages, paired" },
    ],
    featuresKicker: "Architecture",
    featuresTitle: "One system from source text to native binary.",
    featuresLead:
      "The pipeline is not a wrapper around an existing toolchain. Every stage is implemented in this repository and tested together.",
    features: [
      {
        index: "01",
        title: "Self-built front end",
        body: "Lexer, parser, semantic analysis, and borrow checking for a statically typed language with English and Chinese keywords.",
      },
      {
        index: "02",
        title: "IR and optimizer",
        body: "A typed IR with constant propagation, inlining, dead-code elimination, CFG construction, and register allocation.",
      },
      {
        index: "03",
        title: "Native backends",
        body: "Direct code generation for x86_64, aarch64, riscv64, armv7, and thumbv7em without a VM or an external assembler.",
      },
      {
        index: "04",
        title: "Object format and linker",
        body: "The LIOBJ1 object format and a static linker producing ELF64, ELF32, PE32+, and Mach-O outputs for declared targets.",
      },
      {
        index: "05",
        title: "Capability sandbox",
        body: "A non-VM sandbox with seccomp-BPF filtering on x86_64 Linux, explicit capability grants, timeouts, and audit output.",
      },
      {
        index: "06",
        title: "Packages and provenance",
        body: "Manifest and lockfile validation, Ed25519 signing, content-addressed installation, and repository audit statistics.",
      },
    ],
    pipelineKicker: "Pipeline",
    pipelineTitle: "From .li source to a native executable.",
    pipelineLead:
      "Each box is part of the repository. `li build` runs the whole path and writes the executable directly.",
    pipeline: [
      "Source",
      "Lexer",
      "Parser",
      "Semantic checks",
      "IR",
      "Optimizer",
      "Codegen",
      "LIOBJ1",
      "Linker",
      "Native binary",
    ],
    quickKicker: "Quick start",
    quickTitle: "Build your first binary in seconds.",
    quickLead:
      "Install a release or build from source, then compile a program that returns exit code 42.",
    quickSteps: [
      "Write a minimal entry function.",
      "Build a native executable with the self-built linker.",
      "Run it and inspect the exit status.",
    ],
    installLabelShort: "Install",
    sourceLabel: "From source",
    boundaryTitle: "Implementation boundary",
    boundaryBody:
      "The compiler implements a subset of the language specification: i32, bool, unit, f32/f64 (arithmetic, comparisons, parameters, and returns on x86_64 Linux), functions, let/if/while/return, modules, FFI declarations, and structs with scalar fields (local variables, literals, field reads/writes). Full arrays and strings and generics are specified but not yet implemented.",
    boundaryLink: "Read the implementation boundary",
    advantagesKicker: "Why li",
    advantagesTitle: "What li does differently from mainstream languages.",
    advantagesLead:
      "li is not yet a general-purpose replacement, but its design combines trade-offs that mainstream toolchains rarely offer together.",
    advantages: [
      {
        index: "01",
        title: "No external toolchain in the build path",
        body: "Front end, optimizer, five native backends, LIOBJ1 object format, linker, and runtime live in one C11 repository. Producing an executable does not call a system C compiler, assembler, linker, or VM.",
      },
      {
        index: "02",
        title: "Bilingual keywords, one AST",
        body: "English and Chinese keywords map to the same token IDs and produce equivalent ASTs, so mixed-language source compiles identically without a translation layer.",
      },
      {
        index: "03",
        title: "Fast compile feedback",
        body: "Measured on the benchmark host: 1M lines cold build P95 1.901 s at 472,180 KB peak RSS; 60k-line incremental rebuild P95 88.90 ms with 7,499/7,501 functions reused.",
      },
      {
        index: "04",
        title: "Safety checks in the default path",
        body: "Borrow checking plus bounds, overflow, and divide-by-zero checks are included in measured builds. unsafe is an explicit boundary, and a seccomp-BPF capability sandbox confines untrusted code on x86_64 Linux.",
      },
      {
        index: "05",
        title: "Runtime performance that is recorded",
        body: "On four supplementary microbenchmarks li reaches a 1.134× geometric-mean ratio vs C -O3 and 1.420× vs Rust --release. The ten-kernel benchmark suite v1 gate is not evaluated yet.",
      },
      {
        index: "06",
        title: "Supply chain built into the tool",
        body: "Manifest and lockfile validation, Ed25519 signing, content-addressed package installation, audit statistics, and 134 official bilingual library packages ship with the toolchain.",
      },
      {
        index: "07",
        title: "20 domain categories, 134 official packages",
        body: "The library tree spans 20 top-level domains from system and concurrency to AI, security, and FFI, with 134 official packages under libs/ carrying bilingual docs and manifest metadata.",
      },
      {
        index: "08",
        title: "Six tools, one distribution",
        body: "li, li-fmt, li-lint, li-doc, li-lsp, and li-dap ship together with package management, lockfiles, and the capability sandbox instead of being assembled from separate projects.",
      },
      {
        index: "09",
        title: "Engineering that can be audited",
        body: "68 Markdown documents in 34 English/Chinese pairs, 134 registered error codes, 25 CTest suites, and reproducible release archives for 20 targets keep every claim checkable.",
      },
    ],
    comparisonTitle: "li compared with C, Rust, and Go",
    comparisonLead:
      "Capability comparison based on this repository's documented implementation. Performance cells cite only results measured on the benchmark host.",
    comparisonHead: ["Dimension", "li", "C / Rust / Go"],
    comparisonRows: [
      [
        "Toolchain",
        "Own front end, optimizer, five native backends, LIOBJ1 object format, linker, and runtime in one C11 tree; no system C compiler, assembler, or linker in the build path.",
        "C relies on cc/as/ld; Rust relies on LLVM; Go ships its own backend but carries a runtime and GC.",
      ],
      [
        "Source language",
        "English and Chinese keywords map to the same token IDs and AST; mixed-language source compiles identically.",
        "C, Rust, and Go use English-only keywords.",
      ],
      [
        "Default safety",
        "Borrow checking plus bounds, overflow, and divide-by-zero checks in the measured build; unsafe is explicit.",
        "C has no default checks; Rust and Go add checks but use different ownership and runtime models.",
      ],
      [
        "Sandbox and supply chain",
        "Capability sandbox (seccomp-BPF on x86_64 Linux), manifest/lockfile validation, Ed25519 signing, content-addressed packages, and audit output are built in.",
        "Usually assembled from external tools and platform services.",
      ],
      [
        "Compile speed",
        "Measured: 1M-line cold build P95 1.901 s (472 MB peak RSS); 60k-line incremental rebuild P95 88.90 ms.",
        "Not compared on the same benchmark host in this repository.",
      ],
      [
        "Runtime performance",
        "Measured on four supplementary microbenchmarks: 1.134× geometric mean vs C -O3 and 1.420× vs Rust --release.",
        "Benchmark suite v1 (10 kernels) is not implemented, so the formal comparison remains unevaluated.",
      ],
      [
        "Language and ecosystem scope",
        "Language subset: f32/f64 arithmetic and scalar-field structs work on x86_64 Linux; full arrays/strings and generics are specified but not implemented; 134 official library packages.",
        "Mature, complete languages with large ecosystems.",
      ],
      [
        "Native targets and formats",
        "Five native backends (x86_64, aarch64, riscv64, armv7, thumbv7em) and LIOBJ1 linking to ELF64, ELF32, PE32+, and Mach-O; releases publish 20 target archives.",
        "Usually depend on LLVM/GCC and platform linkers; cross builds need external sysroots.",
      ],
      [
        "Tooling in the box",
        "li-fmt, li-lint, li-doc, li-lsp, li-dap, package manager, sandbox, and runtime are delivered together.",
        "Usually separate packages and third-party tools.",
      ],
      [
        "Diagnostics and documentation",
        "134 registered stable error codes; 68 Markdown files in 34 English/Chinese pairs; the documentation site renders the same sources.",
        "Varies by project; often English-only and separately maintained.",
      ],
      [
        "License",
        "Apache-2.0 for the compiler, toolchain, and all 134 official libraries.",
        "Mixed or dual licenses across toolchains and ecosystems.",
      ],
    ],
    benchmarksKicker: "Measured data",
    benchmarksTitle: "Real numbers from the 2027-01-02 benchmark record.",
    benchmarksLead:
      "All figures come from archived raw data under benchmarks/results/2027-01-02-x86_64/ on a 4-CPU-affinity, ~8.2 GiB x86_64 host (AMD EPYC 9K65). Ratios are reference P50 divided by li P50; above 1.00 means li is faster.",
    runtimeTableTitle: "Runtime microbenchmarks (P50, 30 samples)",
    runtimeHead: ["Kernel", "li (ms)", "C -O3 (ms)", "Rust (ms)", "C / li", "Rust / li"],
    runtimeSummary:
      "Geometric mean over 4 kernels: 1.134× vs C -O3, 1.420× vs Rust --release (minimum single-case ratios 1.088× and 1.270×).",
    compileTableTitle: "Compile speed and memory",
    compileCards: [
      {
        label: "1M-line cold build",
        value: "1.901 s",
        detail: "P95, P50 1.834 s; peak RSS 472,180 KB; 5 samples",
      },
      {
        label: "1M-line check",
        value: "1.036 s",
        detail: "P95, P50 0.875 s; peak RSS 417,860 KB; 5 samples",
      },
      {
        label: "60k-line incremental",
        value: "88.90 ms",
        detail: "P95, P50 86.91 ms; 7,499/7,501 functions reused; 20 samples",
      },
    ],
    scoreCards: [
      { value: "1.134×", label: "geometric mean vs C -O3", detail: "4 supplementary microbenchmarks, P50, 30 samples" },
      { value: "1.420×", label: "geometric mean vs Rust --release", detail: "minimum single-case ratio 1.270×" },
      { value: "1.901 s", label: "1M-line cold build P95", detail: "P50 1.834 s; peak RSS 472,180 KB" },
      { value: "88.90 ms", label: "60k-line incremental rebuild P95", detail: "P50 86.91 ms; 7,499/7,501 functions reused" },
    ],
    benchmarkCaveat:
      "Scope note: these four kernels are supplementary microbenchmarks (0.3–1.3 ms per run, so process startup is a visible share) and are not part of benchmark suite v1. None of the ten suite v1 kernels is implemented, and the formal runtime gate remains unevaluated.",
    benchmarkLink: "Read the benchmark specification",
    benchmarkRecordLink: "Open the archived measurement record",
    docsKicker: "Documentation",
    docsTitle: "Everything, in English and Chinese.",
    docsLead:
      "The specification, architecture notes, development guides, and benchmark methods are maintained as paired documents and rendered here from the same sources.",
    docsCards: [
      {
        group: "guide" as const,
        title: "Getting started",
        body: "Understand the pipeline, the repository layout, and the current implementation scope.",
      },
      {
        group: "development" as const,
        title: "Development",
        body: "Build, test, debug, release, and verify changes against the quality gates.",
      },
      {
        group: "reference" as const,
        title: "Reference",
        body: "The language specification, library layer, manifest format, diagnostics, and target matrix.",
      },
    ],
    docsLink: "Browse the documentation",
  },
  zh: {
    eyebrow: `版本 ${SITE.version} · 原生编译器与工具链`,
    title: "全链路自研。",
    lead: "li 是面向静态类型双语编程语言的编译器与工具链。同一套 C11 代码覆盖词法、语法、语义、IR、优化、原生代码生成、链接、运行时、包管理与文档。",
    primary: "阅读文档",
    secondary: "在 GitHub 查看",
    reposLabel: "仓库",
    repoGithub: "GitHub",
    repoGitea: "Gitea 镜像",
    repoCodeberg: "Codeberg 镜像",
    numbersKicker: "规模",
    numbersTitle: "完整工具链，而不是原型包装。",
    numbersLead:
      "仓库把编译器、链接器、运行时、工具、包管理、官方库树、测试与成对文档作为一套可审计的系统交付。",
    numbers: [
      { value: "34,681", label: "src/ 与 include/ 的 C11 代码行数" },
      { value: "0", label: "交付路径中的虚拟机" },
      { value: "5", label: "原生后端：x86_64、aarch64、riscv64、armv7、thumbv7em" },
      { value: "4", label: "输出格式：ELF64、ELF32、PE32+、Mach-O" },
      { value: "134", label: "官方库包" },
      { value: "20", label: "官方库一级领域分类" },
      { value: "134", label: "已登记的稳定错误码" },
      { value: "25", label: "发布构建中的 CTest 套件" },
    ],
    installLabel: "安装最新发布版本",
    stats: [
      { value: "0", label: "虚拟机" },
      { value: "5", label: "原生后端" },
      { value: "1", label: "C11 代码库" },
      { value: "2", label: "语言成对维护" },
    ],
    featuresKicker: "架构",
    featuresTitle: "从源码文本到原生二进制，只有一套系统。",
    featuresLead:
      "整条管线不是对现有工具链的封装。每个阶段都在本仓库内实现，并作为整体接受测试。",
    features: [
      {
        index: "01",
        title: "自研前端",
        body: "面向支持中英文关键字的静态类型语言，提供词法、语法、语义分析与借用检查。",
      },
      {
        index: "02",
        title: "IR 与优化器",
        body: "带类型的 IR，支持常量传播、内联、死代码消除、控制流图构建与寄存器分配。",
      },
      {
        index: "03",
        title: "原生后端",
        body: "直接为 x86_64、aarch64、riscv64、armv7 与 thumbv7em 生成代码，不使用虚拟机或外部汇编器。",
      },
      {
        index: "04",
        title: "目标格式与链接器",
        body: "LIOBJ1 目标格式与静态链接器，为已声明目标生成 ELF64、ELF32、PE32+ 与 Mach-O 产物。",
      },
      {
        index: "05",
        title: "能力沙箱",
        body: "非虚拟机沙箱，在 x86_64 Linux 上使用 seccomp-BPF 过滤，支持显式能力授予、超时与审计输出。",
      },
      {
        index: "06",
        title: "包管理与来源证明",
        body: "清单与锁文件校验、Ed25519 签名、内容寻址安装与仓库审计统计。",
      },
    ],
    pipelineKicker: "编译管线",
    pipelineTitle: "从 .li 源码到原生可执行文件。",
    pipelineLead:
      "下图每个环节都属于本仓库。`li build` 运行完整路径并直接写出可执行文件。",
    pipeline: [
      "源码",
      "词法",
      "语法",
      "语义检查",
      "IR",
      "优化",
      "代码生成",
      "LIOBJ1",
      "链接",
      "原生二进制",
    ],
    quickKicker: "快速开始",
    quickTitle: "几秒钟构建第一个二进制。",
    quickLead:
      "安装发布版本或从源码构建，然后编译一个返回退出码 42 的程序。",
    quickSteps: [
      "编写最小的入口函数。",
      "使用自研链接器构建原生可执行文件。",
      "运行程序并查看退出码。",
    ],
    installLabelShort: "安装",
    sourceLabel: "从源码构建",
    boundaryTitle: "实现边界",
    boundaryBody:
      "编译器实现了语言规范的一个子集：i32、bool、unit、f32/f64（在 x86_64 Linux 上支持算术、比较、参数与返回值）、函数、let/if/while/return、模块、FFI 声明，以及带标量字段的结构体（局部变量、字面量、字段读写）。完整数组与字符串以及泛型已在规范中定义，但尚未实现。",
    boundaryLink: "阅读实现边界",
    advantagesKicker: "为什么是 li",
    advantagesTitle: "li 与主流语言的不同之处。",
    advantagesLead:
      "li 还不是通用语言的替代品，但它的设计把主流工具链很少同时具备的取舍组合在一起。",
    advantages: [
      {
        index: "01",
        title: "构建路径不依赖外部工具链",
        body: "前端、优化器、五个原生后端、LIOBJ1 目标格式、链接器与运行时都在同一套 C11 仓库中实现。生成可执行文件不调用系统 C 编译器、汇编器、链接器或虚拟机。",
      },
      {
        index: "02",
        title: "双语关键字，同一份 AST",
        body: "中英文关键字映射到同一 token ID 并产生等价 AST，中英混写源码编译结果一致，不需要翻译层。",
      },
      {
        index: "03",
        title: "快速编译反馈",
        body: "基准机实测：100 万行冷编译 P95 1.901 秒、峰值 RSS 472,180 KB；6 万行增量重建 P95 88.90 毫秒，复用 7,499/7,501 个函数。",
      },
      {
        index: "04",
        title: "默认路径内置安全检查",
        body: "借用检查与边界、溢出、除零检查包含在实测构建中；unsafe 是显式边界，x86_64 Linux 上还有 seccomp-BPF 能力沙箱约束不受信任代码。",
      },
      {
        index: "05",
        title: "有据可查的运行时性能",
        body: "在 4 项补充微型基准上，li 相对 C -O3 的几何平均为 1.134×，相对 Rust --release 为 1.420×；10 项基准集第一版的正式运行门禁尚未判定。",
      },
      {
        index: "06",
        title: "工具链内置供应链能力",
        body: "清单与锁文件校验、Ed25519 签名、内容寻址包安装、审计统计以及 134 个带双语文档的官方库包随工具链提供。",
      },
      {
        index: "07",
        title: "20 个领域分类，134 个官方库包",
        body: "官方库树覆盖从系统、并发到 AI、安全与 FFI 的 20 个一级领域，libs/ 下 134 个官方包均带双语文档与清单元数据。",
      },
      {
        index: "08",
        title: "六个工具，一次交付",
        body: "li、li-fmt、li-lint、li-doc、li-lsp、li-dap 与包管理、锁文件、能力沙箱一起交付，而不是拼装多个独立项目。",
      },
      {
        index: "09",
        title: "可审计的工程体系",
        body: "68 份 Markdown 文档组成 34 对中英文文档、134 个已登记错误码、25 个 CTest 套件，以及 20 个目标的可复现发布归档，让每项声明都可核验。",
      },
    ],
    comparisonTitle: "li 与 C、Rust、Go 的对比",
    comparisonLead:
      "下表基于本仓库已记录的实现能力；性能一栏只引用基准机上的实测结果。",
    comparisonHead: ["维度", "li", "C / Rust / Go"],
    comparisonRows: [
      [
        "工具链",
        "前端、优化器、五个原生后端、LIOBJ1 目标格式、链接器与运行时都在同一套 C11 代码中；构建路径不依赖系统 C 编译器、汇编器或链接器。",
        "C 依赖 cc/as/ld；Rust 依赖 LLVM；Go 自带后端但带有运行时与 GC。",
      ],
      [
        "源语言",
        "中英文关键字映射到同一 token ID 与 AST，中英混写源码编译结果一致。",
        "C、Rust、Go 仅使用英文关键字。",
      ],
      [
        "默认安全",
        "实测构建包含借用检查以及边界、溢出、除零检查；unsafe 为显式边界。",
        "C 无默认检查；Rust 与 Go 提供检查，但所有权与运行时模型不同。",
      ],
      [
        "沙箱与供应链",
        "内置能力沙箱（x86_64 Linux 上使用 seccomp-BPF）、清单/锁文件校验、Ed25519 签名、内容寻址包与审计输出。",
        "通常需要组合外部工具与平台服务。",
      ],
      [
        "编译速度",
        "实测：100 万行冷编译 P95 1.901 秒（峰值 RSS 472 MB）；6 万行增量重建 P95 88.90 毫秒。",
        "本仓库未在同一基准机上与其他语言做对比测量。",
      ],
      [
        "运行时性能",
        "4 项补充微型基准实测：相对 C -O3 几何平均 1.134×，相对 Rust --release 为 1.420×。",
        "基准集第一版（10 项）尚未实现，正式对比门禁保持未判定。",
      ],
      [
        "语言与生态范围",
        "语言子集：f32/f64 算术与标量字段结构体已在 x86_64 Linux 实现；完整数组/字符串与泛型已在规范中定义但尚未实现；官方库包 134 个。",
        "成熟完整的语言与庞大生态。",
      ],
      [
        "原生目标与格式",
        "五个原生后端（x86_64、aarch64、riscv64、armv7、thumbv7em），LIOBJ1 链接输出 ELF64、ELF32、PE32+ 与 Mach-O；发布提供 20 个目标归档。",
        "通常依赖 LLVM/GCC 与平台链接器，交叉构建需要外部 sysroot。",
      ],
      [
        "开箱即用的工具",
        "li-fmt、li-lint、li-doc、li-lsp、li-dap、包管理、沙箱与运行时一起交付。",
        "通常由多个独立包与第三方工具拼装。",
      ],
      [
        "诊断与文档",
        "134 个已登记稳定错误码；68 份 Markdown 文档组成 34 对中英文文档；官网直接渲染同一份源文件。",
        "因项目而异，常见只有英文且单独维护。",
      ],
      [
        "许可证",
        "编译器、工具链与全部 134 个官方库统一为 Apache-2.0。",
        "工具链与生态常混用多种或双许可证。",
      ],
    ],
    benchmarksKicker: "实测数据",
    benchmarksTitle: "来自 2027-01-02 基准记录的真实数据。",
    benchmarksLead:
      "全部数据来自 benchmarks/results/2027-01-02-x86_64/ 的归档原始记录，测试机为 4 CPU 亲和、约 8.2 GiB 内存的 x86_64 主机（AMD EPYC 9K65）。比值 = 参考实现 P50 / li P50，大于 1.00 表示 li 更快。",
    runtimeTableTitle: "运行时微型基准（P50，30 次采样）",
    runtimeHead: ["基准", "li（毫秒）", "C -O3（毫秒）", "Rust（毫秒）", "C / li", "Rust / li"],
    runtimeSummary:
      "4 项基准几何平均：相对 C -O3 为 1.134×，相对 Rust --release 为 1.420×（单项最低比值分别为 1.088× 与 1.270×）。",
    compileTableTitle: "编译速度与内存",
    compileCards: [
      {
        label: "100 万行冷编译",
        value: "1.901 秒",
        detail: "P95，P50 1.834 秒；峰值 RSS 472,180 KB；5 次采样",
      },
      {
        label: "100 万行检查",
        value: "1.036 秒",
        detail: "P95，P50 0.875 秒；峰值 RSS 417,860 KB；5 次采样",
      },
      {
        label: "6 万行增量编译",
        value: "88.90 毫秒",
        detail: "P95，P50 86.91 毫秒；复用 7,499/7,501 个函数；20 次采样",
      },
    ],
    scoreCards: [
      { value: "1.134×", label: "相对 C -O3 几何平均", detail: "4 项补充微型基准，P50，30 次采样" },
      { value: "1.420×", label: "相对 Rust --release 几何平均", detail: "单项最低比值 1.270×" },
      { value: "1.901 秒", label: "100 万行冷编译 P95", detail: "P50 1.834 秒；峰值 RSS 472,180 KB" },
      { value: "88.90 毫秒", label: "6 万行增量重建 P95", detail: "P50 86.91 毫秒；复用 7,499/7,501 个函数" },
    ],
    benchmarkCaveat:
      "范围说明：这 4 项属于补充微型基准（单次运行 0.3–1.3 毫秒，进程启动占可见比例），不属于基准集第一版；第一版的 10 项基准均未实现，正式运行时门禁保持未判定。",
    benchmarkLink: "阅读基准规范",
    benchmarkRecordLink: "查看归档测量记录",
    docsKicker: "文档",
    docsTitle: "所有文档，中英文成对。",
    docsLead:
      "规范、架构说明、开发指南与基准方法均以成对文档维护，本网站从同一份源文件渲染两种语言。",
    docsCards: [
      {
        group: "guide" as const,
        title: "开始使用",
        body: "了解编译管线、仓库结构与当前实现范围。",
      },
      {
        group: "development" as const,
        title: "开发",
        body: "构建、测试、调试、发布，并按质量门禁验证变更。",
      },
      {
        group: "reference" as const,
        title: "参考",
        body: "语言规范、标准库层、清单格式、诊断与目标矩阵。",
      },
    ],
    docsLink: "浏览文档",
  },
};

export default async function HomePage({ locale }: HomePageProps) {
  const copy = COPY[locale];
  const ui = UI[locale];
  const search = await getSearchEntries(locale);
  const hello = `cat > hello.li <<'EOF'
@entry(main)
pub fn main() -> i32 {
    return 42;
}
EOF
li build hello.li -o hello
./hello
echo $?`;

  return (
    <>
      <SiteHeader locale={locale} search={search} />
      <main className={`home${locale === "zh" ? " locale-zh" : ""}`}>
        <section className="hero">
          <div className="hero-grid" aria-hidden="true" />
          <div className="container hero-inner">
            <div className="eyebrow">
              <span className="eyebrow-dot" />
              {copy.eyebrow}
            </div>
            <h1 className="hero-title">{copy.title}</h1>
            <p className="hero-lead">{copy.lead}</p>
            <div className="hero-actions">
              <Link className="button primary" href={routeFor(locale, "")}>
                {copy.primary}
                <ArrowRightIcon />
              </Link>
              <a
                className="button secondary"
                href={SITE.github}
                target="_blank"
                rel="noreferrer"
              >
                {copy.secondary}
              </a>
            </div>
            <div className="hero-repos">
              <span>{copy.reposLabel}</span>
              <a href={SITE.github} target="_blank" rel="noreferrer">{copy.repoGithub}</a>
              <a href={SITE.gitea} target="_blank" rel="noreferrer">{copy.repoGitea}</a>
              <a href={SITE.codeberg} target="_blank" rel="noreferrer">{copy.repoCodeberg}</a>
            </div>
            <div className="hero-install">
              <div className="hero-install-meta">
                <span>{copy.installLabel}</span>
                <span className="hero-install-version">v{SITE.version}</span>
              </div>
              <div className="hero-install-row">
                <code>
                  <span className="prompt">$</span> {SITE.installCommand}
                </code>
                <CopyButton
                  className="copy-button-on-dark"
                  text={SITE.installCommand}
                  copyLabel={ui.copy}
                  copiedLabel={ui.copied}
                />
              </div>
            </div>
            <dl className="hero-stats">
              {copy.stats.map((stat) => (
                <div className="hero-stat" key={stat.label}>
                  <dt>{stat.label}</dt>
                  <dd>{stat.value}</dd>
                </div>
              ))}
            </dl>
          </div>
        </section>

        <section className="section section-soft" id="numbers">
          <div className="container">
            <div className="section-head compact">
              <span className="section-kicker">{copy.numbersKicker}</span>
              <h2>{copy.numbersTitle}</h2>
              <p>{copy.numbersLead}</p>
            </div>
            <div className="numbers-grid">
              {copy.numbers.map((item) => (
                <div className="number-tile" key={item.label}>
                  <strong>{item.value}</strong>
                  <span>{item.label}</span>
                </div>
              ))}
            </div>
          </div>
        </section>

        <section className="section">
          <div className="container">
            <div className="section-head">
              <span className="section-kicker">{copy.featuresKicker}</span>
              <h2>{copy.featuresTitle}</h2>
              <p>{copy.featuresLead}</p>
            </div>
            <div className="feature-grid">
              {copy.features.map((feature) => (
                <article className="feature-card" key={feature.index}>
                  <span className="feature-index">{feature.index}</span>
                  <h3>{feature.title}</h3>
                  <p>{feature.body}</p>
                </article>
              ))}
            </div>
          </div>
        </section>

        <section className="section section-soft" id="advantages">
          <div className="container">
            <div className="section-head">
              <span className="section-kicker">{copy.advantagesKicker}</span>
              <h2>{copy.advantagesTitle}</h2>
              <p>{copy.advantagesLead}</p>
            </div>
            <div className="feature-grid">
              {copy.advantages.map((feature) => (
                <article className="feature-card" key={feature.index}>
                  <span className="feature-index">{feature.index}</span>
                  <h3>{feature.title}</h3>
                  <p>{feature.body}</p>
                </article>
              ))}
            </div>
            <div className="comparison-block">
              <h3>{copy.comparisonTitle}</h3>
              <p>{copy.comparisonLead}</p>
              <div className="table-scroll">
                <table className="data-table comparison-table">
                  <thead>
                    <tr>
                      {copy.comparisonHead.map((head) => (
                        <th key={head}>{head}</th>
                      ))}
                    </tr>
                  </thead>
                  <tbody>
                    {copy.comparisonRows.map((row) => (
                      <tr key={row[0]}>
                        {row.map((cell, index) => (
                          <td key={index}>{cell}</td>
                        ))}
                      </tr>
                    ))}
                  </tbody>
                </table>
              </div>
            </div>
          </div>
        </section>

        <section className="section" id="benchmarks">
          <div className="container">
            <div className="section-head">
              <span className="section-kicker">{copy.benchmarksKicker}</span>
              <h2>{copy.benchmarksTitle}</h2>
              <p>{copy.benchmarksLead}</p>
            </div>
            <div className="score-grid">
              {copy.scoreCards.map((card) => (
                <div className="score-card" key={card.label}>
                  <strong>{card.value}</strong>
                  <span>{card.label}</span>
                  <p>{card.detail}</p>
                </div>
              ))}
            </div>
            <div className="benchmark-block">
              <h3>{copy.runtimeTableTitle}</h3>
              <div className="table-scroll">
                <table className="data-table">
                  <thead>
                    <tr>
                      {copy.runtimeHead.map((head) => (
                        <th key={head}>{head}</th>
                      ))}
                    </tr>
                  </thead>
                  <tbody>
                    {RUNTIME_BENCHMARKS.map((row) => (
                      <tr key={row.kernel}>
                        <td>{row.kernel}</td>
                        <td>{row.li}</td>
                        <td>{row.c}</td>
                        <td>{row.rust}</td>
                        <td>{row.cRatio}</td>
                        <td>{row.rustRatio}</td>
                      </tr>
                    ))}
                  </tbody>
                </table>
              </div>
              <p className="table-note">{copy.runtimeSummary}</p>
            </div>
            <div className="benchmark-block">
              <h3>{copy.compileTableTitle}</h3>
              <div className="compile-grid">
                {copy.compileCards.map((card) => (
                  <div className="compile-card" key={card.label}>
                    <span>{card.label}</span>
                    <strong>{card.value}</strong>
                    <p>{card.detail}</p>
                  </div>
                ))}
              </div>
            </div>
            <p className="caveat">{copy.benchmarkCaveat}</p>
            <div className="benchmark-links">
              <Link className="text-link" href={routeFor(locale, "benchmarks")}>
                {copy.benchmarkLink}
                <ArrowRightIcon />
              </Link>
              <a
                className="text-link"
                href={`${RECORD_BASE}${locale === "zh" ? "README.zh-CN.md" : "README.md"}`}
                target="_blank"
                rel="noreferrer"
              >
                {copy.benchmarkRecordLink}
                <ArrowRightIcon />
              </a>
            </div>
          </div>
        </section>

        <section className="section section-soft">
          <div className="container">
            <div className="section-head compact">
              <span className="section-kicker">{copy.pipelineKicker}</span>
              <h2>{copy.pipelineTitle}</h2>
              <p>{copy.pipelineLead}</p>
            </div>
            <ol className="pipeline">
              {copy.pipeline.map((step, index) => (
                <li key={step}>
                  <span className="pipeline-number">
                    {String(index + 1).padStart(2, "0")}
                  </span>
                  <span className="pipeline-label">{step}</span>
                </li>
              ))}
            </ol>
          </div>
        </section>

        <section className="section" id="quickstart">
          <div className="container quickstart">
            <div className="quickstart-copy">
              <span className="section-kicker">{copy.quickKicker}</span>
              <h2>{copy.quickTitle}</h2>
              <p>{copy.quickLead}</p>
              <ol className="quick-steps">
                {copy.quickSteps.map((step) => (
                  <li key={step}>{step}</li>
                ))}
              </ol>
              <Link className="text-link" href={routeFor(locale, "")}>
                {copy.docsLink}
                <ArrowRightIcon />
              </Link>
            </div>
            <div className="code-window">
              <div className="code-window-bar">
                <span className="code-window-dots">
                  <i />
                  <i />
                  <i />
                </span>
                <span className="code-window-title">
                  {copy.sourceLabel}
                </span>
                <CopyButton
                  text={hello}
                  copyLabel={ui.copy}
                  copiedLabel={ui.copied}
                  showText
                />
              </div>
              <pre>
                <code>{hello}</code>
              </pre>
            </div>
          </div>
        </section>

        <section className="section section-soft">
          <div className="container">
            <div className="status-note">
              <div>
                <span className="status-label">{copy.boundaryTitle}</span>
                <p>{copy.boundaryBody}</p>
              </div>
              <Link href={routeFor(locale, "architecture")}>
                {copy.boundaryLink}
                <ArrowRightIcon />
              </Link>
            </div>
          </div>
        </section>

        <section className="section">
          <div className="container">
            <div className="section-head compact">
              <span className="section-kicker">{copy.docsKicker}</span>
              <h2>{copy.docsTitle}</h2>
              <p>{copy.docsLead}</p>
            </div>
            <div className="docs-cards">
              {copy.docsCards.map((card) => {
                const pages = PAGES.filter((page) => page.group === card.group);
                return (
                  <article className="docs-card" key={card.group}>
                    <h3>{card.title}</h3>
                    <p>{card.body}</p>
                    <ul>
                      {pages.slice(0, 4).map((page) => (
                        <li key={page.slug}>
                          <Link href={routeFor(locale, page.slug)}>
                            {page.label[locale]}
                            <ArrowRightIcon />
                          </Link>
                        </li>
                      ))}
                    </ul>
                    <Link
                      className="docs-card-more"
                      href={groupLanding(locale, card.group)}
                    >
                      {copy.docsLink}
                      <ArrowRightIcon />
                    </Link>
                  </article>
                );
              })}
            </div>
          </div>
        </section>
      </main>
      <SiteFooter locale={locale} />
    </>
  );
}
