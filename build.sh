#!/usr/bin/env bash
# Builds KidKeyboardLock.exe with the MinGW-w64 cross-compiler (Linux or WSL),
# and optionally the Microsoft Store package.
#
#   sudo apt install gcc-mingw-w64-x86-64
#   ./build.sh            # -> build/KidKeyboardLock.exe
#   ./build.sh --msix     # also -> build/KidKeyboardLock_<version>_x64.msix (unsigned, for Store upload)
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build

x86_64-w64-mingw32-windres src/app.rc -O coff -o build/app.res.o
x86_64-w64-mingw32-gcc -std=c11 -O2 -Wall -Wextra -municode -mwindows -s -static \
    src/main.c build/app.res.o -o build/KidKeyboardLock.exe \
    -luser32 -lgdi32 -lshell32
echo "built build/KidKeyboardLock.exe"

if [[ "${1:-}" == "--msix" ]]; then
    version=$(sed -n 's/.*Version="\([0-9.]*\)".*/\1/p' store/AppxManifest.xml | head -1)
    rm -rf build/msix
    mkdir -p build/msix/Assets
    cp store/AppxManifest.xml build/msix/
    cp store/Assets/*.png build/msix/Assets/
    cp build/KidKeyboardLock.exe build/msix/
    python3 tools/pack_msix.py build/msix "build/KidKeyboardLock_${version}_x64.msix"
fi
