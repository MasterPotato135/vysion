// vysionc: compiles Vysion source (.vy) to VYSN bytecode (.vys).
//
//   vysionc -h                    show help
//   vysionc -v                    show version
//   vysionc build <file.vy>       write <file>.vys next to the source

#include <ast/ast.hpp>
#include <bytegen/bytegen.hpp>
#include <lexer/tokenizer.hpp>
#include <preprocessor/pre.h>
#include <sema/sema.hpp>

#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    constexpr const char* kVersion = "vysionc 0.2.0";

    void Print_Usage(std::FILE* out)
    {
        std::fprintf(out,
                     "uso:\n"
                     "  vysionc -h                    mostra esta ajuda\n"
                     "  vysionc -v                    mostra a versão\n"
                     "  vysionc build <arquivo.vy>    converte o fonte para bytecode (<arquivo>.vys)\n");
    }

    bool Read_File(const std::string& path, std::string& content)
    {
        std::ifstream in(path, std::ios::binary);
        if (!in)
        {
            return false;
        }
        std::stringstream buffer;
        buffer << in.rdbuf();
        content = buffer.str();
        return true;
    }

    // Output path: same folder and base name as the source, with the extension replaced by .vys.
    std::string Output_Path(const std::string& input)
    {
        std::size_t slash = input.find_last_of("/\\");
        std::size_t dot = input.find_last_of('.');
        if (dot == std::string::npos || (slash != std::string::npos && dot < slash))
        {
            return input + ".vys";
        }
        return input.substr(0, dot) + ".vys";
    }

    // File name without its folder, used in diagnostic messages.
    std::string Display_Name(const std::string& input)
    {
        std::size_t slash = input.find_last_of("/\\");
        return slash == std::string::npos ? input : input.substr(slash + 1);
    }

    int Build(const std::string& input)
    {
        std::string source;
        if (!Read_File(input, source))
        {
            std::fprintf(stderr, "vysionc: erro: não foi possível ler '%s'\n", input.c_str());
            return 1;
        }
        const std::string name = Display_Name(input);

        // 1) Preprocessing: strip comments.
        vysionc::preprocessor pre(source);
        const std::string clean = pre.remove_comments();

        // 2) Lexing and parsing.
        vysionc::tokenizer lexer;
        vysionc::Tokens tokens = lexer(clean);
        vysionc::Ast ast(tokens);
        std::unique_ptr<vysionc::nodes::node> root = ast.program();
        if (!root)
        {
            std::fprintf(stderr, "%s: erro: código com erro de sintaxe\n", name.c_str());
            return 1;
        }
        auto& program = static_cast<vysionc::nodes::Program&>(*root);

        // 3) Semantic analysis (class name, entry point, types, identifiers).
        vysionc::Sema sema;
        sema.Set_Require_Entry_Point(true);
        const bool semantic_ok = sema.Analyze(program.declarations, input);
        for (const vysionc::Diagnostic& d : sema.Get_Diagnostics().Filter(vysionc::Severity::Error))
        {
            if (d.location.line > 0)
            {
                std::fprintf(stderr, "%s:%d:%d: erro [%s]: %s\n", name.c_str(), d.location.line, d.location.column,
                             vysionc::To_String(d.kind), d.message.c_str());
            }
            else
            {
                std::fprintf(stderr, "%s: erro [%s]: %s\n", name.c_str(), vysionc::To_String(d.kind),
                             d.message.c_str());
            }
        }
        if (!semantic_ok)
        {
            return 1;
        }

        // 4) Bytecode generation.
        vysionc::bytegen::ByteGen generator(sema.Get_Resolver());
        if (!generator.Generate(program))
        {
            for (const auto& d : generator.Diagnostics().All())
            {
                if (d.severity == vysionc::bytegen::GenSeverity::Error)
                {
                    std::fprintf(stderr, "%s: erro: %s\n", name.c_str(), d.message.c_str());
                }
            }
            return 1;
        }

        // 5) Write the .vys container.
        const std::string output = Output_Path(input);
        std::ofstream out(output, std::ios::binary);
        if (!out)
        {
            std::fprintf(stderr, "vysionc: erro: não foi possível gravar '%s'\n", output.c_str());
            return 1;
        }
        const auto& bytes = generator.Binary();
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        out.close();

        std::printf("%s -> %s (%zu bytes)\n", name.c_str(), Display_Name(output).c_str(), bytes.size());
        return 0;
    }
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        Print_Usage(stderr);
        return 2;
    }

    const std::string command = argv[1];
    if (command == "-h" || command == "--help")
    {
        Print_Usage(stdout);
        return 0;
    }
    if (command == "-v" || command == "--version")
    {
        std::printf("%s\n", kVersion);
        return 0;
    }
    if (command == "build")
    {
        if (argc != 3)
        {
            std::fprintf(stderr, "vysionc: uso: vysionc build <arquivo.vy>\n");
            return 2;
        }
        return Build(argv[2]);
    }

    std::fprintf(stderr, "vysionc: opção desconhecida '%s'\n", command.c_str());
    Print_Usage(stderr);
    return 2;
}
