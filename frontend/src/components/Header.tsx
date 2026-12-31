export default function Header(){
    return (
        <div className="flex items-center justify-between p-4 border-b border-box bg-white">
            <h1 className="text-xl font-semibold text-black">Image Library</h1>
            <button className="bg-emerald-800 hover:bg-emerald-900 p-2 px-4 rounded-lg">+ Upload</button>
        </div>
    )
}