// vysion: turns VYSN bytecode (.vys) into a native executable (.exe, Windows x86-64).
//
//   vysion -h                     show help
//   vysion -v                     show version
//   vysion build <file.vys>       write <file>.exe next to the bytecode
//   vysion -c <file.vys>          (not implemented yet)
//   vysion -asm <file.vys>        (not implemented yet)

#include <bytegen/diagnostics.hpp>
#include <linker/linker.hpp>

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
    constexpr const char* kVersion = "vysion 0.2.0";

    void Print_Usage(std::FILE* out)
    {
        std::fprintf(out,
                     "uso:\n"
                     "  vysion -h                     mostra esta ajuda\n"
                     "  vysion -v                     mostra a versão\n"
                     "  vysion build <arquivo.vys>    gera o executável (<arquivo>.exe)\n"
                     "  vysion -c <arquivo.vys>       gera objeto .o (ainda não implementado)\n"
                     "  vysion -asm <arquivo.vys>     gera assembly (ainda não implementado)\n");
    }

    std::string Output_Path(const std::string& input)
    {
        std::size_t slash = input.find_last_of("/\\");
        std::size_t dot = input.find_last_of('.');
        if (dot == std::string::npos || (slash != std::string::npos && dot < slash))
        {
            return input + ".exe";
        }
        return input.substr(0, dot) + ".exe";
    }

    std::string Display_Name(const std::string& input)
    {
        std::size_t slash = input.find_last_of("/\\");
        return slash == std::string::npos ? input : input.substr(slash + 1);
    }

    int Build(const std::string& input)
    {
        std::ifstream in(input, std::ios::binary);
        if (!in)
        {
            std::fprintf(stderr, "vysion: erro: não foi possível ler '%s'\n", input.c_str());
            return 1;
        }
        std::vector<uint8_t> bytecode((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());

        vysionc::bytegen::GenDiagnostics diagnostics;
        std::vector<uint8_t> executable;
        if (!vysionc::linker::Link(bytecode, vysionc::linker::Target{}, executable, diagnostics))
        {
            for (const auto& d : diagnostics.All())
            {
                std::fprintf(stderr, "%s: erro: %s\n", Display_Name(input).c_str(), d.message.c_str());
            }
            return 1;
        }

        const std::string output = Output_Path(input);
        std::ofstream out(output, std::ios::binary);
        if (!out)
        {
            std::fprintf(stderr, "vysion: erro: não foi possível gravar '%s'\n", output.c_str());
            return 1;
        }
        out.write(reinterpret_cast<const char*>(executable.data()), static_cast<std::streamsize>(executable.size()));
        out.close();

        std::printf("%s -> %s (%zu bytes)\n", Display_Name(input).c_str(), Display_Name(output).c_str(),
                    executable.size());
        return 0;
    }

    int Not_Implemented(const char* option)
    {
        std::fprintf(stderr, "vysion: a opção %s ainda não está implementada nesta versão.\n", option);
        return 3;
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
            std::fprintf(stderr, "vysion: uso: vysion build <arquivo.vys>\n");
            return 2;
        }
        return Build(argv[2]);
    }
    if (command == "-c")
    {
        return Not_Implemented("-c");
    }
    if (command == "-asm")
    {
        return Not_Implemented("-asm");
    }

    std::fprintf(stderr, "vysion: opção desconhecida '%s'\n", command.c_str());
    Print_Usage(stderr);
    return 2;
}
