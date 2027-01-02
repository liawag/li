import type { Metadata } from "next";
import DocPage, { docMetadata } from "@/components/DocPage";

export async function generateMetadata(): Promise<Metadata> {
  return docMetadata("zh", "");
}

export default function Page() {
  return <DocPage locale="zh" slug="" />;
}
