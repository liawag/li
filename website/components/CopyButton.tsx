"use client";

import { useEffect, useRef, useState } from "react";
import { CheckIcon, CopyIcon } from "./Icons";
import { copyText } from "@/lib/clipboard";

interface CopyButtonProps {
  text: string;
  copyLabel: string;
  copiedLabel: string;
  className?: string;
  showText?: boolean;
}

export default function CopyButton({
  text,
  copyLabel,
  copiedLabel,
  className,
  showText = false,
}: CopyButtonProps) {
  const [copied, setCopied] = useState(false);
  const timer = useRef<ReturnType<typeof setTimeout> | null>(null);

  useEffect(() => {
    return () => {
      if (timer.current) clearTimeout(timer.current);
    };
  }, []);

  async function handleCopy() {
    const ok = await copyText(text);
    if (!ok) return;
    setCopied(true);
    if (timer.current) clearTimeout(timer.current);
    timer.current = setTimeout(() => setCopied(false), 1800);
  }

  return (
    <button
      type="button"
      className={`copy-button${className ? ` ${className}` : ""}`}
      onClick={handleCopy}
      aria-label={copied ? copiedLabel : copyLabel}
      title={copied ? copiedLabel : copyLabel}
    >
      {copied ? <CheckIcon /> : <CopyIcon />}
      {showText ? <span>{copied ? copiedLabel : copyLabel}</span> : null}
    </button>
  );
}
