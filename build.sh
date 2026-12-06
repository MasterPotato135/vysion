#!/usr/bin/env sh
# Builds the Vysion Windows x86-64 executables into bin/:
#   bin/vysionc.exe  compiler: .vy -> .vys (bytecode)
#   bin/vysion.exe   linker:   .vys -> .exe (PE32+)
#
# Requires the MinGW-w64 cross compiler (Debian/Ubuntu: apt install g++-mingw-w64-x86-64-posix).
# Run from the repository root (the folder that contains vysion/, vysionc/ and gen/).
set -e

CXX="${CXX:-x86_64-w64-mingw32-g++}"
OUT_DIR="${OUT_DIR:-bin}"
FLAGS="-std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -static -static-libgcc -static-libstdc++ -I . -I vysion -I vysionc"

# Front-end and bytegen sources (shared by both executables).
CORE=$(ls vysionc/*/*.cpp | grep -v '/tests/' | grep -v '/cli/')
# Linker sources (Windows x86-64).
LINKER=$(ls vysion/linker/*.cpp vysion/linker/arch/x86_64/*.cpp vysion/linker/os/windows/*.cpp)

mkdir -p "$OUT_DIR"

echo "[1/2] vysionc.exe"
$CXX $FLAGS vysionc/cli/vysionc_main.cpp $CORE -o "$OUT_DIR/vysionc.exe"

echo "[2/2] vysion.exe"
$CXX $FLAGS vysion/cli/vysion_main.cpp $LINKER $CORE -o "$OUT_DIR/vysion.exe"

echo "OK: $OUT_DIR/vysionc.exe e $OUT_DIR/vysion.exe"
