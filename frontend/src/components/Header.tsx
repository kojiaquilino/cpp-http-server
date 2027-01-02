import { Image, Upload, PanelLeft } from "lucide-react"
import Link from "next/link";

export default function Header({ onToggle }: {
    onToggle: () => void;
}) {


    return (
        <div className="flex items-center justify-between p-2 border-b border-box bg-transparent border-transparent">
            <h1 className="flex items-center gap-2 text-xl font-semibold text-white">
                <button onClick={onToggle}>
                    <PanelLeft size={20} strokeWidth={1.5} className="text-gray-600 mr-10"/>
                </button>
                <Link
                    href={"/"}
                    className="flex gap-1 items-center"
                >
                    <Image size={30} strokeWidth={1.5} />
                    Image Library
                </Link>
                </h1>
            <button className="flex items-center gap-1.5 p-1.5 px-3 bg-emerald-300 text-zinc-950 hover:border-emerald-300 rounded-lg">
                <Upload size={18} strokeWidth={1.5} />
                Upload
            </button>
        </div>
    )
}