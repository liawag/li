import Link from "next/link";

export default function NotFound() {
  return (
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
  );
}
