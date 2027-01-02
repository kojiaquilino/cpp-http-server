"use client"

import { Search, X } from "lucide-react";
import { useState } from "react";


export default function LibraryPage() {
    const [query, setQuery] = useState("");

    
  return (
        <main className="flex flex-col gap-4 p-4">
            <form className="flex items-center gap-3 rounded-full border border-outline bg-background p-2 focus-within:border-accent">
                <Search size={20} className="ml-0.5 text-muted" />
                <input
                    type="search"
                    value={query}
                    onChange={(e) => setQuery(e.target.value)}
                    placeholder="Describe an image..."
                    className="flex-1 bg-transparent outline-none placeholder:text-muted
                            [&::-webkit-search-cancel-button]:appearance-none"
                />
                {query.length > 0 && (
                    <button
                        type="button"
                        onClick={() => setQuery("")}
                    >
                        <X size={16}/>
                    </button>
                )}
                <button
                    type="submit"
                    className="rounded-full bg-accent px-3 py-1 text-background hover:bg-accent-hover"
                >
                    Search
                </button>
            </form>

            {/* Searched content */}
            <span className="flex justify-between items-center">
                <h1 className="text-xl font-bold tracking-normal">Closest matches</h1>
                <p className="text-muted text-sm">-- results</p>
            </span>
            <div className="grid grid-cols-[repeat(auto-fill, minmax(200px, 1fr))] gap-4">
                {/** images here */}
                placeholder image text
            </div>

        </main>
    );
}