#!/usr/bin/env sh
# Checks the machine code of floating comparisons. The assembler is driven directly with the same
# instruction shapes that Lowering::Emit_Float_Compare emits, and objdump decodes the bytes.
# Usage (from the repository root): sh vysion/linker/tests/float_compare_encoding_test.sh
set -u
ROOT="$(cd "$(dirname "$0")/../../.." && pwd)"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
fails=0

cat > "$TMP/drive.cpp" <<'CPP'
#include <linker/arch/x86_64/assembler.hpp>
#include <cstdio>
#include <string>
using namespace vysionc::linker::x64;
static void Compare(Assembler& a, Condition c, bool two_flags, bool is_eq) {
    a.Sse_Compare(0x66, 0, 1);
    a.Mov_Imm(Gpr::R10, 8, 0);
    a.Mov_Imm(Gpr::R11, 8, 0);
    if (!two_flags) { a.Setcc(c, Gpr::R10); }
    else if (is_eq) { a.Setcc(Condition::Equal, Gpr::R10); a.Setcc(Condition::NoParity, Gpr::R11); a.Op_Reg(encoding::kAnd, 8, Gpr::R11, Gpr::R10, false); }
    else { a.Setcc(Condition::NotEqual, Gpr::R10); a.Setcc(Condition::Parity, Gpr::R11); a.Op_Reg(encoding::kOr, 8, Gpr::R11, Gpr::R10, false); }
}
int main() {
    struct Case { const char* name; Condition c; bool two; bool eq; };
    Case cases[] = {
        {"gt", Condition::Above, false, false}, {"ge", Condition::AboveEqual, false, false},
        {"eq", Condition::Equal, true, true},   {"ne", Condition::NotEqual, true, false},
    };
    for (auto& k : cases) {
        Assembler a;
        Compare(a, k.c, k.two, k.eq);
        std::string fn = std::string(k.name) + ".bin";
        FILE* f = std::fopen(fn.c_str(), "wb");
        std::fwrite(a.Bytes().data(), 1, a.Bytes().size(), f);
        std::fclose(f);
    }
    return 0;
}
CPP

INC="-I$ROOT -I$ROOT/vysion -I$ROOT/vysion/linker -I$ROOT/vysion/linker/arch/x86_64"
g++ -std=c++17 $INC -c "$ROOT/vysion/linker/arch/x86_64/assembler.cpp" -o "$TMP/assembler.o" || { echo "FAIL build assembler"; exit 1; }
g++ -std=c++17 $INC "$TMP/drive.cpp" "$TMP/assembler.o" -o "$TMP/drive" || { echo "FAIL build driver"; exit 1; }
(cd "$TMP" && ./drive)

# expect <case> <mnemonic-pattern>: the decoded listing must contain the pattern.
expect() {
    listing="$(objdump -D -b binary -m i386:x86-64 --no-show-raw-insn "$TMP/$1.bin" | tail -n +8)"
    if printf '%s\n' "$listing" | grep -q "$2"; then
        echo "PASS $1: $2"
    else
        echo "FAIL $1: esperado '$2'"; fails=$((fails + 1))
    fi
}
expect gt "ucomisd %xmm1,%xmm0"
expect gt "seta   %r10b"
expect ge "setae  %r10b"
expect eq "sete   %r10b"
expect eq "setnp  %r11b"
expect eq "and    %r11,%r10"
expect ne "setne  %r10b"
expect ne "setp   %r11b"
expect ne "or     %r11,%r10"

if [ "$fails" -eq 0 ]; then echo "ALL OK"; else echo "$fails FAILED"; exit 1; fi
