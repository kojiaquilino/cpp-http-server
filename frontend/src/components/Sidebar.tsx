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
                        [&>a]:pl-5
                        [&>a]:mr-2
                        [&>a]:rounded-r-full
                        [&>a]:hover:bg-border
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