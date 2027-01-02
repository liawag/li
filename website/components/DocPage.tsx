import Link from "next/link";
import CodeEnhancer from "./CodeEnhancer";
import DocsShell from "./DocsShell";
import {
  ArrowLeftIcon,
  ArrowRightIcon,
  ChevronRightIcon,
} from "./Icons";
import SiteHeader from "./SiteHeader";
import { getAdjacent, getPageData, getSearchEntries } from "@/lib/docs";
import {
  PAGES,
  UI,
  groupLabel,
  routeFor,
  sourceUrl,
  type Locale,
} from "@/lib/nav";

interface DocPageProps {
  locale: Locale;
  slug: string;
}

export async function docMetadata(locale: Locale, slug: string) {
  const data = await getPageData(locale, slug);
  return {
    title: data?.title,
    description: data?.description,
  };
}

export default async function DocPage({ locale, slug }: DocPageProps) {
  const data = await getPageData(locale, slug);
  if (!data) return null;
  const ui = UI[locale];
  const search = await getSearchEntries(locale);
  const { previous, next } = getAdjacent(slug);
  const index = PAGES.findIndex((page) => page.slug === slug);

  return (
    <>
      <SiteHeader locale={locale} search={search} />
      <DocsShell locale={locale} slug={slug} toc={data.toc}>
        <article className="doc-article">
          <nav className="breadcrumb" aria-label="Breadcrumb">
            <Link href={routeFor(locale, "")}>{ui.docs}</Link>
            <ChevronRightIcon />
            <span>{groupLabel(locale, data.def.group)}</span>
          </nav>
          <h1>{data.title}</h1>
          <div
            className="prose"
            dangerouslySetInnerHTML={{ __html: data.html }}
          />
          <div className="doc-footer">
            <a
              className="edit-link"
              href={sourceUrl(data.sourceFile)}
              target="_blank"
              rel="noreferrer"
            >
              {ui.edit}
              <ArrowRightIcon />
            </a>
          </div>
        </article>

        {previous || next ? (
          <nav className="page-nav" aria-label="Documentation pagination">
            {previous ? (
              <Link
                href={routeFor(locale, previous.slug)}
                className="page-nav-link previous"
              >
                <span className="page-nav-label">{ui.previous}</span>
                <span className="page-nav-title">
                  <ArrowLeftIcon />
                  {previous.label[locale]}
                </span>
              </Link>
            ) : (
              <span />
            )}
            {next ? (
              <Link
                href={routeFor(locale, next.slug)}
                className="page-nav-link next"
              >
                <span className="page-nav-label">{ui.next}</span>
                <span className="page-nav-title">
                  {next.label[locale]}
                  <ArrowRightIcon />
                </span>
              </Link>
            ) : (
              <span />
            )}
          </nav>
        ) : null}

        <CodeEnhancer
          pageKey={`${locale}:${slug}:${index}`}
          copyLabel={ui.copy}
          copiedLabel={ui.copied}
        />
      </DocsShell>
    </>
  );
}
