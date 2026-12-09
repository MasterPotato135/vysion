#!/usr/bin/env sh
# Build tests for runtime type identity: object header, __id() intrinsic, upcasting and override checks.
# Usage (from the repository root): sh vysionc/tests/runtime_id_build_test.sh <path-to-vysionc>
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
        *) echo "FAIL $1 (output: $out)"; fails=$((fails + 1)) ;;
    esac
}

expect_ok "__id() on a local class instance compiles" \
  'public class Main { public class Player { } public static void main() { Main.Player p = new Main.Player(); ulong id = p.__id(); } }'
expect_ok "__id() on this inside an instance method compiles" \
  'public class Main { public static void main() { } public ulong me() { return this.__id(); } }'
expect_ok "upcast to ancestor keeps the derived object" \
  'public class Main { public class Character { } public class Player : Character { } public static void main() { Main.Player p = new Main.Player(); Main.Character c = p; } }'
expect_ok "typeid compares with __id()" \
  'public class Main { public class Player { } public static void main() { Main.Player p = new Main.Player(); boolean same = p.__id() == typeid(Main.Player); } }'
expect_ok "user method named __id overrides the intrinsic" \
  'public class Main { public class Player { public int __id() { return 1; } } public static void main() { Main.Player p = new Main.Player(); int x = p.__id(); } }'
expect_fail "__id() with arguments -> invalid-arguments" \
  'public class Main { public class Player { } public static void main() { Main.Player p = new Main.Player(); ulong id = p.__id(1); } }' \
  "invalid-arguments"
expect_fail "__id() on a static class -> undeclared-identifier" \
  'public class Main { public static class Util { } public static void main() { ulong id = Main.Util.__id(); } }' \
  "undeclared-identifier"
expect_fail "implicit downcast from base to derived -> type-mismatch" \
  'public class Main { public class Character { } public class Player : Character { } public static void main() { Main.Character c = new Main.Player(); Main.Player p = c; } }' \
  "type-mismatch"

expect_ok "override of a virtual base method in nested classes compiles" \
  'public class Main { public class A { public virtual void f() { } } public class B : A { public override void f() { } } public static void main() { } }'
expect_fail "override without base method in nested classes -> invalid-override" \
  'public class Main { public class A { } public class B : A { public override void f() { } } public static void main() { } }' \
  "invalid-override"
expect_fail "private member of nested class read outside -> invalid-modifier" \
  'public class Main { public class P { private int health = 100; } public class U { public static int G(Main.P p) { return p.health; } } public static void main() { } }' \
  "invalid-modifier"

if [ "$fails" -eq 0 ]; then
    echo "ALL OK"
else
    echo "$fails FAILED"
    exit 1
fi
