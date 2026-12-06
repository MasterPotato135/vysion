#!/usr/bin/env sh
# Builds the linker smoke test on the host and checks the generated PE with LIEF.
# Run from the repository root that contains vysion/, vysionc/ and gen/.
set -e
OUT_DIR="${OUT_DIR:-build/linker}"
mkdir -p "$OUT_DIR"

SOURCES="$(ls vysion/linker/*.cpp vysion/linker/arch/x86_64/*.cpp vysion/linker/os/windows/*.cpp) \
vysionc/bytegen/instructions.cpp vysionc/bytegen/registers.cpp vysionc/bytegen/sections.cpp \
vysionc/bytegen/diagnostics.cpp vysionc/builtins/syscalls.cpp vysionc/bytegen/labels.cpp"

g++ -std=c++17 -Wall -Wextra -Wno-unused-parameter -I . -I vysion -I vysionc \
    vysion/linker/tests/smoke_test.cpp $SOURCES -o "$OUT_DIR/smoke_test"

"$OUT_DIR/smoke_test" "$OUT_DIR/smoke.exe"

python3 - "$OUT_DIR/smoke.exe" << 'PY'
import sys, lief
pe = lief.PE.parse(sys.argv[1])
assert pe.optional_header.magic == lief.PE.PE_TYPE.PE32_PLUS, "not a PE32+ (64-bit) image"
assert pe.header.machine == lief.PE.Header.MACHINE_TYPES.AMD64, "not x86-64"
print("OK: PE32+ x86-64, entry RVA", hex(pe.optional_header.addressof_entrypoint))
PY
