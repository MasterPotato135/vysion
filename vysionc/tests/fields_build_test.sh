#!/usr/bin/env sh
# Regression test for instance fields, field initializers and inherited initializers.
# Usage (from the repository root): sh vysionc/tests/fields_build_test.sh <path-to-vysionc>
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

# --- instance fields through a local, this, and the implicit receiver ---
expect_ok "campo lido e escrito via variavel local" \
  'public class Main { public int x; public static void main() { Main m = new Main(); m.x = 5; int y = m.x; } }'
expect_ok "campo lido e escrito via this" \
  'public class Main { public int x; public void f() { this.x = 4; int y = this.x; } public static void main() { } }'
expect_ok "campo lido e escrito sem receptor (this implicito)" \
  'public class Main { public int x; public void f() { x = 4; int y = x; } public static void main() { } }'
expect_ok "atribuicao composta em campo" \
  'public class Main { public int x; public void f() { x += 3; x *= 2; } public static void main() { Main m = new Main(); m.x -= 1; } }'
expect_ok "variavel local sombreia campo" \
  'public class Main { public int x; public void f() { int x = 2; x = 9; } public static void main() { } }'
expect_ok "campo char[] gerenciado" \
  'public class Main { public char[] nome; public static void main() { Main m = new Main(); m.nome = "abc"; char[] n = m.nome; } }'
expect_fail "campo inexistente em receptor -> erro" \
  'public class Main { public int x; public static void main() { Main m = new Main(); m.nope = 1; } }' \
  "nope"

# --- field initializers ---
expect_ok "inicializador de campo proprio" \
  'public class Main { public int x = 5; public static void main() { Main m = new Main(); int r = m.x; } }'
expect_ok "construtor declarado com inicializador de campo" \
  'public class Main { public int x = 5; public Main(int v) { x = v; } public static void main() { Main m = new Main(3); } }'

# --- inheritance (nested classes, since one file holds one top-level class) ---
expect_ok "campo herdado lido e escrito" \
  'public class Main { public class Base { public int x; } public class Der : Base { public int y; public int f() { return x + y; } } public static void main() { Main.Der d = new Main.Der(); d.x = 3; int r = d.x; } }'
expect_ok "inicializador herdado executado pela base" \
  'public class Main { public class Base { public int x = 4; } public class Der : Base { public int y = 2; } public static void main() { Main.Der d = new Main.Der(); } }'
expect_ok "inicializador herdado com construtor declarado na base" \
  'public class Main { public class Base { public int x = 4; public Base() { } } public class Der : Base { public int y = 2; public Der() { } } public static void main() { Main.Der d = new Main.Der(); } }'
expect_ok "inicializadores herdados em tres niveis" \
  'public class Main { public class A { public int a = 1; } public class B : A { public int b = 2; } public class C : B { public int c = 3; } public static void main() { Main.C o = new Main.C(); } }'

if [ "$fails" -eq 0 ]; then echo "ALL OK"; else echo "$fails FAILED"; exit 1; fi
