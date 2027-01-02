"use client";

import Link from "next/link";
import { usePathname } from "next/navigation";
import { useEffect, useState } from "react";
import {
  PAGES,
  SITE,
  UI,
  groupLanding,
  homeFor,
  normalizePath,
  routeFor,
  switchLocalePath,
  type Locale,
  type SearchEntry,
} from "@/lib/nav";
import { BrandMarkIcon, CloseIcon, GithubIcon, GlobeIcon, MenuIcon, SearchIcon } from "./Icons";
import SearchDialog from "./SearchDialog";
import ThemeToggle from "./ThemeToggle";

interface SiteHeaderProps {
  locale: Locale;
  search: SearchEntry[];
}

export default function SiteHeader({ locale, search }: SiteHeaderProps) {
  const ui = UI[locale];
  const pathname = usePathname() ?? "/";
  const path = normalizePath(pathname);
  const [menuOpen, setMenuOpen] = useState(false);
  const [searchOpen, setSearchOpen] = useState(false);

  useEffect(() => {
    setMenuOpen(false);
  }, [pathname]);

  useEffect(() => {
    const onKey = (event: KeyboardEvent) => {
      if ((event.metaKey || event.ctrlKey) && event.key.toLowerCase() === "k") {
        event.preventDefault();
        setSearchOpen((open) => !open);
      }
    };
    window.addEventListener("keydown", onKey);
    return () => window.removeEventListener("keydown", onKey);
  }, []);

  const currentPage = PAGES.find(
    (page) => normalizePath(routeFor(locale, page.slug)) === path,
  );
  const activeGroup = currentPage?.group;

  const navItems = [
    { key: "guide" as const, label: ui.nav.guide, href: groupLanding(locale, "guide") },
    {
      key: "development" as const,
      label: ui.nav.development,
      href: groupLanding(locale, "development"),
    },
    {
      key: "reference" as const,
      label: ui.nav.reference,
      href: groupLanding(locale, "reference"),
    },
  ];

  const switchHref = switchLocalePath(pathname, locale === "en" ? "zh" : "en");

  return (
    <>
      <header className="site-header">
        <div className="header-inner">
          <Link href={homeFor(locale)} className="brand" aria-label="li home">
            <span className="brand-mark"><BrandMarkIcon /></span>
            <span className="brand-name">li</span>
            <span className="brand-version">v{SITE.version}</span>
          </Link>

          <nav className="top-nav" aria-label={ui.docs}>
            {navItems.map((item) => (
              <Link
                key={item.key}
                href={item.href}
                className={`top-nav-link${activeGroup === item.key ? " active" : ""}`}
              >
                {item.label}
              </Link>
            ))}
          </nav>

          <div className="header-actions">
            <button
              type="button"
              className="search-trigger"
              onClick={() => setSearchOpen(true)}
              aria-label={ui.search.label}
            >
              <SearchIcon />
              <span className="search-trigger-text">{ui.search.button}</span>
              <kbd className="search-shortcut">Ctrl K</kbd>
            </button>

            <Link
              href={switchHref}
              className="lang-switch"
              aria-label={ui.language}
              title={ui.language}
            >
              <GlobeIcon />
              <span>{locale === "en" ? "中文" : "EN"}</span>
            </Link>

            <ThemeToggle lightLabel={ui.theme.light} darkLabel={ui.theme.dark} />

            <a
              href={SITE.github}
              className="icon-button github-link"
              aria-label="GitHub"
              title="GitHub"
              target="_blank"
              rel="noreferrer"
            >
              <GithubIcon />
            </a>

            <button
              type="button"
              className="icon-button mobile-menu-button"
              aria-label={menuOpen ? ui.close : ui.menuLabel}
              aria-expanded={menuOpen}
              onClick={() => setMenuOpen((open) => !open)}
            >
              {menuOpen ? <CloseIcon /> : <MenuIcon />}
            </button>
          </div>
        </div>

        {menuOpen ? (
          <nav className="mobile-nav" aria-label={ui.docs}>
            {navItems.map((item) => (
              <Link
                key={item.key}
                href={item.href}
                className={`mobile-nav-link${activeGroup === item.key ? " active" : ""}`}
              >
                {item.label}
              </Link>
            ))}
            <Link href={routeFor(locale, "")} className="mobile-nav-link">
              {ui.docs}
            </Link>
            <a
              href={SITE.github}
              className="mobile-nav-link"
              target="_blank"
              rel="noreferrer"
            >
              GitHub
            </a>
          </nav>
        ) : null}
      </header>

      <SearchDialog
        open={searchOpen}
        onClose={() => setSearchOpen(false)}
        locale={locale}
        entries={search}
      />
    </>
  );
}
