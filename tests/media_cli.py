"""Exercise the normal media_demo entry point with small deterministic PNGs."""

import pathlib
import struct
import subprocess
import sys
import tempfile
import zlib


def png_bytes(width, height, color_type, pixels):
    channels = {0: 1, 2: 3, 6: 4}[color_type]
    stride = width * channels

    def chunk(kind, data):
        return (struct.pack(">I", len(data)) + kind + data
                + struct.pack(">I", zlib.crc32(kind + data)))

    rows = b"".join(b"\0" + pixels[start:start + stride]
                    for start in range(0, stride * height, stride))
    return (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, color_type, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows))
            + chunk(b"IEND", b""))


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def main():
    executable = sys.argv[1]

    def run(*args, success=True, error=None):
        result = subprocess.run([executable, *map(str, args)], capture_output=True, text=True)
        require((result.returncode == 0) == success,
                f"Unexpected exit status for {args}: {result.stderr}")
        if error:
            require(error in result.stderr, f"Incorrect diagnostic for {args}: {result.stderr}")
        return result

    for flag in ("--help", "-h"):
        require("Usage:" in run(flag).stdout, "Help text missing")
    run(success=False)
    run("only-input.png", success=False)

    with tempfile.TemporaryDirectory() as directory:
        root = pathlib.Path(directory)
        source = root / "color input.png"
        gray = root / "gray input.png"
        output = root / "processed output.png"
        expected = root / "expected.png"
        fixture = root / "fixture.png"
        source.write_bytes(png_bytes(3, 1, 2, bytes([255, 0, 0, 0, 255, 0, 0, 0, 255])))
        gray.write_bytes(png_bytes(3, 1, 0, bytes([76, 150, 29])))

        # Encode reference pixels with the same PNG writer to compare output files exactly.
        run(gray, expected)
        run(source, output, "--grayscale")
        require(output.read_bytes() == expected.read_bytes(), "CLI grayscale output changed")
        run(gray, output, "--grayscale")
        require(output.read_bytes() == expected.read_bytes(), "Gray8 grayscale pass-through changed")
        result = run(gray, output)
        require(output.read_bytes() == expected.read_bytes(), "Copy output changed")
        require("Format: Gray8" in result.stdout and "Width: 3" in result.stdout,
                "Copy metadata changed")

        grid = root / "grid.png"
        grid.write_bytes(png_bytes(3, 2, 0, bytes([0, 10, 50, 100, 150, 200])))
        for arguments, pixels in (
            (["--threshold", "100"], [0, 0, 0, 255, 255, 255]),
            (["--box-blur"], [41, 63, 86, 79, 107, 134]),
            (["--gaussian-blur", "1", "1.0"], [33, 54, 79, 83, 114, 146]),
            (["--sobel"], [255] * 6),
            (["--box-blur", "--threshold", "+100"], [0, 0, 0, 0, 255, 255]),
            (["--threshold", "100", "--box-blur"], [85, 85, 85, 170, 170, 170]),
        ):
            fixture.write_bytes(png_bytes(3, 2, 0, bytes(pixels)))
            run(fixture, expected)
            run(grid, output, *arguments)
            require(output.read_bytes() == expected.read_bytes(), f"Output changed for {arguments}")

        run(source, output, "--grayscale", "--gaussian-blur", "3", "1.0", "--sobel")
        sentinel = output.read_bytes()
        for args, error in (
            (["--unknown"], "Unsupported argument"),
            (["--threshold"], "requires a grayscale cutoff"),
            (["--threshold", "256"], "Cutoff must be an integer"),
            (["--threshold", "5x"], "Cutoff must be an integer"),
            (["--gaussian-blur"], "requires a supplied radius and sigma"),
            (["--gaussian-blur", "1"], "requires a supplied radius and sigma"),
            (["--gaussian-blur", "-1", "1.0"], "radius must be a nonnegative"),
            (["--gaussian-blur", "1", "nan"], "sigma must be positive and finite"),
        ):
            run(gray, output, *args, success=False, error=error)
            require(output.read_bytes() == sentinel, "Failed operation modified the output file")

        run(source, output, "--sobel", success=False, error="Sobel edge detection only supports grayscale")
        run(root / "missing.png", output, "--unknown", success=False, error="Failed to load image")
        run(gray, root / "missing" / "out.png", success=False, error="Failed to save image")
        alpha = root / "alpha.png"
        alpha.write_bytes(png_bytes(1, 1, 6, bytes([1, 2, 3, 4])))
        run(alpha, output, success=False, error="Images with alpha channels are not supported")

    print("CLI regression tests passed.")


if __name__ == "__main__":
    main()
