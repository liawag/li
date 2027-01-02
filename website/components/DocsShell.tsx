"use client";

import Link from "next/link";
import { useEffect, useState, type ReactNode } from "react";
import {
  GROUPS,
  PAGES,
  UI,
  groupLabel,
  routeFor,
  type GroupId,
  type Locale,
  type TocItem,
} from "@/lib/nav";
import { ChevronRightIcon, CloseIcon, MenuIcon } from "./Icons";
import Toc from "./Toc";

interface DocsShellProps {
  locale: Locale;
  slug: string;
  toc: TocItem[];
  children: ReactNode;
}

export default function DocsShell({
  locale,
  slug,
  toc,
  children,
}: DocsShellProps) {
  const ui = UI[locale];
  const [sidebarOpen, setSidebarOpen] = useState(false);
  const [collapsed, setCollapsed] = useState<Set<GroupId>>(new Set());

  useEffect(() => {
    setSidebarOpen(false);
  }, [slug]);

  function toggleGroup(id: GroupId) {
    setCollapsed((current) => {
      const next = new Set(current);
      if (next.has(id)) next.delete(id);
      else next.add(id);
      return next;
    });
  }

  return (
    <div className="docs-shell">
      <button
        type="button"
        className={`sidebar-backdrop${sidebarOpen ? " open" : ""}`}
        aria-label={ui.close}
        onClick={() => setSidebarOpen(false)}
      />
      <aside className={`docs-sidebar${sidebarOpen ? " open" : ""}`}>
        <div className="sidebar-mobile-head">
          <span>{ui.docs}</span>
          <button
            type="button"
            className="icon-button"
            onClick={() => setSidebarOpen(false)}
            aria-label={ui.close}
          >
            <CloseIcon />
          </button>
        </div>
        <nav className="sidebar-nav" aria-label={ui.docs}>
          {GROUPS.map((group) => {
            const pages = PAGES.filter((page) => page.group === group.id);
            const isCollapsed = collapsed.has(group.id);
            const hasActive = pages.some((page) => page.slug === slug);
            return (
              <div className="sidebar-group" key={group.id}>
                <button
                  type="button"
                  className={`sidebar-group-title${hasActive ? " has-active" : ""}`}
                  onClick={() => toggleGroup(group.id)}
                  aria-expanded={!isCollapsed}
                >
                  <span>{group.label[locale]}</span>
                  <ChevronRightIcon
                    className={`sidebar-chevron${isCollapsed ? "" : " open"}`}
                  />
                </button>
                {!isCollapsed ? (
                  <ul className="sidebar-links">
                    {pages.map((page) => (
                      <li key={page.slug}>
                        <Link
                          href={routeFor(locale, page.slug)}
                          className={`sidebar-link${page.slug === slug ? " active" : ""}`}
                          aria-current={page.slug === slug ? "page" : undefined}
                        >
                          {page.label[locale]}
                        </Link>
                      </li>
                    ))}
                  </ul>
                ) : null}
              </div>
            );
          })}
        </nav>
      </aside>

      <div className="docs-main">
        <div className="docs-mobile-toolbar">
          <button
            type="button"
            className="mobile-sidebar-button"
            onClick={() => setSidebarOpen(true)}
            aria-label={ui.menuLabel}
          >
            <MenuIcon />
            <span>{ui.menu}</span>
          </button>
          <span className="mobile-toolbar-section">{groupLabel(locale, PAGES.find((page) => page.slug === slug)?.group ?? "guide")}</span>
        </div>
        <div className="docs-grid">
          <main className="docs-content">{children}</main>
          <aside className="docs-toc" aria-label={ui.toc}>
            <Toc items={toc} label={ui.toc} />
          </aside>
        </div>
      </div>
    </div>
  );
}
