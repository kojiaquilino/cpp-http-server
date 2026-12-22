#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")"

# Keep each configuration in a separate CMake directory.
configuration="${1:-Debug}"
case "$configuration" in
    Debug|Release|RelWithDebInfo|MinSizeRel) ;;
    *) echo "Usage: bash build.sh [Debug|Release|RelWithDebInfo|MinSizeRel]" >&2
       exit 1 ;;
esac

build_dir="build/macos/$configuration"
cmake -S . -B "$build_dir" -G "Unix Makefiles" \
    -DCMAKE_BUILD_TYPE="$configuration" \
    -DCMAKE_CXX_COMPILER=clang++

cmake --build "$build_dir" --parallel 2
