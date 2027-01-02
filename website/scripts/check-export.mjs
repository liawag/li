import fs from "node:fs";
import path from "node:path";

const outDir = path.resolve("out");
const basePath = (process.env.NEXT_PUBLIC_BASE_PATH ?? "").replace(/\/$/, "");
const errors = [];

function walk(dir) {
  const entries = [];
  for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
    const full = path.join(dir, entry.name);
    if (entry.isDirectory()) entries.push(...walk(full));
    else entries.push(full);
  }
  return entries;
}

function routeToFile(route) {
  let clean = decodeURIComponent(route.split(/[?#]/)[0] ?? "/");
  if (!clean.startsWith("/")) return null;
  if (basePath) {
    if (clean !== basePath && !clean.startsWith(`${basePath}/`)) return null;
    clean = clean.slice(basePath.length) || "/";
  }
  if (clean === "/") return path.join(outDir, "index.html");
  const rel = clean.endsWith("/")
    ? `${clean.slice(1)}index.html`
    : clean.slice(1);
  return path.join(outDir, rel);
}

if (!fs.existsSync(outDir)) {
  console.error("website export check: out/ does not exist; run pnpm build first");
  process.exit(1);
}

const files = walk(outDir);
const htmlFiles = files.filter((file) => file.endsWith(".html"));

if (htmlFiles.length < 70) {
  errors.push(`expected at least 70 HTML pages, found ${htmlFiles.length}`);
}

let internalLinks = 0;

for (const file of htmlFiles) {
  const rel = path.relative(outDir, file).split(path.sep).join("/");
  const html = fs.readFileSync(file, "utf8");
  const expectedLang = rel.startsWith("zh/") ? "zh-CN" : "en";
  const lang = /<html[^>]*\blang="([^"]+)"/.exec(html)?.[1];
  if (lang !== expectedLang) {
    errors.push(`${rel}: expected html lang="${expectedLang}", found ${lang ?? "none"}`);
  }

  if (!html.includes("li-theme") || !html.includes("dataset.theme")) {
    errors.push(`${rel}: theme bootstrap script is missing`);
  }

  for (const match of html.matchAll(/(?:href|src)="([^"]+)"/g)) {
    const target = match[1];
    if (
      !target ||
      target.startsWith("#") ||
      target.startsWith("mailto:") ||
      target.startsWith("http://") ||
      target.startsWith("https://") ||
      target.startsWith("data:")
    ) {
      continue;
    }
    if (!target.startsWith("/")) continue;
    if (basePath && target !== basePath && !target.startsWith(`${basePath}/`)) {
      errors.push(`${rel}: internal link ${target} is missing basePath ${basePath}`);
      continue;
    }
    const resolved = routeToFile(target);
    if (!resolved) continue;
    internalLinks += 1;
    if (!fs.existsSync(resolved)) {
      errors.push(`${rel}: broken internal link ${target}`);
    }
  }

  if (/href="\/[^"]*\.md(?:#[^"]*)?"/.test(html)) {
    errors.push(`${rel}: an unresolved Markdown link is present`);
  }
}

const enDocs = walk(path.join(outDir, "docs"))
  .filter((file) => file.endsWith("index.html"))
  .map((file) => path.relative(path.join(outDir, "docs"), file))
  .sort();
const zhDocs = walk(path.join(outDir, "zh/docs"))
  .filter((file) => file.endsWith("index.html"))
  .map((file) => path.relative(path.join(outDir, "zh/docs"), file))
  .sort();

if (enDocs.join("\n") !== zhDocs.join("\n")) {
  errors.push("English and Chinese documentation routes are not paired");
}

for (const required of [
  "index.html",
  "zh/index.html",
  "docs/index.html",
  "zh/docs/index.html",
  "404.html",
]) {
  if (!fs.existsSync(path.join(outDir, required))) {
    errors.push(`missing exported page ${required}`);
  }
}

if (errors.length > 0) {
  console.error("website export check failed:");
  for (const error of errors) console.error(`- ${error}`);
  process.exit(1);
}

console.log(
  `website export check: ${htmlFiles.length} pages, ${enDocs.length} paired documentation routes, ${internalLinks} internal links, 0 errors`,
);
