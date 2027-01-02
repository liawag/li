import type { Metadata } from "next";
import DocPage, { docMetadata } from "@/components/DocPage";
import { PAGES } from "@/lib/nav";

export const dynamicParams = false;

export function generateStaticParams() {
  return PAGES.filter((page) => page.slug).map((page) => ({
    slug: page.slug.split("/"),
  }));
}

interface PageProps {
  params: Promise<{ slug: string[] }>;
}

export async function generateMetadata({ params }: PageProps): Promise<Metadata> {
  const { slug } = await params;
  return docMetadata("en", slug.join("/"));
}

export default async function Page({ params }: PageProps) {
  const { slug } = await params;
  return <DocPage locale="en" slug={slug.join("/")} />;
}
