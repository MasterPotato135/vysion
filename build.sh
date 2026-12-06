#!/usr/bin/env sh
# Gera os executáveis do Vysion para Windows x86-64 em bin/:
#   bin/vysionc.exe  compilador: .vy -> .vys (bytecode)
#   bin/vysion.exe   linker:     .vys -> .exe (PE32+)
#
# Requer o cross compiler MinGW-w64 (no Debian/Ubuntu: apt install g++-mingw-w64-x86-64-posix).
# Execute a partir da raiz do repositório (a pasta que contém vysion/, vysionc/ e gen/).
set -e

CXX="${CXX:-x86_64-w64-mingw32-g++}"
OUT_DIR="${OUT_DIR:-bin}"
FLAGS="-std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -static -static-libgcc -static-libstdc++ -I . -I vysion -I vysionc"

# Código do front-end e do bytegen (compartilhado pelos dois executáveis).
CORE=$(ls vysionc/*/*.cpp | grep -v '/tests/' | grep -v '/cli/')
# Código do linker (Windows x86-64).
LINKER=$(ls vysion/linker/*.cpp vysion/linker/arch/x86_64/*.cpp vysion/linker/os/windows/*.cpp)

mkdir -p "$OUT_DIR"

echo "[1/2] vysionc.exe"
$CXX $FLAGS vysionc/cli/vysionc_main.cpp $CORE -o "$OUT_DIR/vysionc.exe"

echo "[2/2] vysion.exe"
$CXX $FLAGS vysion/cli/vysion_main.cpp $LINKER $CORE -o "$OUT_DIR/vysion.exe"

echo "OK: $OUT_DIR/vysionc.exe e $OUT_DIR/vysion.exe"
