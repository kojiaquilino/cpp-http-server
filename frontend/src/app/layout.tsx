import type { Metadata } from "next";
import Header from "@/components/Header"
import "./globals.css";

export const metadata: Metadata = {
  title: "Media Library",
  description: "GPU-accelerated image search and processing ",
};

export default function RootLayout({
  children
}: {
  children: React.ReactNode
}) {
  return (
    <html lang="en">
      <body className="min-h-full flex flex-col bg-background tracking-tight">
        {children}
      </body>
    </html>
  );
}
