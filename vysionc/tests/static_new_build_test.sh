#!/usr/bin/env sh
# Regression test: 'new' creates heap instances of non-static classes, and
# 'static class' declarations are namespaces of plain functions.
# Usage (from the repository root): sh vysionc/tests/static_new_build_test.sh <path-to-vysionc>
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

# --- classe estatica como namespace de funcoes ---
expect_ok "static class: funcao estatica chamada pelo caminho Pai.Filho.f()" \
  'public class Main { public static class Second { public static void Start() { } } public static void main() { Main.Second.Start(); } }'
expect_ok "static class: funcao com retorno usada em expressao" \
  'public class Main { public static class Util { public static int dobro(int a) { return a + a; } } public static void main() { int x = Main.Util.dobro(2); } }'
expect_ok "static class: metodo sem 'static' vira estatico" \
  'public class Main { public static class Util { public int dobro(int a) { return a + a; } } public static void main() { int x = Main.Util.dobro(2); } }'
expect_fail "static class: new proibido" \
  'public class Main { public static class Util { public static void f() { } } public static void main() { Util u = new Util(); } }' \
  "não pode ser instanciada"
expect_fail "static class: campo de instancia proibido" \
  'public class Main { public static class Util { public int x; } public static void main() { } }' \
  "só pode conter membros estáticos"
expect_fail "static class: construtor proibido" \
  'public class Main { public static class Util { public Util() { } } public static void main() { } }' \
  "só pode conter membros estáticos"

# --- new Classe() em heap ---
# Each file holds one class named after the file (Main.vy), so 'new' builds a Main instance.
expect_ok "new de classe sem campos" \
  'public class Main { public static void main() { Main o = new Main(); } }'
expect_ok "new de classe com campos primitivos e referencia" \
  'public class Main { public int x; public char c; public char[] nome; public static void main() { Main o = new Main(); } }'
expect_ok "new dentro de metodo de instancia" \
  'public class Main { public int x; public void f() { Main o = new Main(); } public static void main() { } }'
expect_ok "construtor com argumentos chamado por new" \
  'public class Main { public int x; public Main(int v) { } public static void main() { Main m = new Main(1); } }'
expect_ok "inicializador de campo sem construtor declarado" \
  'public class Main { public int x = 5; public static void main() { Main o = new Main(); } }'
expect_ok "inicializador de campo com construtor declarado" \
  'public class Main { public int x = 5; public Main(int v) { } public static void main() { Main o = new Main(2); } }'
expect_ok "construtor = default com inicializador de campo" \
  'public class Main { public int x = 5; public Main() = default; public static void main() { Main o = new Main(); } }'
expect_ok "construtor com parametro padrao" \
  'public class Main { public Main(int a, int b = 2) { } public static void main() { Main o = new Main(1); } }'
expect_ok "instancia local copiada e reatribuida" \
  'public class Main { public static void main() { Main m = new Main(); Main n = m; m = new Main(); } }'
expect_ok "classe instanciada aninhada com construtor" \
  'public class Main { public static void main() { Main.In m = new Main.In(1); } public class In { public In(int v) { } } }'
expect_ok "classe de instancia aninhada" \
  'public class Main { public static void main() { } public class In { public int x; } }'
expect_fail "construtor com numero errado de argumentos" \
  'public class Main { public Main(int v) { } public static void main() { Main m = new Main(); } }' \
  "aceita 0 argumento"

if [ "$fails" -eq 0 ]; then echo "ALL OK"; else echo "$fails FAILED"; exit 1; fi
