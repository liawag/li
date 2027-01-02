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

const COPY = {
  en: {
    eyebrow: `Version ${SITE.version} · Native compiler toolchain`,
    title: "Everything is self-built.",
    lead: "li is a compiler and toolchain for a statically typed, bilingual language. One C11 codebase covers lexing, parsing, semantics, IR, optimization, native code generation, linking, runtime, packaging, and documentation.",
    primary: "Read the documentation",
    secondary: "View on GitHub",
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
      "The compiler implements a subset of the language specification: i32, bool, unit, functions, let/if/while/return, modules, and FFI declarations. Structs, floating-point execution, full arrays and strings, and generics are specified but not yet implemented.",
    boundaryLink: "Read the implementation boundary",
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
      "编译器实现了语言规范的一个子集：i32、bool、unit、函数、let/if/while/return、模块与 FFI 声明。结构体、浮点执行、完整数组与字符串以及泛型已在规范中定义，但尚未实现。",
    boundaryLink: "阅读实现边界",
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
