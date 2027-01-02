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
                        [&>a]:w-[95%] 
                        [&>a]:justify-center
                        [&>a]:items-center
                        [&>a]:py-2
                        [&>a]:rounded-full
                        [&>a]:hover:bg-gray-600
                        [&>a]:transition-colors
                        [&>a]:duration-150
                        ">
            <Link
                href={"/"}
            >
                <Home />
                {expanded && "home"}
            </Link>
            <Link
                href={"/library"}
            >
                <Library />
                {expanded && "library"}
            </Link>
            <Link
                href={"/editor"}
            >
                <Edit />
                {expanded && "editor"}
            </Link>
        </div>
    );
}