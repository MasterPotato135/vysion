#!/usr/bin/env sh
# Regression test for instance methods in the bytecode generator.
# Usage (from the repository root): sh vysionc/tests/methods_build_test.sh <path-to-vysionc>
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

# expect_fail <name> <source> <text>: the build must fail and print <text>.
expect_fail() {
    printf '%s\n' "$2" > "$TMP/Main.vy"
    out="$(cd "$TMP" && "$VYSIONC" build Main.vy 2>&1)"
    case "$out" in
        *"$3"*) echo "PASS $1" ;;
        *) echo "FAIL $1 (saida: $out)"; fails=$((fails + 1)) ;;
    esac
}

expect_ok "metodo de instancia compila" \
  'public class Main { public static void main() { } public int soma(int a, int b) { return a + b; } }'
expect_ok "receptor por variavel e argumentos" \
  'public class Main { public static void main() { Main m; int r = m.soma(2, 3); } public int soma(int a, int b) { return a + b; } }'
expect_ok "this.metodo() dentro de metodo de instancia" \
  'public class Main { public static void main() { } public int dobro(int a) { return this.soma(a, a); } public int soma(int a, int b) { return a + b; } }'
expect_ok "chamada bare a metodo de instancia com this implicito" \
  'public class Main { public static void main() { } public int q(int a) { return dobro(dobro(a)); } public int dobro(int a) { return a + a; } }'
expect_ok "metodo static chamado a partir de instancia" \
  'public class Main { public static void main() { } public static int s(int a) { return a; } public int g() { return s(1); } }'
expect_fail "metodo de instancia chamado por Classe.metodo() -> erro" \
  'public class Main { public static void main() { Main.f(1); } public int f(int a) { return a; } }' \
  "sem receptor"
expect_fail "metodo de instancia a partir de static -> erro de contexto" \
  'public class Main { public static void main() { f(1); } public int f(int a) { return a; } }' \
  "contexto static"
expect_fail "metodo inexistente em receptor -> erro" \
  'public class Main { public static void main() { Main m; m.nope(1); } public int f(int a) { return a; } }' \
  "nope"

if [ "$fails" -eq 0 ]; then echo "ALL OK"; else echo "$fails FAILED"; exit 1; fi
