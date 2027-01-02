import Link from "next/link";
import { Home } from "lucide-react";
import { Library } from "lucide-react";
import { Edit } from "lucide-react";

export default function Sidebar({ expanded } : {
    expanded: boolean;
}) {
    return (
        <div className="flex flex-col items-center gap-1
                        [&>a]:flex 
                        [&>a]:gap-1 
                        [&>a]:w-full 
                        [&>a]:flex-start
                        [&>a]:items-center
                        [&>a]:py-2
                        [&>a]:pl-4
                        [&>a]:rounded-r-full
                        [&>a]:hover:bg-outline
                        [&>a]:transition-colors
                        [&>a]:duration-150"
        >
            <Link
                href={"/"}
            >
                <Home strokeWidth={1.5} />
                {expanded && "home"}
            </Link>
            <Link
                href={"/library"}
            >
                <Library strokeWidth={1.5} />
                {expanded && "library"}
            </Link>
            <Link
                href={"/editor"}
            >
                <Edit strokeWidth={1.5} />
                {expanded && "editor"}
            </Link>

            <hr className={`my-2 border-zinc-500 ${expanded ? "w-[85%]" : "w-[65%]"}`}/>
        </div>
    );
}