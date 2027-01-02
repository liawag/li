import type { Metadata, Viewport } from "next";
import type { ReactNode } from "react";
import "../globals.css";
import { BASE_PATH } from "@/lib/base";

export const metadata: Metadata = {
  title: {
    default: "li — 全链路自研的编译器与工具链",
    template: "%s · li",
  },
  description:
    "li 是面向静态类型双语编程语言的自研编译器与工具链，前端、IR、优化器、原生后端、链接器、运行时与包管理均在本仓库实现。",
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
    <html lang="zh-CN" suppressHydrationWarning>
      <head>
        <script dangerouslySetInnerHTML={{ __html: themeScript }} />
      </head>
      <body>{children}</body>
    </html>
  );
}
