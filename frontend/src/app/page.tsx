"use client"

import { useState } from "react"

export default function HomePage() {
  const [count, setCount] = useState<number>(0);

  return (
        <main className="p-8">
            <h1 className="text-2xl font-semibold">
                Image Library
            </h1>

            <button
                className="mt-4 rounded-lg bg-blue-600 px-4 py-2 text-white"
                onClick={() => setCount(count + 1)}
            >
                test: {count}
            </button>
        </main>
    );
}