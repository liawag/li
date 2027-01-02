"use client";

import Link from "next/link";
import { useEffect, useMemo, useRef, useState } from "react";
import { UI, type Locale, type SearchEntry } from "@/lib/nav";
import { CloseIcon, SearchIcon } from "./Icons";

interface SearchDialogProps {
  open: boolean;
  onClose: () => void;
  locale: Locale;
  entries: SearchEntry[];
}

export default function SearchDialog({
  open,
  onClose,
  locale,
  entries,
}: SearchDialogProps) {
  const ui = UI[locale];
  const [query, setQuery] = useState("");
  const inputRef = useRef<HTMLInputElement>(null);

  useEffect(() => {
    if (!open) return;
    const previous = document.body.style.overflow;
    document.body.style.overflow = "hidden";
    const focusTimer = window.setTimeout(() => inputRef.current?.focus(), 20);
    const onKey = (event: KeyboardEvent) => {
      if (event.key === "Escape") onClose();
    };
    window.addEventListener("keydown", onKey);
    return () => {
      window.clearTimeout(focusTimer);
      window.removeEventListener("keydown", onKey);
      document.body.style.overflow = previous;
    };
  }, [open, onClose]);

  const results = useMemo(() => {
    const q = query.trim().toLowerCase();
    if (!q) return entries.slice(0, 8);
    const matched = entries.filter((entry) => {
      const haystack = [
        entry.title,
        entry.section,
        entry.description,
        ...entry.headings.map((heading) => heading.text),
      ]
        .join(" ")
        .toLowerCase();
      return q.split(/\s+/).every((token) => haystack.includes(token));
    });
    return matched.slice(0, 10);
  }, [entries, query]);

  if (!open) return null;

  return (
    <div className="search-overlay" role="presentation" onMouseDown={onClose}>
      <div
        className="search-dialog"
        role="dialog"
        aria-modal="true"
        aria-label={ui.search.label}
        onMouseDown={(event) => event.stopPropagation()}
      >
        <div className="search-input-row">
          <SearchIcon className="search-input-icon" />
          <input
            ref={inputRef}
            type="text"
            inputMode="search"
            value={query}
            onChange={(event) => setQuery(event.target.value)}
            placeholder={ui.search.placeholder}
            aria-label={ui.search.label}
            autoComplete="off"
            spellCheck={false}
          />
          <button
            type="button"
            className="search-close"
            onClick={onClose}
            aria-label={ui.close}
          >
            <CloseIcon />
          </button>
        </div>
        <div className="search-meta">
          <span>{query.trim() ? ui.search.results(results.length) : ui.search.hint}</span>
          <kbd>Esc</kbd>
        </div>
        <div className="search-results">
          {results.length === 0 ? (
            <div className="search-empty">{ui.search.empty}</div>
          ) : (
            results.map((entry) => (
              <Link
                key={entry.href}
                href={entry.href}
                className="search-result"
                onClick={onClose}
              >
                <span className="search-result-section">{entry.section}</span>
                <span className="search-result-title">{entry.title}</span>
                {entry.description ? (
                  <span className="search-result-desc">{entry.description}</span>
                ) : null}
              </Link>
            ))
          )}
        </div>
      </div>
    </div>
  );
}
