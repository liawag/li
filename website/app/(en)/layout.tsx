import type { Metadata, Viewport } from "next";
import type { ReactNode } from "react";
import "../globals.css";
import { BASE_PATH } from "@/lib/base";

export const metadata: Metadata = {
  title: {
    default: "li — Everything is self-built",
    template: "%s · li",
  },
  description:
    "li is a self-built compiler and toolchain for a statically typed, bilingual programming language, with its own front end, IR, optimizer, native backends, linker, runtime, and package tools.",
  icons: {
    icon: `${BASE_PATH}/icon.svg`,
  },
};

export const viewport: Viewport = {
  width: "device-width",
  initialScale: 1,
  themeColor: [
    { media: "(prefers-color-scheme: light)", color: "#ffffff" },
    { media: "(prefers-color-scheme: dark)", color: "#0b0d12" },
  ],
};

const themeScript = `(function(){try{var t=localStorage.getItem('li-theme');if(!t){t=window.matchMedia('(prefers-color-scheme: dark)').matches?'dark':'light'}document.documentElement.dataset.theme=t;document.documentElement.style.colorScheme=t}catch(e){}})();`;

export default function RootLayout({ children }: { children: ReactNode }) {
  return (
    <html lang="en" suppressHydrationWarning>
      <head>
        <script dangerouslySetInnerHTML={{ __html: themeScript }} />
      </head>
      <body>{children}</body>
    </html>
  );
}
