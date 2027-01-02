"use client"

import Link from "next/link";

export default function HomePage() {

  return (
        <main className="p-8">
            <h1 className="text-2xl font-semibold">
                this is the landing page
            </h1>

            <br />

            <Link
              href="/library"
              className="rounded-button bg-accent px-4 py-2 text-background hover:bg-accent-hover"
            >
              Open Library
            </Link>
        </main>
    );
}