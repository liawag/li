# li Website

English | [简体中文](README.zh-CN.md)

The official documentation website for li, built with Next.js static export. It renders the homepage, the full documentation set, search, light and dark themes, and English/Chinese routes from the paired Markdown files in this repository.

## Requirements

- Node.js 20.9 or newer
- pnpm

## Run locally

```sh
cd website
pnpm install
pnpm dev
```

The development server listens on `http://localhost:3000`. English is the default locale; Chinese routes are prefixed with `/zh/`.

## Build

```sh
pnpm build
```

The static site is written to `website/out/`. Preview it with any static file server, for example:

```sh
python3 -m http.server 4173 --bind 127.0.0.1 -d out
```

## Routes

| Route | Content |
|---|---|
| `/` | English homepage (default) |
| `/zh/` | Chinese homepage |
| `/docs/` | English documentation overview |
| `/docs/<slug>/` | English documentation page |
| `/zh/docs/` | Chinese documentation overview |
| `/zh/docs/<slug>/` | Chinese documentation page |

## Documentation sources and navigation

- Page definitions and sidebar groups live in `lib/nav.ts`; adding a page requires adding its paired source files to the repository and one entry there.
- `lib/docs.ts` reads the paired Markdown files from the repository root, strips the language switch line, extracts the title, description, and table of contents, rewrites relative Markdown links to site routes or GitHub blob URLs, and renders them with `remark`/`rehype`.
- Document content comes from `docs/`, `CONTRIBUTING.md`/`CONTRIBUTING.zh-CN.md`, `CHANGELOG.md`/`CHANGELOG.zh-CN.md`, `SECURITY.md`/`SECURITY.zh-CN.md`, and `SUPPORT.md`/`SUPPORT.zh-CN.md`. Both languages are rendered from the same page definitions, so a page cannot appear in one language only.
- The header language switch keeps the current page and switches between `/docs/.../` and `/zh/docs/.../`.

## Interface features

- Default English with a complete Chinese translation; the language switch preserves the current route.
- Light and dark themes follow the system preference on first visit and persist the user choice in `localStorage`.
- Search indexes page titles, sections, headings, and descriptions with the `Ctrl+K` / `Cmd+K` shortcut.
- The documentation layout includes grouped collapsible navigation, a right-hand table of contents with scroll tracking, previous/next links, GitHub edit links, and copy buttons on code blocks.
- Responsive layouts for desktop, tablet, and mobile, including a drawer navigation on small screens.

## Verification

```sh
pnpm build
pnpm verify
pnpm typecheck
```

`pnpm verify` inspects `out/` and fails if any page is missing the `<html lang>` attribute or theme bootstrap, if an internal link points to a missing route, if a Markdown link was left untranslated, or if English and Chinese documentation routes are not paired.

The repository CI runs `pnpm install --frozen-lockfile`, `pnpm build`, and `pnpm verify` in this directory in addition to the documentation checks.

## Deployment

The `.github/workflows/pages.yml` workflow builds the site with `NEXT_PUBLIC_BASE_PATH` set to the Pages base path and publishes `website/out/` to GitHub Pages at <https://liawag.github.io/li/>. When building for a subpath locally, set the same variable:

```sh
NEXT_PUBLIC_BASE_PATH=/li pnpm build
NEXT_PUBLIC_BASE_PATH=/li pnpm verify
```
