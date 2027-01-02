import type { Metadata } from "next";
import Link from "next/link";
import "./globals.css";

export const metadata: Metadata = {
  title: "Page not found · li",
};

const themeScript = `(function(){try{var t=localStorage.getItem('li-theme');if(!t){t=window.matchMedia('(prefers-color-scheme: dark)').matches?'dark':'light'}document.documentElement.dataset.theme=t;document.documentElement.style.colorScheme=t}catch(e){}})();`;

export default function GlobalNotFound() {
  return (
    <html lang="en" suppressHydrationWarning>
      <head>
        <script dangerouslySetInnerHTML={{ __html: themeScript }} />
      </head>
      <body>
        <main className="not-found">
          <div className="not-found-card">
            <span className="not-found-code">404</span>
            <h1>Page not found</h1>
            <p>
              This page does not exist in the English or Chinese documentation.
              Return to the documentation overview to continue reading.
            </p>
            <div className="not-found-actions">
              <Link className="button primary" href="/docs/">
                English documentation
              </Link>
              <Link className="button secondary" href="/zh/docs/">
                中文文档
              </Link>
            </div>
          </div>
        </main>
      </body>
    </html>
  );
}
