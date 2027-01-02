import type { Metadata } from "next";
import HomePage from "@/components/HomePage";

export const metadata: Metadata = {
  title: "li — 全链路自研的编译器与工具链",
  description:
    "li 是面向静态类型双语编程语言的自研编译器与工具链，前端、IR、优化器、原生后端、链接器、运行时与包管理均在本仓库实现。",
};

export default function Page() {
  return <HomePage locale="zh" />;
}
