export type Locale = "en" | "zh";
export type GroupId = "guide" | "development" | "reference" | "project";

export interface Localized<T = string> {
  en: T;
  zh: T;
}

export interface PageDef {
  slug: string;
  group: GroupId;
  label: Localized;
  files: Localized;
}

export interface TocItem {
  id: string;
  text: string;
  depth: number;
}

export interface SearchEntry {
  title: string;
  section: string;
  href: string;
  description: string;
  headings: { id: string; text: string }[];
}

export const SITE = {
  name: "li",
  github: "https://github.com/liawag/li",
  gitea: "https://gitea.com/liawag/li",
  codeberg: "https://codeberg.org/liawag/li",
  releases: "https://github.com/liawag/li/releases",
  issues: "https://github.com/liawag/li/issues",
  version: "1.6.2",
  installCommand:
    "curl -fsSL https://raw.githubusercontent.com/liawag/li/main/install.sh | sh",
};

export const GROUPS: { id: GroupId; label: Localized }[] = [
  { id: "guide", label: { en: "Getting started", zh: "开始使用" } },
  { id: "development", label: { en: "Development", zh: "开发" } },
  { id: "reference", label: { en: "Reference", zh: "参考" } },
  { id: "project", label: { en: "Project", zh: "项目" } },
];

const repo = "https://github.com/liawag/li/blob/main/";

export const PAGES: PageDef[] = [
  {
    slug: "",
    group: "guide",
    label: { en: "Overview", zh: "文档总览" },
    files: { en: "docs/README.md", zh: "docs/README.zh-CN.md" },
  },
  {
    slug: "guide",
    group: "guide",
    label: { en: "Language guide", zh: "语言指南" },
    files: { en: "docs/guide/README.md", zh: "docs/guide/README.zh-CN.md" },
  },
  {
    slug: "architecture",
    group: "guide",
    label: { en: "Architecture", zh: "架构" },
    files: {
      en: "docs/architecture/README.md",
      zh: "docs/architecture/README.zh-CN.md",
    },
  },
  {
    slug: "benchmarks",
    group: "guide",
    label: { en: "Benchmarks", zh: "性能基准" },
    files: {
      en: "docs/benchmarks/README.md",
      zh: "docs/benchmarks/README.zh-CN.md",
    },
  },
  {
    slug: "development",
    group: "development",
    label: { en: "Development guide", zh: "开发指南" },
    files: {
      en: "docs/development/README.md",
      zh: "docs/development/README.zh-CN.md",
    },
  },
  {
    slug: "development/gates",
    group: "development",
    label: { en: "Quality and release gates", zh: "质量与发布门禁" },
    files: {
      en: "docs/development/gates.en.md",
      zh: "docs/development/gates.zh-CN.md",
    },
  },
  {
    slug: "contributing",
    group: "development",
    label: { en: "Contributing", zh: "贡献指南" },
    files: { en: "CONTRIBUTING.md", zh: "CONTRIBUTING.zh-CN.md" },
  },
  {
    slug: "adr",
    group: "development",
    label: { en: "Architecture decisions", zh: "架构决策" },
    files: { en: "docs/adr/README.md", zh: "docs/adr/README.zh-CN.md" },
  },
  {
    slug: "adr/0001-object-format",
    group: "development",
    label: { en: "ADR-0001 Object format", zh: "ADR-0001 目标格式" },
    files: {
      en: "docs/adr/0001-object-format.en.md",
      zh: "docs/adr/0001-object-format.zh-CN.md",
    },
  },
  {
    slug: "adr/0002-capability-sandbox",
    group: "development",
    label: { en: "ADR-0002 Capability sandbox", zh: "ADR-0002 能力沙箱" },
    files: {
      en: "docs/adr/0002-capability-sandbox.en.md",
      zh: "docs/adr/0002-capability-sandbox.zh-CN.md",
    },
  },
  {
    slug: "adr/0003-single-docs-tree",
    group: "development",
    label: { en: "ADR-0003 Docs tree", zh: "ADR-0003 文档树" },
    files: {
      en: "docs/adr/0003-single-docs-tree.en.md",
      zh: "docs/adr/0003-single-docs-tree.zh-CN.md",
    },
  },
  {
    slug: "specification",
    group: "reference",
    label: { en: "Specification overview", zh: "规范总览" },
    files: {
      en: "docs/specification/README.md",
      zh: "docs/specification/README.zh-CN.md",
    },
  },
  {
    slug: "language",
    group: "reference",
    label: { en: "Language overview", zh: "语言规范总览" },
    files: {
      en: "docs/specification/language/README.md",
      zh: "docs/specification/language/README.zh-CN.md",
    },
  },
  {
    slug: "language/01-lexical",
    group: "reference",
    label: { en: "01 Lexical structure", zh: "01 词法与记号" },
    files: {
      en: "docs/specification/language/01-lexical.en.md",
      zh: "docs/specification/language/01-lexical.zh-CN.md",
    },
  },
  {
    slug: "language/02-grammar",
    group: "reference",
    label: { en: "02 Syntax and grammar", zh: "02 语法" },
    files: {
      en: "docs/specification/language/02-grammar.en.md",
      zh: "docs/specification/language/02-grammar.zh-CN.md",
    },
  },
  {
    slug: "language/03-types",
    group: "reference",
    label: { en: "03 Type system", zh: "03 类型系统" },
    files: {
      en: "docs/specification/language/03-types.en.md",
      zh: "docs/specification/language/03-types.zh-CN.md",
    },
  },
  {
    slug: "language/04-memory",
    group: "reference",
    label: { en: "04 Ownership and memory", zh: "04 所有权与内存" },
    files: {
      en: "docs/specification/language/04-memory.en.md",
      zh: "docs/specification/language/04-memory.zh-CN.md",
    },
  },
  {
    slug: "language/05-concurrency",
    group: "reference",
    label: { en: "05 Concurrency", zh: "05 并发与原子操作" },
    files: {
      en: "docs/specification/language/05-concurrency.en.md",
      zh: "docs/specification/language/05-concurrency.zh-CN.md",
    },
  },
  {
    slug: "language/06-errors",
    group: "reference",
    label: { en: "06 Error handling", zh: "06 错误处理" },
    files: {
      en: "docs/specification/language/06-errors.en.md",
      zh: "docs/specification/language/06-errors.zh-CN.md",
    },
  },
  {
    slug: "language/07-generics-traits-macros",
    group: "reference",
    label: { en: "07 Generics and macros", zh: "07 泛型、trait 与宏" },
    files: {
      en: "docs/specification/language/07-generics-traits-macros.en.md",
      zh: "docs/specification/language/07-generics-traits-macros.zh-CN.md",
    },
  },
  {
    slug: "language/08-ffi",
    group: "reference",
    label: { en: "08 FFI and ABI", zh: "08 FFI 与 ABI" },
    files: {
      en: "docs/specification/language/08-ffi.en.md",
      zh: "docs/specification/language/08-ffi.zh-CN.md",
    },
  },
  {
    slug: "language/09-numerics-strings",
    group: "reference",
    label: { en: "09 Numerics and strings", zh: "09 数值与字符串" },
    files: {
      en: "docs/specification/language/09-numerics-strings.en.md",
      zh: "docs/specification/language/09-numerics-strings.zh-CN.md",
    },
  },
  {
    slug: "language/10-modules-entry",
    group: "reference",
    label: { en: "10 Modules and entry points", zh: "10 模块与入口" },
    files: {
      en: "docs/specification/language/10-modules-entry.en.md",
      zh: "docs/specification/language/10-modules-entry.zh-CN.md",
    },
  },
  {
    slug: "language/11-conditional-compilation",
    group: "reference",
    label: { en: "11 Target configuration", zh: "11 目标配置与条件编译" },
    files: {
      en: "docs/specification/language/11-conditional-compilation.en.md",
      zh: "docs/specification/language/11-conditional-compilation.zh-CN.md",
    },
  },
  {
    slug: "stdlib",
    group: "reference",
    label: { en: "C library and POSIX layer", zh: "C 标准库与 POSIX 兼容层" },
    files: {
      en: "docs/specification/stdlib/README.md",
      zh: "docs/specification/stdlib/README.zh-CN.md",
    },
  },
  {
    slug: "manifest",
    group: "reference",
    label: { en: "Manifest and lockfile", zh: "清单与锁文件" },
    files: {
      en: "docs/specification/manifest/README.md",
      zh: "docs/specification/manifest/README.zh-CN.md",
    },
  },
  {
    slug: "manifest/li-toml",
    group: "reference",
    label: { en: "li.toml reference", zh: "li.toml 参考" },
    files: {
      en: "docs/specification/manifest/li-toml.en.md",
      zh: "docs/specification/manifest/li-toml.zh-CN.md",
    },
  },
  {
    slug: "manifest/lockfile",
    group: "reference",
    label: { en: "Lockfile reference", zh: "锁文件参考" },
    files: {
      en: "docs/specification/manifest/lockfile.en.md",
      zh: "docs/specification/manifest/lockfile.zh-CN.md",
    },
  },
  {
    slug: "diagnostics",
    group: "reference",
    label: { en: "Diagnostics", zh: "诊断" },
    files: {
      en: "docs/specification/diagnostics/README.md",
      zh: "docs/specification/diagnostics/README.zh-CN.md",
    },
  },
  {
    slug: "diagnostics/codes",
    group: "reference",
    label: { en: "Error code registry", zh: "错误码注册表" },
    files: {
      en: "docs/specification/diagnostics/codes.en.md",
      zh: "docs/specification/diagnostics/codes.zh-CN.md",
    },
  },
  {
    slug: "permissions",
    group: "reference",
    label: { en: "Permission model", zh: "权限模型" },
    files: {
      en: "docs/specification/permissions/README.md",
      zh: "docs/specification/permissions/README.zh-CN.md",
    },
  },
  {
    slug: "linker",
    group: "reference",
    label: { en: "Object format and linker", zh: "目标格式与链接器" },
    files: {
      en: "docs/specification/linker/README.md",
      zh: "docs/specification/linker/README.zh-CN.md",
    },
  },
  {
    slug: "targets",
    group: "reference",
    label: { en: "Target tier matrix", zh: "目标 Tier 矩阵" },
    files: {
      en: "docs/specification/targets/README.md",
      zh: "docs/specification/targets/README.zh-CN.md",
    },
  },
  {
    slug: "domains",
    group: "reference",
    label: { en: "Domain coverage matrix", zh: "全领域覆盖矩阵" },
    files: {
      en: "docs/specification/domains/README.md",
      zh: "docs/specification/domains/README.zh-CN.md",
    },
  },
  {
    slug: "bilingual",
    group: "reference",
    label: { en: "Bilingual specification", zh: "双语规范" },
    files: {
      en: "docs/specification/bilingual/README.md",
      zh: "docs/specification/bilingual/README.zh-CN.md",
    },
  },
  {
    slug: "glossary",
    group: "reference",
    label: { en: "Glossary", zh: "术语表" },
    files: {
      en: "docs/glossary/README.md",
      zh: "docs/glossary/README.zh-CN.md",
    },
  },
  {
    slug: "changelog",
    group: "project",
    label: { en: "Changelog", zh: "变更日志" },
    files: { en: "CHANGELOG.md", zh: "CHANGELOG.zh-CN.md" },
  },
  {
    slug: "security",
    group: "project",
    label: { en: "Security", zh: "安全" },
    files: { en: "SECURITY.md", zh: "SECURITY.zh-CN.md" },
  },
  {
    slug: "support",
    group: "project",
    label: { en: "Support", zh: "支持" },
    files: { en: "SUPPORT.md", zh: "SUPPORT.zh-CN.md" },
  },
];

export const UI = {
  en: {
    nav: {
      guide: "Guide",
      development: "Development",
      reference: "Reference",
    },
    search: {
      button: "Search",
      label: "Search documentation",
      placeholder: "Search titles, headings, and descriptions",
      empty: "No matching documents",
      hint: "Search the documentation",
      results: (n: number) => `${n} result${n === 1 ? "" : "s"}`,
    },
    theme: {
      light: "Switch to light theme",
      dark: "Switch to dark theme",
    },
    language: "Switch to Chinese",
    toc: "On this page",
    menu: "Menu",
    menuLabel: "Open documentation navigation",
    close: "Close",
    edit: "Edit this page on GitHub",
    previous: "Previous",
    next: "Next",
    copy: "Copy",
    copied: "Copied",
    docs: "Documentation",
    source: "Source",
  },
  zh: {
    nav: {
      guide: "指南",
      development: "开发",
      reference: "参考",
    },
    search: {
      button: "搜索",
      label: "搜索文档",
      placeholder: "搜索标题、章节与描述",
      empty: "没有匹配的文档",
      hint: "搜索全部文档",
      results: (n: number) => `${n} 条结果`,
    },
    theme: {
      light: "切换到浅色主题",
      dark: "切换到深色主题",
    },
    language: "切换到英文",
    toc: "本页目录",
    menu: "目录",
    menuLabel: "打开文档导航",
    close: "关闭",
    edit: "在 GitHub 上编辑此页",
    previous: "上一篇",
    next: "下一篇",
    copy: "复制",
    copied: "已复制",
    docs: "文档",
    source: "源码",
  },
} satisfies Record<Locale, unknown>;

export function groupLabel(locale: Locale, id: GroupId): string {
  return GROUPS.find((group) => group.id === id)?.label[locale] ?? id;
}

export function routeFor(locale: Locale, slug: string): string {
  const base = locale === "zh" ? "/zh/docs" : "/docs";
  return slug ? `${base}/${slug}/` : `${base}/`;
}

export function homeFor(locale: Locale): string {
  return locale === "zh" ? "/zh/" : "/";
}

export function groupLanding(locale: Locale, group: GroupId): string {
  const first = PAGES.find((page) => page.group === group);
  return first ? routeFor(locale, first.slug) : routeFor(locale, "");
}

export function normalizePath(path: string): string {
  if (!path) return "/";
  let clean = path.split("?")[0]?.split("#")[0] ?? "/";
  if (!clean.startsWith("/")) clean = `/${clean}`;
  if (clean.length > 1 && clean.endsWith("/")) clean = clean.slice(0, -1);
  return clean;
}

export function switchLocalePath(pathname: string, target: Locale): string {
  const path = normalizePath(pathname);
  let base: string;
  if (target === "zh") {
    base = path === "/" ? "/zh" : path.startsWith("/zh") ? path : `/zh${path}`;
  } else {
    base = path === "/zh" ? "/" : path.startsWith("/zh/") ? path.slice(3) : path;
  }
  return base === "/" ? "/" : `${base}/`;
}

export function sourceUrl(path: string): string {
  return `${repo}${path}`;
}
