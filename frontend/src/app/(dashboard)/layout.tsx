"use client"

import { useState } from "react";
import Header from "@/components/Header"
import Sidebar from "@/components/Sidebar";

export default function DashboardLayout({
    children
}: {
    children: React.ReactNode;
}) {
    const [expanded, setExpanded] = useState(true);

    return (
        <div className="flex flex-col h-dvh">
            <Header onToggle={() => setExpanded(prev => !prev)} />
            <div className="flex flex-1 gap-1.5">
                <aside className={`bg-transparent shrink-0 overflow-hidden transition-[width] duration-100 ${expanded ? "w-sidebar" : "w-14"}`}>
                    <Sidebar expanded={expanded}/>
                </aside>
                <main className="flex-1 bg-surface rounded-l-2xl">
                    {children}
                </main>
            </div>
            
        </div>
    );
}