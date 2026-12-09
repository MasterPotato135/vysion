#!/usr/bin/env sh
# Regression test for operator overloads ('overload OP (ARGS) { BLOCK }' in class members).
# Usage (from the repository root): sh vysionc/tests/overload_build_test.sh <path-to-vysionc>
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

# expect_fail <name> <source>: the build must fail.
expect_fail() {
    printf '%s\n' "$2" > "$TMP/Main.vy"
    if (cd "$TMP" && "$VYSIONC" build Main.vy >/dev/null 2>&1); then
        echo "FAIL $1"; fails=$((fails + 1))
    else
        echo "PASS $1"
    fi
}

# expect_differs <name> <source_a> <source_b>: both builds succeed and produce different bytecode.
expect_differs() {
    printf '%s\n' "$2" > "$TMP/A.vy"; printf '%s\n' "$3" > "$TMP/B.vy"
    mkdir -p "$TMP/a" "$TMP/b"
    cp "$TMP/A.vy" "$TMP/a/Main.vy"; cp "$TMP/B.vy" "$TMP/b/Main.vy"
    if (cd "$TMP/a" && "$VYSIONC" build Main.vy >/dev/null 2>&1) &&
       (cd "$TMP/b" && "$VYSIONC" build Main.vy >/dev/null 2>&1) &&
       ! cmp -s "$TMP/a/Main.vys" "$TMP/b/Main.vys"; then
        echo "PASS $1"
    else
        echo "FAIL $1"; fails=$((fails + 1))
    fi
}

expect_ok "binary overload with declared return type" \
  'public class Main { public int overload +(Main o) { return 7; } public static void main(char[][] argv) { Main a = new Main(); Main b = new Main(); int r = a + b; } }'

expect_ok "overload body reads fields" \
  'public class Main { private int x = 0; public Main(int v) { x = v; } public int overload +(Main other) { return x + other.x; } public static void main(char[][] argv) { Main a = new Main(1); Main b = new Main(2); int r = a + b; } }'

expect_ok "compound overload" \
  'public class Main { private int x = 0; public Main(int v) { x = v; } public overload +=(Main v) { x += v.x; } public static void main(char[][] argv) { Main a = new Main(1); Main b = new Main(2); a += b; } }'

expect_fail "binary operator on class without overload" \
  'public class Main { public static void main(char[][] argv) { Main a = new Main(); Main b = new Main(); int r = a + b; } }'

expect_fail "overload with wrong operand type" \
  'public class Main { public int overload +(Main o) { return 7; } public static void main(char[][] argv) { Main a = new Main(); int r = a + 5; } }'

expect_fail "static overload" \
  'public class Main { public static int overload +(Main o) { return 7; } public static void main(char[][] argv) { } }'

expect_fail "compound assignment on class without overload" \
  'public class Main { public static void main(char[][] argv) { Main a = new Main(); Main b = new Main(); a += b; } }'

expect_differs "operator call is emitted (differs from plain assignment)" \
  'public class Main { public static void main(char[][] argv) { Main a = new Main(); Main b = new Main(); int r = a + b; } public int overload +(Main o) { return 7; } }' \
  'public class Main { public static void main(char[][] argv) { Main a = new Main(); Main b = new Main(); int r = 7; } public int overload +(Main o) { return 7; } }'

expect_differs "operator body is emitted (changing its return value changes bytecode)" \
  'public class Main { public static void main(char[][] argv) { Main a = new Main(); Main b = new Main(); int r = a + b; } public int overload +(Main o) { return 7; } }' \
  'public class Main { public static void main(char[][] argv) { Main a = new Main(); Main b = new Main(); int r = a + b; } public int overload +(Main o) { return 9; } }'

if [ "$fails" -eq 0 ]; then echo "ALL OK"; else echo "$fails FAILED"; exit 1; fi
