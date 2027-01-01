#!/bin/bash
# Builds the PC version in MSYS2's UCRT64 shell; build-windows.bat starts it.
set -e
cd "$(dirname "$0")/../.."
P=$MINGW_PACKAGE_PREFIX
[ -n "$P" ] || { echo "Run this from the MSYS2 UCRT64 window."; exit 1; }
pacman -S --needed --noconfirm "$P-gcc" "$P-cmake" "$P-ninja" "$P-SDL2"
cmake -S . -B build-windows -G Ninja -DCMAKE_BUILD_TYPE=Release -DPM2X_ENABLE_MT32EMU=OFF \
  -DCMAKE_EXE_LINKER_FLAGS="-static-libgcc -static-libstdc++"
cmake --build build-windows
mkdir -p dist-windows/game
cp build-windows/pm2x.exe README.md LICENSE THIRD_PARTY_NOTICES.md dist-windows/
# The libraries it needs, so that the folder works on its own. MSYS2's SDL2.dll
# only passes everything on to SDL3.dll, which it looks for when it starts.
needs() { ldd "$1" | awk -v home="$MINGW_PREFIX/" 'index($3, home) == 1 { print $3 }'; }
{ needs build-windows/pm2x.exe
  SDL3="$MINGW_PREFIX/bin/SDL3.dll"
  if [ -f "$SDL3" ]; then echo "$SDL3"; needs "$SDL3"; fi; } | sort -u |
  while read -r dll; do cp "$dll" dist-windows/; done
ls dist-windows
