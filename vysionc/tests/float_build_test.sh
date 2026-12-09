#!/usr/bin/env sh
# Regression test for floating point comparisons in the bytecode generator.
# Usage (from the repository root): sh vysionc/tests/float_build_test.sh <path-to-vysionc>
set -u
VYSIONC="$(cd "$(dirname "${1:-build/vysionc}")" && pwd)/$(basename "${1:-build/vysionc}")"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
fails=0

# expect_ok <n> <source>: the build must succeed.
expect_ok() {
    printf '%s\n' "$2" > "$TMP/Main.vy"
    if (cd "$TMP" && "$VYSIONC" build Main.vy >/dev/null 2>&1); then
        echo "PASS $1"
    else
        echo "FAIL $1"; fails=$((fails + 1))
    fi
}

# expect_fail <n> <source> <text>: the build must fail and print <text>.
expect_fail() {
    printf '%s\n' "$2" > "$TMP/Main.vy"
    out="$(cd "$TMP" && "$VYSIONC" build Main.vy 2>&1)"
    case "$out" in
        *"$3"*) echo "PASS $1" ;;
        *) echo "FAIL $1 (saida: $out)"; fails=$((fails + 1)) ;;
    esac
}

expect_ok "float: menor que" \
  'public class Main { public static void main() { float a = loss_cast<float>(1.5); float b = loss_cast<float>(2.0); boolean c = a < b; } }'
expect_ok "float: todos os operadores de comparacao" \
  'public class Main { public static void main() { float a = loss_cast<float>(1.5); float b = loss_cast<float>(2.0); boolean c1 = a == b; boolean c2 = a != b; boolean c3 = a <= b; boolean c4 = a >= b; boolean c5 = a > b; } }'
expect_ok "float: comparacao em if" \
  'public class Main { public static void main() { float a = loss_cast<float>(1.5); if (a > loss_cast<float>(1.0)) { } } }'
expect_ok "double: menor que" \
  'public class Main { public static void main() { double a = 1.5; double b = 2.0; boolean c = a < b; } }'
expect_ok "inteiros continuam comparando normalmente" \
  'public class Main { public static void main() { int a = 1; int b = 2; boolean c = a < b; } }'
expect_fail "float com double de tamanho diferente -> erro" \
  'public class Main { public static void main() { float a = loss_cast<float>(1.5); double b = 2.0; boolean c = a < b; } }' \
  "tamanhos diferentes"

if [ "$fails" -eq 0 ]; then echo "ALL OK"; else echo "$fails FAILED"; exit 1; fi
