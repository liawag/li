import fs from "node:fs";
import path from "node:path";
import GithubSlugger from "github-slugger";
import { toString } from "mdast-util-to-string";
import rehypeAutolinkHeadings from "rehype-autolink-headings";
import rehypeSlug from "rehype-slug";
import rehypeStringify from "rehype-stringify";
import remarkGfm from "remark-gfm";
import remarkParse from "remark-parse";
import remarkRehype from "remark-rehype";
import { unified } from "unified";
import { visit } from "unist-util-visit";
import { BASE_PATH } from "./base";
import {
  PAGES,
  groupLabel,
  routeFor,
  type Locale,
  type PageDef,
  type SearchEntry,
  type TocItem,
} from "./nav";

const REPO_ROOT = path.resolve(process.cwd(), "..");
const REPO_BLOB = "https://github.com/liawag/li/blob/main/";

const fileToSlug = new Map<string, string>();
for (const page of PAGES) {
  fileToSlug.set(path.posix.normalize(page.files.en), page.slug);
  fileToSlug.set(path.posix.normalize(page.files.zh), page.slug);
}

interface RenderedPage {
  title: string;
  description: string;
  html: string;
  toc: TocItem[];
}

export interface PageData extends RenderedPage {
  def: PageDef;
  slug: string;
  locale: Locale;
  sourceFile: string;
}

const pageCache = new Map<string, Promise<PageData>>();
const searchCache = new Map<Locale, Promise<SearchEntry[]>>();

function resolveLink(target: string, sourceFile: string, locale: Locale): string {
  if (!target || /^[a-z][a-z0-9+.-]*:/i.test(target) || target.startsWith("#")) {
    return target;
  }
  const hashIndex = target.indexOf("#");
  const pathPart = hashIndex >= 0 ? target.slice(0, hashIndex) : target;
  const hash = hashIndex >= 0 ? target.slice(hashIndex) : "";
  if (!pathPart) return target;

  const resolved = path.posix.normalize(
    path.posix.join(path.posix.dirname(sourceFile), decodeURIComponent(pathPart)),
  );
  const slug = fileToSlug.get(resolved);
  if (slug !== undefined) {
    return `${BASE_PATH}${routeFor(locale, slug)}${hash}`;
  }
  return `${REPO_BLOB}${resolved}${hash}`;
}

function isLanguageSwitch(text: string): boolean {
  return /^(English|简体中文)\s*\|/.test(text.trim());
}

async function renderMarkdown(
  raw: string,
  sourceFile: string,
  locale: Locale,
): Promise<RenderedPage> {
  const tree = unified().use(remarkParse).use(remarkGfm).parse(raw) as any;
  const children: any[] = Array.isArray(tree.children) ? tree.children : [];

  let title = "";
  const kept: any[] = [];
  let seenContent = false;
  for (const node of children) {
    if (!title && node.type === "heading" && node.depth === 1) {
      title = toString(node).trim();
      continue;
    }
    if (!seenContent && node.type === "paragraph" && isLanguageSwitch(toString(node))) {
      continue;
    }
    if (node.type !== "thematicBreak") seenContent = true;
    kept.push(node);
  }
  tree.children = kept;

  let description = "";
  visit(tree, "paragraph", (node: any) => {
    if (description) return;
    const text = toString(node).replace(/\s+/g, " ").trim();
    if (text.length >= 24) {
      description = text.length > 180 ? `${text.slice(0, 177)}...` : text;
    }
  });

  const slugger = new GithubSlugger();
  const toc: TocItem[] = [];
  visit(tree, "heading", (node: any) => {
    if (typeof node.depth !== "number" || node.depth < 2) return;
    const text = toString(node).trim();
    const id = slugger.slug(text);
    if (node.depth <= 3) toc.push({ id, text, depth: node.depth });
  });

  visit(tree, "link", (node: any) => {
    if (typeof node.url === "string") {
      node.url = resolveLink(node.url, sourceFile, locale);
    }
  });

  const processor = unified()
    .use(remarkRehype)
    .use(rehypeSlug)
    .use(rehypeAutolinkHeadings as any, {
      behavior: "append",
      properties: {
        className: ["heading-anchor"],
        ariaHidden: "true",
        tabIndex: -1,
      },
    } as any)
    .use(rehypeStringify);

  const hast = await processor.run(tree);
  const html = processor.stringify(hast);

  return {
    title: title || sourceFile,
    description,
    html: String(html),
    toc,
  };
}

export async function getPageData(
  locale: Locale,
  slug: string,
): Promise<PageData | null> {
  const def = PAGES.find((page) => page.slug === slug);
  if (!def) return null;
  const key = `${locale}:${slug}`;
  const cached = pageCache.get(key);
  if (cached) return cached;

  const promise = (async () => {
    const sourceFile = def.files[locale];
    const raw = fs.readFileSync(path.join(REPO_ROOT, sourceFile), "utf8");
    const rendered = await renderMarkdown(raw, sourceFile, locale);
    return {
      ...rendered,
      def,
      slug,
      locale,
      sourceFile,
    };
  })();
  pageCache.set(key, promise);
  return promise;
}

export async function getSearchEntries(locale: Locale): Promise<SearchEntry[]> {
  const cached = searchCache.get(locale);
  if (cached) return cached;
  const promise = (async () => {
    const entries: SearchEntry[] = [];
    for (const def of PAGES) {
      const data = await getPageData(locale, def.slug);
      if (!data) continue;
      entries.push({
        title: data.title,
        section: groupLabel(locale, def.group),
        href: routeFor(locale, def.slug),
        description: data.description,
        headings: data.toc.map((item) => ({ id: item.id, text: item.text })),
      });
    }
    return entries;
  })();
  searchCache.set(locale, promise);
  return promise;
}

export function getAdjacent(
  slug: string,
): { previous: PageDef | null; next: PageDef | null } {
  const index = PAGES.findIndex((page) => page.slug === slug);
  if (index < 0) return { previous: null, next: null };
  return {
    previous: index > 0 ? PAGES[index - 1] : null,
    next: index < PAGES.length - 1 ? PAGES[index + 1] : null,
  };
}
