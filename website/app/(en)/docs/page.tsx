import type { Metadata } from "next";
import DocPage, { docMetadata } from "@/components/DocPage";

export async function generateMetadata(): Promise<Metadata> {
  return docMetadata("en", "");
}

export default function Page() {
  return <DocPage locale="en" slug="" />;
}
