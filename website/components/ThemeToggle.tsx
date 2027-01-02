"use client";

import { useEffect, useState } from "react";
import { MoonIcon, SunIcon } from "./Icons";

interface ThemeToggleProps {
  lightLabel: string;
  darkLabel: string;
}

type Theme = "light" | "dark";

export default function ThemeToggle({ lightLabel, darkLabel }: ThemeToggleProps) {
  const [theme, setTheme] = useState<Theme | null>(null);

  useEffect(() => {
    const current = document.documentElement.dataset.theme;
    setTheme(current === "dark" ? "dark" : "light");
  }, []);

  function toggle() {
    const next: Theme = theme === "dark" ? "light" : "dark";
    document.documentElement.dataset.theme = next;
    document.documentElement.style.colorScheme = next;
    try {
      window.localStorage.setItem("li-theme", next);
    } catch {
      // Storage can be unavailable in private contexts; the theme still applies.
    }
    setTheme(next);
  }

  const label = theme === "dark" ? lightLabel : darkLabel;
  return (
    <button
      type="button"
      className="icon-button"
      onClick={toggle}
      aria-label={label}
      title={label}
    >
      {theme === "dark" ? <SunIcon /> : <MoonIcon />}
    </button>
  );
}
