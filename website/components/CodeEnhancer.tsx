"use client";

import { useEffect } from "react";
import { copyText } from "@/lib/clipboard";

interface CodeEnhancerProps {
  pageKey: string;
  copyLabel: string;
  copiedLabel: string;
}

export default function CodeEnhancer({
  pageKey,
  copyLabel,
  copiedLabel,
}: CodeEnhancerProps) {
  useEffect(() => {
    const blocks = Array.from(document.querySelectorAll<HTMLPreElement>(".prose pre"));
    const cleanups: (() => void)[] = [];

    for (const pre of blocks) {
      if (pre.querySelector(".code-copy")) continue;
      const button = document.createElement("button");
      button.type = "button";
      button.className = "code-copy";
      button.setAttribute("aria-label", copyLabel);
      button.textContent = copyLabel;
      const onClick = async () => {
        const code = pre.querySelector("code");
        const text = (code ?? pre).textContent ?? "";
        const ok = await copyText(text.replace(/\n$/, ""));
        if (!ok) return;
        button.textContent = copiedLabel;
        button.classList.add("copied");
        setTimeout(() => {
          button.textContent = copyLabel;
          button.classList.remove("copied");
        }, 1600);
      };
      button.addEventListener("click", onClick);
      pre.appendChild(button);
      cleanups.push(() => {
        button.removeEventListener("click", onClick);
        button.remove();
      });
    }

    return () => {
      for (const cleanup of cleanups) cleanup();
    };
  }, [pageKey, copyLabel, copiedLabel]);

  return null;
}
