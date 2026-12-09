// Frontend test: lexer -> AST -> sema, with the source name passed explicitly.
// Build (from the repository root):
//   g++ -std=c++17 -I . -I vysion -I vysionc vysionc/tests/frontend_test.cpp <vysionc/*.cpp except tests> -o frontend_test
#include <ast/ast.hpp>
#include <lexer/tokenizer.hpp>
#include <lexer/lexer_tables.hpp>
#include <sema/sema.hpp>
#include <sema/type_checker.hpp>
#include <iostream>
#include <string>
#include <vector>

namespace
{
    struct Outcome
    {
        bool ok = false;
        size_t nodes = 0;
        std::vector<std::string> errors;
    };

    // Minimal scanner for the tests: words, numbers and the longest punctuation present in the lexer table.
    // (vysionc::lexer is not used because, in this snapshot, it splits identifiers into single characters.)
    vysionc::Tokens Scan(const std::string& source)
    {
        vysionc::tokenizer lexer;
        return lexer(source);
    }

    Outcome Compile(const std::string& source, const std::string& file, bool require_entry = true)
    {
        vysionc::Tokens tokens = Scan(source);
        vysionc::Ast ast(tokens);

        std::vector<std::unique_ptr<vysionc::nodes::node>> program;
        while (auto node = ast.Transform_Node())
        {
            program.push_back(std::move(node));
        }

        vysionc::Sema sema;
        const size_t node_count = program.size();
        sema.Set_Require_Entry_Point(require_entry);
        Outcome outcome;
        outcome.nodes = node_count;
        outcome.ok = sema.Analyze(program, file);
        for (const auto& d : sema.Get_Diagnostics().Filter(vysionc::Severity::Error))
        {
            outcome.errors.push_back(std::string(vysionc::To_String(d.kind)) + ": " + d.message);
        }
        return outcome;
    }

    int failures = 0;

    void Expect(const char* name, const Outcome& got, bool want_ok, const char* want_kind = nullptr)
    {
        bool pass = got.ok == want_ok;
        if (pass && want_kind != nullptr)
        {
            pass = false;
            for (const auto& e : got.errors)
            {
                if (e.rfind(want_kind, 0) == 0)
                {
                    pass = true;
                }
            }
        }
        std::cout << (pass ? "PASS " : "FAIL ") << name << "\n";
        if (!pass)
        {
            ++failures;
            std::cout << "      (top-level nodes: " << got.nodes << ")\n";
            for (const auto& e : got.errors)
            {
                std::cout << "      " << e << "\n";
            }
        }
    }
}

// Direct checks for helpers that have no diagnostic of their own.
static void Expect_Value(const char* name, bool got, bool want)
{
    bool pass = got == want;
    std::cout << (pass ? "PASS " : "FAIL ") << name << "\n";
    if(!pass)
    {
        ++failures;
    }
}

int main(int argc, char** argv)
{
    if (argc > 1)
    {
        // Debug mode: frontend_test "<source>" [file]  -> prints the diagnostics for one snippet.
        Outcome one = Compile(argv[1], argc > 2 ? argv[2] : "Main.vy");
        std::cout << "ok=" << one.ok << " nodes=" << one.nodes << "\n";
        for (const auto& e : one.errors) { std::cout << "  " << e << "\n"; }
        return one.ok ? 0 : 1;
    }
    Expect("public Main com main() compila",
           Compile("public class Main { public static void main() { } }", "Main.vy"), true);
    Expect("public Main com main(char[][] argv) compila",
           Compile("public class Main { public static void main(char[][] argv) { } }", "Main.vy"), true);
    Expect("classe sem public com main -> entry point nao encontrado",
           Compile("class Main { public static void main() { } }", "Main.vy"), false, "entry-point-not-found");
    Expect("sem main -> erro",
           Compile("public class Main { public static void other() { } }", "Main.vy"), false, "entry-point-not-found");
    Expect("main() e main(char[][]) juntos -> duplicidade",
           Compile("public class Main { public static void main() { } public static void main(char[][] argv) { } }",
                   "Main.vy"), false, "entry-point-duplicate");
    Expect("nome da classe diferente do arquivo",
           Compile("public class Other { public static void main() { } }", "Main.vy"), false, "file-class-mismatch");
    Expect("duas classes no mesmo arquivo",
           Compile("public class Main { public static void main() { } } class Extra { }", "Main.vy"), false,
           "multiple-classes");
    Expect("main nao estatico",
           Compile("public class Main { public void main() { } }", "Main.vy"), false, "entry-point-invalid");
    Expect("main com retorno int",
           Compile("public class Main { public static int main() { } }", "Main.vy"), false,
           "entry-point-invalid");
    Expect("main com parametro invalido",
           Compile("public class Main { public static void main(int x) { } }", "Main.vy"), false,
           "entry-point-invalid");
    Expect("classe nao publica sem main em arquivo de biblioteca (entry opcional)",
           Compile("class Util { public static void f() { } }", "Util.vy", false), true);
    Expect("classe nao publica sem main exige entry por padrao",
           Compile("class Util { public static void f() { } }", "Util.vy"), false, "entry-point-not-found");
    Expect("caminho com diretorio e extensao",
           Compile("public class Main { public static void main() { } }", "C:\\proj\\src\\Main.vy"), true);
    Expect("caminho unix",
           Compile("public class Main { public static void main() { } }", "/home/u/Main.vy"), true);
    Expect("main.vy com classe Main (case ignorado) compila", Compile("public class Main { public static void main() { } }", "main.vy"), true);
    Expect("classe publica chamada main -> erro", Compile("public class main { public static void main() { } }", "Main.vy"), false,
           "public-class-named-main");
    Expect("classe publica main em main.vy -> erro", Compile("public class main { public static void main() { } }", "main.vy"), false,
           "public-class-named-main");
    Expect("nome da classe diferente do arquivo continua erro", Compile("public class Other { public static void main() { } }", "Main.vy"), false,
           "file-class-mismatch");
    Expect("system.output com literal compila",
           Compile("public class Main { public static void main() { system.output(0, \"Hello, World!\", 13); } }", "Main.vy"), true);
    Expect("system.output com variavel e Hello.size() compila",
           Compile("public class Main { public static void main() { char[] Hello = \"Hello, World\"; system.output(0, Hello, Hello.size()); } }", "Main.vy"), true);
    Expect("system.console_write nao existe",
           Compile("public class Main { public static void main() { char[] hello = \"Hello World\"; system.console_write(hello); } }", "Main.vy"), false);
    Expect("import no topo do arquivo compila", Compile("import sys.io; public class Main { public static void main() { } }", "Main.vy"), true);

    // Operators built from several characters (==, !=, <=, +=, =>).
    Expect("equality operator compiles",
           Compile("public class Main { public static void main() { int v = 0; if (v == 0) { } } }", "Main.vy"), true);
    Expect("inequality operator compiles",
           Compile("public class Main { public static void main() { int v = 0; if (v != 0) { } } }", "Main.vy"), true);
    Expect("compound assignment compiles",
           Compile("public class Main { public static void main() { int v = 0; v += 1; } }", "Main.vy"), true);

    // if const: the condition must be a compile-time constant.
    Expect("if const with literal compiles",
           Compile("public class Main { public static void main() { if const (True) { } } }", "Main.vy"), true);
    Expect("if const with const variable compiles",
           Compile("public class Main { public static void main() { const boolean v = True; if const (v) { } } }", "Main.vy"), true);
    Expect("if const with runtime variable -> error",
           Compile("public class Main { public static void main() { boolean v = True; if const (v) { } } }", "Main.vy"), false,
           "not-constant-expression");

    // match: case labels must be compile-time constants; '=>' and ':' are both accepted.
    Expect("match with constant case compiles",
           Compile("public class Main { public static void main() { const int a = 1; int v = 0; match(v) { case a => {}; case 2 => {}; } } }", "Main.vy"), true);
    Expect("match with runtime case value -> error",
           Compile("public class Main { public static void main() { int v = 0; int w = 1; match(v) { case w => {}; } } }", "Main.vy"), false,
           "not-constant-expression");
    Expect("match with colon case still parses",
           Compile("public class Main { public static void main() { int v = 0; match(v) { case 1: {} } } }", "Main.vy"), true);

    // await: valid in any function; the operand must be a promise<T>.
    Expect("await of an int -> type error",
           Compile("public class Main { public static void main() { int v = 0; await v; } }", "Main.vy"), false,
           "type-mismatch");

    // if const: a non-constant condition is rejected even when another branch is taken.
    Expect("if const folds constant arithmetic",
           Compile("public class Main { public static void main() { if const (2 + 3 * 4 == 14) { } } }", "Main.vy"), true);
    Expect("if const with division by zero -> error",
           Compile("public class Main { public static void main() { const int x = 0; if const (1 / x == 1) { } } }", "Main.vy"), false,
           "not-constant-expression");

    // system.input() returns promise<char[]>; promise<T> is propagated, not converted.
    Expect("system.input() is a promise<char[]>",
           Compile("public class Main { public static void main() { promise<char[]> p = system.input(); } }", "Main.vy"), true);
    Expect("system.console_input() is a promise<char[]>",
           Compile("public class Main { public static void main() { promise<char[]> p = system.console_input(); } }", "Main.vy"), true);
    Expect("system.console_input() is not a char[]",
           Compile("public class Main { public static void main() { char[] line = system.console_input(); } }", "Main.vy"), false,
           "type-mismatch");
    Expect("system.console_input_sync() returns char[]",
           Compile("public class Main { public static void main() { char[] line = system.console_input_sync(); } }", "Main.vy"), true);
    Expect("await system.console_input() returns char[]",
           Compile("public class Main { public static void main() { char[] line = await system.console_input(); } }", "Main.vy"), true);
    Expect("system.input() is not a char[]",
           Compile("public class Main { public static void main() { char[] v = system.input(); } }", "Main.vy"), false,
           "type-mismatch");
    Expect("function returning promise propagates system.input()",
           Compile("public class Main { public static promise<char[]> func() { return system.input(); } public static void main() { } }", "Main.vy"), true);
    Expect("plain function cannot return promise as char[]",
           Compile("public class Main { public static char[] func() { return system.input(); } public static void main() { } }", "Main.vy"), false,
           "type-mismatch");
    Expect("plain function awaits system.input()",
           Compile("public class Main { public static char[] func() { return await system.input(); } public static void main() { } }", "Main.vy"), true);
    Expect("async function may return system.input() as char[]",
           Compile("public class Main { public static async char[] func() { return system.input(); } public static void main() { } }", "Main.vy"), true);
    Expect("async function returning promise<int> from char[] promise -> error",
           Compile("public class Main { public static async int bad() { return system.input(); } public static void main() { } }", "Main.vy"), false,
           "type-mismatch");

    // async and promise<T>: calls yield promise<T>, await unwraps it.
    const std::string async_work = "public static async int work() { return 1; }";
    Expect("promise<int> holds an async call",
           Compile("public class Main { " + async_work + " public static void main() { promise<int> p = work(); } }", "Main.vy"), true);
    Expect("async call is not assignable to int",
           Compile("public class Main { " + async_work + " public static void main() { int x = work(); } }", "Main.vy"), false,
           "type-mismatch");
    Expect("await of promise<int> inside async yields int",
           Compile("public class Main { " + async_work + " public static async int chain() { promise<int> p = work(); int x = await p; return x; } public static void main() { } }", "Main.vy"), true);
    Expect("await of a non-promise value -> error",
           Compile("public class Main { " + async_work + " public static async int chain() { int x = 0; int y = await x; return y; } public static void main() { } }", "Main.vy"), false,
           "type-mismatch");
    Expect("promise<int> is not assignable to promise<boolean>",
           Compile("public class Main { " + async_work + " public static void main() { promise<boolean> q = work(); } }", "Main.vy"), false,
           "type-mismatch");

    const std::string yield_work =
        "public static yield int gen() { yield 1; yield 2; }";
    Expect("generator declaration compiles",
           Compile("public class Main { " + yield_work + " public static void main() { } }", "Main.vy"), true);
    Expect("generator binding and update compile without reading value",
           Compile("public class Main { " + yield_work +
                   " public static void main() { yield int x = gen(); when yield.update() { } } }", "Main.vy"), true);
    Expect("generator declaration and yield update compile",
           Compile("public class Main { " + yield_work +
                   " public static void main() { yield int x = gen(); when yield.update() { "
                   "int current = yield.back(); } } }", "Main.vy"), true);
    Expect("yield statement outside generator is rejected",
           Compile("public class Main { public static void main() { yield 1; } }", "Main.vy"), false);
    Expect("yield update without binding is rejected",
           Compile("public class Main { public static void main() { when yield.update() { } } }", "Main.vy"), false);
    Expect("yield binding element type must match",
           Compile("public class Main { " + yield_work +
                   " public static void main() { yield char x = gen(); } }", "Main.vy"), false,
           "narrowing-conversion");
    Expect("yield.back is restricted to generator update",
           Compile("public class Main { public static void main() { int x = yield.back(); } }", "Main.vy"), false);

    // ---- Priority 1: primitive types -------------------------------------------------------------
    // Integer ranges follow the backend layout: char and byte are 8 bits, the signedness is fixed per type.
    Expect_Value("Integer_Bits: char/byte are 8 bits", vysionc::Integer_Bits(vysionc::LexerIds::CHAR) == 8 &&
                 vysionc::Integer_Bits(vysionc::LexerIds::BYTE) == 8, true);
    Expect_Value("Integer_Bits: non-integral types are 0", vysionc::Integer_Bits(vysionc::LexerIds::BOOLEAN) == 0, true);
    Expect_Value("Integer_Fits: byte 255 fits", vysionc::Integer_Fits(vysionc::LexerIds::BYTE, 255), true);
    Expect_Value("Integer_Fits: byte 256 does not fit", vysionc::Integer_Fits(vysionc::LexerIds::BYTE, 256), false);
    Expect_Value("Integer_Fits: char -128 fits", vysionc::Integer_Fits(vysionc::LexerIds::CHAR, -128), true);
    Expect_Value("Integer_Fits: char 128 does not fit", vysionc::Integer_Fits(vysionc::LexerIds::CHAR, 128), false);
    Expect_Value("Integer_Fits: uint -1 does not fit", vysionc::Integer_Fits(vysionc::LexerIds::UINT, -1), false);
    Expect_Value("Integer_Fits: ulong 0 fits", vysionc::Integer_Fits(vysionc::LexerIds::ULONG, 0), true);

    Expect("byte constant 300 is out of range",
           Compile("public class Main { public static void main(char[][] argv) { byte a = 300; } }", "Main.vy"),
           false, "constant-out-of-range");
    Expect("byte constant 200 fits",
           Compile("public class Main { public static void main(char[][] argv) { byte a = 200; } }", "Main.vy"), true);
    Expect("negative constant into uint is out of range",
           Compile("public class Main { public static void main(char[][] argv) { uint u = -1; } }", "Main.vy"),
           false, "constant-out-of-range");
    Expect("int variable into char is an error (narrowing needs loss_cast)",
           Compile("public class Main { public static void main(char[][] argv) { int x = 5; char c = x; } }", "Main.vy"),
           false, "narrowing-conversion");
    Expect("loss_cast<char> of int variable compiles",
           Compile("public class Main { public static void main(char[][] argv) { int x = 5; char c = loss_cast<char>(x); } }", "Main.vy"),
           true);
    Expect("cast<byte> of long variable is narrowing -> error",
           Compile("public class Main { public static void main(char[][] argv) { long v = 300; byte x = cast<byte>(v); } }", "Main.vy"),
           false, "narrowing-conversion");
    Expect("loss_cast<byte> of long variable compiles",
           Compile("public class Main { public static void main(char[][] argv) { long v = 300; byte x = loss_cast<byte>(v); } }", "Main.vy"),
           true);
    Expect("cast<long> of int widens without loss",
           Compile("public class Main { public static void main(char[][] argv) { int v = 5; long x = cast<long>(v); } }", "Main.vy"),
           true);
    Expect("int -> uint implicit is narrowing (sign change)",
           Compile("public class Main { public static void main(char[][] argv) { int a = 5; uint c = a; } }", "Main.vy"),
           false, "narrowing-conversion");
    Expect("double -> float implicit is narrowing",
           Compile("public class Main { public static void main(char[][] argv) { double d = 1.0; float f = d; } }", "Main.vy"),
           false, "narrowing-conversion");
    Expect("loss_cast only between numeric types",
           Compile("public class Main { public static void main(char[][] argv) { int a = 5; int[] b = loss_cast<int[]>(a); } }", "Main.vy"),
           false, "type-mismatch");
    Expect("narrowing constant that fits stays accepted",
           Compile("public class Main { public static void main(char[][] argv) { byte b = 10; } }", "Main.vy"),
           true);
    Expect("uint + uint compiles",
           Compile("public class Main { public static void main(char[][] argv) { uint a = 1; uint b = 2; uint c = a + b; } }", "Main.vy"),
           true);
    Expect("long * int compiles into long",
           Compile("public class Main { public static void main(char[][] argv) { long a = 1; int b = 2; long c = a * b; } }", "Main.vy"),
           true);
    Expect("char literal into char",
           Compile("public class Main { public static void main(char[][] argv) { char c = 'a'; } }", "Main.vy"), true);

    // Booleans and null: regras.txt uses True/False, and also true/false in the while example; Null is the null reference.
    Expect("boolean literals true and false",
           Compile("public class Main { public static void main(char[][] argv) { boolean a = true; boolean b = false; boolean c = True; } }", "Main.vy"),
           true);
    Expect("Null keyword assigns to a class reference",
           Compile("public class Main { class P { } public static void main(char[][] argv) { } }", "Main.vy"), false);
    Expect("Null keyword assigns to an array",
           Compile("public class Main { public static void main(char[][] argv) { char[] s = Null; } }", "Main.vy"), true);
    Expect("Null keyword cannot be assigned to int",
           Compile("public class Main { public static void main(char[][] argv) { int x = Null; } }", "Main.vy"),
           false, "type-mismatch");

    // ---- Priority 1: strings ----------------------------------------------------------------------
    Expect("string literal initializes char[]",
           Compile("public class Main { public static void main(char[][] argv) { char[] b = \"abc\"; } }", "Main.vy"), true);
    Expect("string literal into int is a type error",
           Compile("public class Main { public static void main(char[][] argv) { int x = \"abc\"; } }", "Main.vy"),
           false, "type-mismatch");

    // ---- Priority 1: arrays -----------------------------------------------------------------------
    Expect("new char[10] is a char[]",
           Compile("public class Main { public static void main(char[][] argv) { char[] b = new char[10]; b[0] = 'a'; } }", "Main.vy"),
           true);
    Expect("new const char[10] is a char[]",
           Compile("public class Main { public static void main(char[][] argv) { const char[] b = new const char[10]; } }", "Main.vy"),
           true);
    Expect("new char[auto] with a literal initializer",
           Compile("public class Main { public static void main(char[][] argv) { char[] b = new char[auto]\"Hello World\"; } }", "Main.vy"),
           true);
    Expect("new char[auto] without a literal -> error",
           Compile("public class Main { public static void main(char[][] argv) { char[] b = new char[auto]; } }", "Main.vy"),
           false, "invalid-array-size");
    Expect("new char[-1] -> negative size error",
           Compile("public class Main { public static void main(char[][] argv) { char[] b = new char[-1]; } }", "Main.vy"),
           false, "invalid-array-size");
    Expect("new char[\"x\"] -> non-integer size error",
           Compile("public class Main { public static void main(char[][] argv) { char[] b = new char[\"x\"]; } }", "Main.vy"),
           false, "invalid-array-size");
    Expect("new char[10] into int is a type error",
           Compile("public class Main { public static void main(char[][] argv) { int x = new char[10]; } }", "Main.vy"),
           false, "type-mismatch");
    Expect("new int[auto] with a char literal -> type error",
           Compile("public class Main { public static void main(char[][] argv) { int[] b = new int[auto]\"abc\"; } }", "Main.vy"),
           false, "type-mismatch");

    // ---- Priority 1: variables, classes and members -----------------------------------------------
    Expect("instance field read",
           Compile("public class Main { public int x; public static void main(char[][] argv) { Main p = new Main(); int y = p.x; } }", "Main.vy"),
           true);
    Expect("instance field write",
           Compile("public class Main { public int x; public static void main(char[][] argv) { Main p = new Main(); p.x = 4; } }", "Main.vy"),
           true);
    Expect("instance method call",
           Compile("public class Main { public int x; public void m() { x = 1; } public static void main(char[][] argv) { Main p = new Main(); p.m(); } }", "Main.vy"),
           true);
    Expect("instance field with wrong type -> type error",
           Compile("public class Main { public char[] s; public static void main(char[][] argv) { Main p = new Main(); int y = p.s; } }", "Main.vy"),
           false, "type-mismatch");
    Expect("unknown member -> undeclared-member",
           Compile("public class Main { public int x; public static void main(char[][] argv) { Main p = new Main(); int y = p.nope; } }", "Main.vy"),
           false, "undeclared-member");
    Expect("member access on int -> undeclared-member",
           Compile("public class Main { public static void main(char[][] argv) { int a = 1; int b = a.x; } }", "Main.vy"),
           false, "undeclared-member");
    Expect("instance method wrong arity -> invalid-arguments",
           Compile("public class Main { public void m(int a) { } public static void main(char[][] argv) { Main p = new Main(); p.m(); } }", "Main.vy"),
           false, "invalid-arguments");
    Expect("this.x inside an instance method",
           Compile("public class Main { public int x; public void m() { this.x = 2; } public static void main(char[][] argv) { } }", "Main.vy"),
           true);
    Expect("this.x inside a static method -> invalid-context",
           Compile("public class Main { public int x; public static void main(char[][] argv) { int y = this.x; } }", "Main.vy"),
           false, "invalid-context");
    Expect("reference alias shares the same object",
           Compile("public class Main { public int x; public static void main(char[][] argv) { Main p = new Main(); Main r = p; r.x = 1; } }", "Main.vy"),
           true);
    Expect("array length call still works",
           Compile("public class Main { public static void main(char[][] argv) { char[] b = \"abc\"; int n = b.size(); } }", "Main.vy"),
           true);

    // ---- Priority 1: constructors and destructors -------------------------------------------------
    Expect("constructor with matching argument",
           Compile("public class Main { public int x; public Main(int v) { x = v; } public static void main(char[][] argv) { Main p = new Main(3); } }", "Main.vy"),
           true);
    Expect("constructor with wrong arity -> invalid-arguments",
           Compile("public class Main { public int x; public Main(int v) { x = v; } public static void main(char[][] argv) { Main p = new Main(); } }", "Main.vy"),
           false, "invalid-arguments");
    Expect("constructor with wrong type -> invalid-arguments",
           Compile("public class Main { public int x; public Main(int v) { x = v; } public static void main(char[][] argv) { Main p = new Main(\"s\"); } }", "Main.vy"),
           false, "invalid-arguments");
    Expect("constructors overload by parameter type",
           Compile("public class Main { public int x; public Main(int v) { x = v; } public Main(char[] s) { x = 0; } public static void main(char[][] argv) { Main a = new Main(1); Main b = new Main(\"s\"); } }", "Main.vy"),
           true);
    Expect("two constructors with the same signature -> duplicate-declaration",
           Compile("public class Main { public Main(int v) { } public Main(int w) { } public static void main(char[][] argv) { } }", "Main.vy"),
           false, "duplicate-declaration");
    Expect("class without constructor rejects arguments",
           Compile("public class Main { public int x; public static void main(char[][] argv) { Main p = new Main(1); } }", "Main.vy"),
           false, "invalid-arguments");
    Expect("class without constructor accepts no arguments",
           Compile("public class Main { public int x; public static void main(char[][] argv) { Main p = new Main(); } }", "Main.vy"), true);
    Expect("constructor with default parameter",
           Compile("public class Main { public int x; public Main(int v = 0) { x = v; } public static void main(char[][] argv) { Main p = new Main(); } }", "Main.vy"),
           true);
    Expect("constructor defaulted with = default",
           Compile("public class Main { public int x; public Main() = default; public static void main(char[][] argv) { Main p = new Main(); } }", "Main.vy"),
           true);
    Expect("destructor declared once",
           Compile("public class Main { public ~Main() { } public static void main(char[][] argv) { Main p = new Main(); } }", "Main.vy"),
           true);
    Expect("two destructors -> duplicate-declaration",
           Compile("public class Main { public ~Main() { } public ~Main() { } public static void main(char[][] argv) { } }", "Main.vy"),
           false, "duplicate-declaration");

    // ---- Priority 1: static fields -----------------------------------------------------------------
    Expect("public static field without initializer",
           Compile("public class Main { public static int g; public static void main(char[][] argv) { } }", "Main.vy"), true);
    Expect("public static field with initializer",
           Compile("public class Main { public static int g = 5; public static void main(char[][] argv) { g = 1; } }", "Main.vy"), true);
    Expect("static field with wrong initializer type -> type error",
           Compile("public class Main { public static int g = \"x\"; public static void main(char[][] argv) { } }", "Main.vy"),
           false, "type-mismatch");

    Expect("static public field order",
           Compile("public class Main { static public int g = 5; public static void main(char[][] argv) { g = 1; } }", "Main.vy"), true);
    Expect("static public function order",
           Compile("public class Main { static public void f() { } public static void main(char[][] argv) { } }", "Main.vy"), true);

    // ---- Priority 1: tuples -----------------------------------------------------------------------
    Expect("typed tuple construction",
           Compile("public class Main { public static void main(char[][] argv) { tuple<int, char[]> v = new tuple<int, char[]>(0, \"Hello\"); } }", "Main.vy"),
           true);
    Expect("typed tuple item with wrong type -> type error",
           Compile("public class Main { public static void main(char[][] argv) { tuple<int, char[]> v = new tuple<int, char[]>(\"x\", 0); } }", "Main.vy"),
           false, "type-mismatch");
    Expect("typed tuple with wrong item count -> invalid-arguments",
           Compile("public class Main { public static void main(char[][] argv) { tuple<int, char[]> v = new tuple<int, char[]>(0); } }", "Main.vy"),
           false, "invalid-arguments");
    Expect("untyped tuple construction",
           Compile("public class Main { public static void main(char[][] argv) { tuple v = new tuple(0, \"Hello\"); } }", "Main.vy"), true);

    // ---- Compile-time constants: enums and const values in if const ------------------------------
    const std::string platform = "enum Platform { WINDOWS, LINUX, MACOS } ";
    Expect("enum at file scope with const class field in if const (regras.txt example)",
           Compile(platform + "public class Main { const Platform TARGET = Platform.WINDOWS; public static void main(char[][] argv) { if const (TARGET == Platform.WINDOWS) { } elseif (TARGET == Platform.LINUX) { } } }", "Main.vy"),
           true);
    Expect("enum with top-level const in if const",
           Compile(platform + "const Platform TARGET = Platform.WINDOWS; public class Main { public static void main(char[][] argv) { if const (TARGET == Platform.WINDOWS) { } } }", "Main.vy"),
           true);
    Expect("const local of enum type in if const",
           Compile(platform + "public class Main { public static void main(char[][] argv) { const Platform TARGET = Platform.LINUX; if const (TARGET == Platform.LINUX) { } } }", "Main.vy"),
           true);
    Expect("enum member compared directly in if const",
           Compile(platform + "public class Main { public static void main(char[][] argv) { if const (Platform.LINUX == Platform.LINUX) { } } }", "Main.vy"),
           true);
    Expect("runtime enum variable is not a constant in if const",
           Compile(platform + "public class Main { public static void main(char[][] argv) { Platform p = Platform.LINUX; if const (p == Platform.LINUX) { } } }", "Main.vy"),
           false, "not-constant-expression");
    Expect("enum member with explicit values: B follows A = 5",
           Compile("enum Code { A = 5, B, C = 10 } public class Main { public static void main(char[][] argv) { const Code X = Code.B; if const (X == 6) { } } }", "Main.vy"),
           true);
    Expect("enum member with explicit value C = 10",
           Compile("enum Code { A = 5, B, C = 10 } public class Main { public static void main(char[][] argv) { if const (Code.C == 10) { } } }", "Main.vy"),
           true);
    Expect("unknown enum member -> undeclared-identifier",
           Compile(platform + "public class Main { public static void main(char[][] argv) { Platform p = Platform.NOPE; } }", "Main.vy"),
           false, "undeclared-identifier");
    Expect("enum is not implicitly an int -> type-mismatch",
           Compile(platform + "public class Main { public static void main(char[][] argv) { int x = Platform.LINUX; } }", "Main.vy"),
           false, "type-mismatch");
    Expect("enum member is not assignable",
           Compile(platform + "public class Main { public static void main(char[][] argv) { Platform.LINUX = Platform.MACOS; } }", "Main.vy"),
           false, "invalid-assignment");
    Expect("duplicate enum member -> duplicate-declaration",
           Compile("enum D { A, A } public class Main { public static void main(char[][] argv) { } }", "Main.vy"),
           false, "duplicate-declaration");
    Expect("enum nested in a class with a const field",
           Compile("public class Main { enum Platform { WINDOWS, LINUX } const Platform TARGET = Platform.WINDOWS; public static void main(char[][] argv) { if const (TARGET == Platform.WINDOWS) { } } }", "Main.vy"),
           true);

    // ---- Unique typedefs: aliases keep a distinct semantic identity -----------------------------
    Expect("non-unique typedef remains transparent",
           Compile("typedef Index = int; public class Main { public static void main() { Index i; int n = i; } }",
                   "Main.vy"), true);
    Expect("unique typedef allows same-type arithmetic",
           Compile("unique typedef Meters = int; public class Main { public static void main() { Meters a; Meters b; Meters c = a + b; } }",
                   "Main.vy"), true);
    Expect("unique typedef rejects arithmetic with another alias of the same base type",
           Compile("unique typedef Meters = int; unique typedef Seconds = int; public class Main { public static void main() { Meters m; Seconds s; m + s; } }",
                   "Main.vy"), false, "type-mismatch");
    Expect("unique typedef rejects assignment from another alias",
           Compile("unique typedef Meters = int; unique typedef Seconds = int; public class Main { public static void main() { Meters m; Seconds s; m = s; } }",
                   "Main.vy"), false, "type-mismatch");
    Expect("unique typedef rejects conversion to its underlying type",
           Compile("unique typedef Meters = int; public class Main { public static void main() { Meters m; int n = m; } }",
                   "Main.vy"), false, "type-mismatch");
    Expect("unique typedef rejects comparison with another alias",
           Compile("unique typedef Meters = int; unique typedef Seconds = int; public class Main { public static void main() { Meters m; Seconds s; boolean b = m == s; } }",
                   "Main.vy"), false, "type-mismatch");
    Expect("cyclic typedef is rejected without recursive type resolution",
           Compile("typedef Loop = Loop; public class Main { public static void main() { Loop value; } }",
                   "Main.vy"), false, "type-mismatch");

    // ---- Unions e interfaces (v2: frontend, validação e frame sem lowering) ----------------------
    const std::string entry = "public class Main { public static void main() { } } ";
    Expect("union no escopo global com dois tipos compila",
           Compile(entry + "union Num { int, char }", "Main.vy"), true);
    Expect("union com um tipo -> invalid-union",
           Compile(entry + "union Num { int }", "Main.vy"), false, "invalid-union");
    Expect("union com tipo repetido -> invalid-union",
           Compile(entry + "union Num { int, int }", "Main.vy"), false, "invalid-union");
    Expect("union aninhada em union -> invalid-union",
           Compile(entry + "union A { int, char } union B { A, int }", "Main.vy"), false, "invalid-union");
    Expect("variavel local do tipo union compila",
           Compile("union Num { int, char } public class Main { public static void main() { Num n; } }", "Main.vy"), true);
    Expect("union como parametro compila (decisao 3: union passa como argumento)",
           Compile("union Num { int, char } public class Main { public static void main() { } static void f(Num x) { } }", "Main.vy"),
           true);
    Expect("union passada como argumento compila",
           Compile("union Num { int, char } public class Main { public static void main() { } static void f(Num a) { } static void g() { Num n; f(n); } }", "Main.vy"),
           true);
    Expect("interface no escopo global com assinaturas compila",
           Compile("interface Shape { int area(); void draw(int x); } public class Main { public static void main() { } }", "Main.vy"), true);
    Expect("interface como tipo de parametro compila (uso so no frontend)",
           Compile("interface Shape { int area(); } public class Main { public static void main() { } static void f(Shape s) { } }", "Main.vy"), true);
    Expect("assinatura de interface com corpo -> invalid-interface",
           Compile(entry + "interface Shape { int area() { return 1; } }", "Main.vy"), false, "invalid-interface");
    Expect("interface com tipo de parametro desconhecido -> erro de tipo",
           Compile(entry + "interface Shape { void f(Desconhecido d); }", "Main.vy"), false);

    // ---- Herança entre interfaces (v3) --------------------------------------------------------
    Expect("interface herdando de interface compila",
           Compile(entry + "interface A { int f(); } interface B : A { int g(); }", "Main.vy"), true);
    Expect("interface herdando de classe -> undeclared-identifier",
           Compile(entry + "class C { } interface B : C { }", "Main.vy"), false, "undeclared-identifier");
    Expect("interface herdando de si mesma -> invalid-inheritance",
           Compile(entry + "interface A : A { }", "Main.vy"), false, "invalid-inheritance");
    Expect("ciclo entre interfaces -> invalid-inheritance",
           Compile(entry + "interface A : B { } interface B : A { }", "Main.vy"), false, "invalid-inheritance");

    // ---- sizeof de variável (v4): mede o tipo em tempo de compilação --------------------------
    Expect("sizeof(variavel char) compila",
           Compile("public class Main { public static void main(char[][] a) { char c = 0; int b = sizeof(c); } }", "Main.vy"), true);
    Expect("sizeof(tipo int) continua funcionando",
           Compile("public class Main { public static void main(char[][] a) { int b = sizeof(int); } }", "Main.vy"), true);
    Expect("sizeof(variavel) em if const (sizeof(char) == 1)",
           Compile("public class Main { public static void main(char[][] a) { char c = 0; if const (sizeof(c) == 1) { } } }", "Main.vy"), true);
    Expect("sizeof(variavel) de int em if const e falso (!= 1)",
           Compile("public class Main { public static void main(char[][] a) { int c = 0; if const (sizeof(c) == 1) { } } }", "Main.vy"), true);
    Expect("regras: const c = sizeof(int); const b = sizeof(c); em if const(b == c)",
           Compile("public class Main { public static void main(char[][] a) { const int c = sizeof(int); const int b = sizeof(c); if const (b == c) { } } }", "Main.vy"), true);
    Expect("int comum (nao const) em if const -> not-constant-expression",
           Compile("public class Main { public static void main(char[][] a) { int c = sizeof(int); int b = sizeof(c); if const (b == c) { } } }", "Main.vy"), false, "not-constant-expression");
    Expect("sizeof de array -> type-mismatch",
           Compile("public class Main { public static void main(char[][] a) { char[] s = \"ab\"; int n = sizeof(s); } }", "Main.vy"), false, "type-mismatch");
    Expect("sizeof de nome desconhecido -> undeclared-identifier",
           Compile("public class Main { public static void main(char[][] a) { int n = sizeof(Desconhecido); } }", "Main.vy"), false, "undeclared-identifier");

    // ---- Namespace de arquivo e de bloco (v5) -------------------------------------------------
    // Arquivo Player.vy: classe Player dentro do namespace nome. Sem entry point (require_entry = false).
    Expect("namespace nome; com classe compila",
           Compile("namespace nome; class Player { public static void Start() { } }", "Player.vy", false), true);
    Expect("acesso qualificado nome.Player.Start() dentro do arquivo",
           Compile("namespace nome; class Player { public static void Start() { } "
                   "public static void Run() { nome.Player.Start(); } }", "Player.vy", false), true);
    Expect("membro inexistente via nome.Player.Missing() -> erro",
           Compile("namespace nome; class Player { public static void Run() { nome.Player.Missing(); } }",
                   "Player.vy", false), false);
    Expect("namespace de bloco com classe compila",
           Compile("namespace nome { class Player { public static void Start() { } } }", "Player.vy", false), true);
    Expect("public class dentro de namespace de arquivo -> invalid-namespace",
           Compile("namespace nome; public class Main { public static void main() { } }", "Main.vy"),
           false, "invalid-namespace");
    Expect("public class dentro de bloco de namespace -> invalid-namespace",
           Compile("namespace nome { public class Main { public static void main() { } } }", "Main.vy"),
           false, "invalid-namespace");
    Expect("namespace de arquivo depois de declaracao -> invalid-namespace",
           Compile("class Player { } namespace nome;", "Player.vy", false), false, "invalid-namespace");
    Expect("dois namespace de arquivo -> invalid-namespace",
           Compile("namespace nome; namespace outro; class Player { }", "Player.vy", false),
           false, "invalid-namespace");
    Expect("namespace com nome composto -> invalid-namespace",
           Compile("namespace a.b; class Player { }", "Player.vy", false), false, "invalid-namespace");
    Expect("namespace sem public continua sem entry point obrigatorio",
           Compile("public class Main { public static void main(char[][] a) { } } namespace nome { }", "Main.vy"),
           true);

    // ---- Operator overloads: 'overload OP (ARGS) { BLOCK }' in class members -----------------------
    Expect("overload with declared return type resolves a + b",
           Compile("public class Main { public int overload +(Main o) { return 7; } public static void main(char[][] argv) { Main a = new Main(); Main b = new Main(); int r = a + b; } }", "Main.vy"),
           true);
    Expect("overload with fields in its body",
           Compile("public class Main { private int x = 0; public Main(int v) { x = v; } public int overload +(Main other) { return x + other.x; } public static void main(char[][] argv) { Main a = new Main(1); Main b = new Main(2); int r = a + b; } }", "Main.vy"),
           true);
    Expect("compound overload resolves a += b",
           Compile("public class Main { public overload +=(Main v) { } public static void main(char[][] argv) { Main a = new Main(); Main b = new Main(); a += b; } }", "Main.vy"),
           true);
    Expect("binary operator without overload on class -> type-mismatch",
           Compile("public class Main { public static void main(char[][] argv) { Main a = new Main(); Main b = new Main(); int r = a + b; } }", "Main.vy"),
           false, "type-mismatch");
    Expect("overload operand of wrong type -> type-mismatch",
           Compile("public class Main { public int overload +(Main o) { return 7; } public static void main(char[][] argv) { Main a = new Main(); int r = a + 5; } }", "Main.vy"),
           false, "type-mismatch");
    Expect("overload with two parameters -> invalid-arguments",
           Compile("public class Main { public int overload +(Main o, Main p) { return 7; } public static void main(char[][] argv) { } }", "Main.vy"),
           false, "invalid-arguments");
    Expect("static overload -> invalid-modifier",
           Compile("public class Main { public static int overload +(Main o) { return 7; } public static void main(char[][] argv) { } }", "Main.vy"),
           false, "invalid-modifier");
    Expect("overload without return type returning a value -> invalid-return",
           Compile("public class Main { public overload +(Main o) { return 7; } public static void main(char[][] argv) { } }", "Main.vy"),
           false, "invalid-return");
    Expect("compound assignment on class without overload -> invalid-assignment",
           Compile("public class Main { public static void main(char[][] argv) { Main a = new Main(); Main b = new Main(); a += b; } }", "Main.vy"),
           false, "invalid-assignment");

    std::cout << (failures == 0 ? "ALL OK" : "FAILURES") << "\n";
    return failures == 0 ? 0 : 1;
}
