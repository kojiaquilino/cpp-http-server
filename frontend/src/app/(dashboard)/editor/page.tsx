"use client"

import Link from "next/link";

export default function EditorPage() {

  return (
        <main className="p-8">
            <h1 className="text-2xl font-semibold">
                this is the editor page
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
                    href="/library"
                    className="rounded-lg bg-emerald-800 px-4 py-2 text-white"
                >
                    Open library
                </Link>

            </div>
        </main>
    );
}