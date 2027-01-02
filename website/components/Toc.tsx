"use client";

import { useEffect, useState } from "react";
import type { TocItem } from "@/lib/nav";

interface TocProps {
  items: TocItem[];
  label: string;
}

export default function Toc({ items, label }: TocProps) {
  const [active, setActive] = useState(items[0]?.id ?? "");

  useEffect(() => {
    if (items.length === 0) return;
    const onScroll = () => {
      let current = items[0]?.id ?? "";
      for (const item of items) {
        const element = document.getElementById(item.id);
        if (element && element.getBoundingClientRect().top <= 140) {
          current = item.id;
        }
      }
      setActive(current);
    };
    onScroll();
    window.addEventListener("scroll", onScroll, { passive: true });
    window.addEventListener("resize", onScroll);
    return () => {
      window.removeEventListener("scroll", onScroll);
      window.removeEventListener("resize", onScroll);
    };
  }, [items]);

  if (items.length === 0) return null;

  return (
    <div className="toc-inner">
      <div className="toc-title">{label}</div>
      <ul className="toc-list">
        {items.map((item) => (
          <li key={item.id} className={`toc-item depth-${item.depth}`}>
            <a
              href={`#${item.id}`}
              className={active === item.id ? "active" : undefined}
            >
              {item.text}
            </a>
          </li>
        ))}
      </ul>
    </div>
  );
}
