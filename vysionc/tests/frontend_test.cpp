// Frontend test: lexer -> AST -> sema, with the source name passed explicitly.
// Build (from the repository root):
//   g++ -std=c++17 -I . -I vysion -I vysionc vysionc/tests/frontend_test.cpp <vysionc/*.cpp except tests> -o frontend_test
#include <ast/ast.hpp>
#include <lexer/tokenizer.hpp>
#include <lexer/lexer_tables.hpp>
#include <sema/sema.hpp>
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

    std::cout << (failures == 0 ? "ALL OK" : "FAILURES") << "\n";
    return failures == 0 ? 0 : 1;
}
