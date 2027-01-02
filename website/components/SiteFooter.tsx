import Link from "next/link";
import {
  SITE,
  routeFor,
  type Locale,
} from "@/lib/nav";

interface SiteFooterProps {
  locale: Locale;
}

const FOOTER = {
  en: {
    tagline:
      "A self-built compiler and toolchain for a statically typed, bilingual language.",
    docs: "Documentation",
    project: "Project",
    links: {
      overview: "Documentation overview",
      language: "Language specification",
      development: "Development guide",
      benchmarks: "Benchmarks",
      github: "GitHub repository",
      gitea: "Gitea mirror",
      codeberg: "Codeberg mirror",
      releases: "Releases",
      issues: "Issue tracker",
      changelog: "Changelog",
    },
    license: "Apache-2.0",
    note: "Documentation is paired in English and Simplified Chinese.",
  },
  zh: {
    tagline: "面向静态类型双语编程语言的自研编译器与工具链。",
    docs: "文档",
    project: "项目",
    links: {
      overview: "文档总览",
      language: "语言规范",
      development: "开发指南",
      benchmarks: "性能基准",
      github: "GitHub 仓库",
      gitea: "Gitea 镜像",
      codeberg: "Codeberg 镜像",
      releases: "发布版本",
      issues: "问题跟踪",
      changelog: "变更日志",
    },
    license: "Apache-2.0",
    note: "文档以英文与简体中文成对维护。",
  },
};

export default function SiteFooter({ locale }: SiteFooterProps) {
  const copy = FOOTER[locale];
  return (
    <footer className="site-footer">
      <div className="container footer-grid">
        <div className="footer-brand">
          <Link href={locale === "zh" ? "/zh/" : "/"} className="brand">
            <span className="brand-name">li</span>
          </Link>
          <p>{copy.tagline}</p>
          <span className="footer-license">{copy.license}</span>
        </div>
        <div className="footer-column">
          <h3>{copy.docs}</h3>
          <Link href={routeFor(locale, "")}>{copy.links.overview}</Link>
          <Link href={routeFor(locale, "language")}>{copy.links.language}</Link>
          <Link href={routeFor(locale, "development")}>
            {copy.links.development}
          </Link>
          <Link href={routeFor(locale, "benchmarks")}>{copy.links.benchmarks}</Link>
        </div>
        <div className="footer-column">
          <h3>{copy.project}</h3>
          <a href={SITE.github} target="_blank" rel="noreferrer">
            {copy.links.github}
          </a>
          <a href={SITE.gitea} target="_blank" rel="noreferrer">
            {copy.links.gitea}
          </a>
          <a href={SITE.codeberg} target="_blank" rel="noreferrer">
            {copy.links.codeberg}
          </a>
          <a href={SITE.releases} target="_blank" rel="noreferrer">
            {copy.links.releases}
          </a>
          <a href={SITE.issues} target="_blank" rel="noreferrer">
            {copy.links.issues}
          </a>
          <Link href={routeFor(locale, "changelog")}>
            {copy.links.changelog}
          </Link>
        </div>
      </div>
      <div className="container footer-bottom">
        <span>
          {locale === "zh" ? "li 项目" : "li project"} · v{SITE.version}
        </span>
        <span>{copy.note}</span>
      </div>
    </footer>
  );
}
