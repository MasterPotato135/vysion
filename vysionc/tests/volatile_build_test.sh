#!/usr/bin/env sh
# Regression test for 'volatile' declarations (locals and globals).
# Usage (from the repository root): sh vysionc/tests/volatile_build_test.sh <path-to-vysionc>
set -u
VYSIONC="$(cd "$(dirname "${1:-build/vysionc}")" && pwd)/$(basename "${1:-build/vysionc}")"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
fails=0

# expect_ok <name> <source>: the build must succeed.
expect_ok() {
    printf '%s\n' "$2" > "$TMP/Main.vy"
    if (cd "$TMP" && "$VYSIONC" build Main.vy >/dev/null 2>&1); then
        echo "PASS $1"
    else
        echo "FAIL $1"; fails=$((fails + 1))
    fi
}

expect_ok "volatile local com inicializador" \
  'public class Main { public static void main() { volatile int x = 10; int y = x; } }'
expect_ok "volatile local em metodo de instancia" \
  'public class Main { public static void main() { } public int f() { volatile int x = 2; return x; } }'
expect_ok "volatile global lida por metodo (antes era descartada)" \
  'public class Main { public static void main() { int y = g; } } volatile int g = 5;'
expect_ok "volatile global escrita por metodo" \
  'public class Main { public static void main() { g = 3; } } volatile int g = 5;'
expect_ok "controle: global normal continua funcionando" \
  'public class Main { public static void main() { int y = g; } } int g = 5;'

if [ "$fails" -eq 0 ]; then echo "ALL OK"; else echo "$fails FAILED"; exit 1; fi
