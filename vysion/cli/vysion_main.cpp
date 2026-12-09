// vysion: links VYSN bytecode (.vys/.vms) into a PE executable or DLL (Windows x86-64).
//
//   vysion -h                     show help
//   vysion -v                     show version
//   vysion build <file.vys>       write <file>.exe next to the bytecode
//   vysion library <file.vms>     write <file>.dll next to the bytecode
//   vysion -c <file.vys>          (not implemented yet)
//   vysion -asm <file.vys>        (not implemented yet)

#include <bytegen/diagnostics.hpp>
#include <linker/linker.hpp>

#include <cstdio>
#include <filesystem>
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
                     "  vysion build <arquivo.vys> [--target exe|dll] [-o arquivo]\n"
                     "  vysion library <arquivo.vms> [-o arquivo.dll]\n"
                     "  vysion -c <arquivo.vys>       gera objeto .o (ainda não implementado)\n"
                     "  vysion -asm <arquivo.vys>     gera assembly (ainda não implementado)\n");
    }

    std::string Output_Path(const std::string& input, const std::string& extension)
    {
        std::size_t slash = input.find_last_of("/\\");
        std::size_t dot = input.find_last_of('.');
        if (dot == std::string::npos || (slash != std::string::npos && dot < slash))
        {
            return input + extension;
        }
        return input.substr(0, dot) + extension;
    }

    std::string Display_Name(const std::string& input)
    {
        std::size_t slash = input.find_last_of("/\\");
        return slash == std::string::npos ? input : input.substr(slash + 1);
    }

    int Build(const std::string& input, const std::string& requested_output,
              vysionc::linker::OutputKind output_kind)
    {
        std::ifstream in(input, std::ios::binary);
        if (!in)
        {
            std::fprintf(stderr, "vysion: erro: não foi possível ler '%s'\n", input.c_str());
            return 1;
        }
        std::vector<uint8_t> bytecode((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());

        const std::string output = requested_output.empty()
                                       ? Output_Path(input, output_kind == vysionc::linker::OutputKind::DynamicLibrary
                                                                ? ".dll" : ".exe")
                                       : requested_output;
        vysionc::bytegen::GenDiagnostics diagnostics;
        std::vector<uint8_t> executable;
        vysionc::linker::Target target;
        target.output = output_kind;
        target.output_name = std::filesystem::path(output).filename().string();
        if (!vysionc::linker::Link(bytecode, target, executable, diagnostics))
        {
            for (const auto& d : diagnostics.All())
            {
                std::fprintf(stderr, "%s: erro: %s\n", Display_Name(input).c_str(), d.message.c_str());
            }
            return 1;
        }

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
        if (argc < 3)
        {
            std::fprintf(stderr, "vysion: uso: vysion build <arquivo.vys>\n");
            return 2;
        }
        std::string output;
        vysionc::linker::OutputKind kind = vysionc::linker::OutputKind::Executable;
        for(int i = 3; i < argc; ++i)
        {
            const std::string option = argv[i];
            if(option == "-o" && i + 1 < argc)
            {
                output = argv[++i];
            }
            else if(option == "--target" && i + 1 < argc)
            {
                const std::string value = argv[++i];
                if(value == "exe") kind = vysionc::linker::OutputKind::Executable;
                else if(value == "dll") kind = vysionc::linker::OutputKind::DynamicLibrary;
                else
                {
                    std::fprintf(stderr, "vysion: alvo desconhecido '%s'\n", value.c_str());
                    return 2;
                }
            }
            else
            {
                std::fprintf(stderr, "vysion: argumento desconhecido '%s'\n", option.c_str());
                return 2;
            }
        }
        return Build(argv[2], output, kind);
    }
    if(command == "library")
    {
        if(argc < 3)
        {
            std::fprintf(stderr, "vysion: uso: vysion library <arquivo.vms> [-o arquivo.dll]\n");
            return 2;
        }
        std::string output;
        for(int i = 3; i < argc; ++i)
        {
            const std::string option = argv[i];
            if(option == "-o" && i + 1 < argc) output = argv[++i];
            else
            {
                std::fprintf(stderr, "vysion: argumento desconhecido '%s'\n", option.c_str());
                return 2;
            }
        }
        return Build(argv[2], output, vysionc::linker::OutputKind::DynamicLibrary);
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
