"use client"

import Link from "next/link";

export default function LibraryPage() {

  return (
        <main className="p-8">
            <h1 className="text-2xl font-semibold">
                this is the library page
            </h1>

            <br />

            <div className="flex flex-row gap-4">

                <Link
                    href="/"
                    className="rounded-lg bg-emerald-800 px-4 py-2 text-white"
                >
                    go back
                </Link>

                <Link
                    href="/editor"
                    className="rounded-lg bg-emerald-800 px-4 py-2 text-white"
                >
                    Open Editor
                </Link>

            </div>
        </main>
    );
}