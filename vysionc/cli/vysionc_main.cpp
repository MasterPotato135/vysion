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
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_set>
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

    // File name without its folder, used in diagnostic messages.
    std::string Display_Name(const std::string& input)
    {
        std::size_t slash = input.find_last_of("/\\");
        return slash == std::string::npos ? input : input.substr(slash + 1);
    }

    void Collect_Imports(const vysionc::nodes::node& node, std::vector<std::string>& out)
    {
        if(node.id == vysionc::vysionc::AstIds::IMPORT_DECL)
        {
            const auto& import = static_cast<const vysionc::nodes::ImportDecl&>(node);
            if(import.path)
            {
                std::string name;
                for(const std::string& part : import.path->Names)
                {
                    if(!name.empty()) name += '.';
                    name += part;
                }
                if(!name.empty()) out.push_back(std::move(name));
            }
            return;
        }
        if(node.id == vysionc::vysionc::AstIds::NAMESPACE_DECL)
        {
            const auto& ns = static_cast<const vysionc::nodes::NamespaceDecl&>(node);
            for(const auto& child : ns.declarations)
                if(child) Collect_Imports(*child, out);
        }
    }

    bool Contains_Module_Decl(const vysionc::nodes::node& node)
    {
        if(node.id == vysionc::vysionc::AstIds::MODULE_DECL) return true;
        if(node.id == vysionc::vysionc::AstIds::NAMESPACE_DECL)
        {
            const auto& ns = static_cast<const vysionc::nodes::NamespaceDecl&>(node);
            for(const auto& child : ns.declarations)
                if(child && Contains_Module_Decl(*child)) return true;
        }
        return false;
    }

    std::filesystem::path Resolve_Import_Path(const std::filesystem::path& root,
                                               const std::filesystem::path& importer,
                                               const std::string& package)
    {
        std::string relative = package;
        for(char& c : relative) if(c == '.') c = std::filesystem::path::preferred_separator;
        const std::filesystem::path base = root / relative;
        std::vector<std::filesystem::path> candidates;
        if(!importer.extension().empty()) candidates.emplace_back(base.string() + importer.extension().string());
        candidates.emplace_back(base.string() + ".vy");
        candidates.emplace_back(base.string() + ".vys");
        for(const auto& candidate : candidates)
        {
            std::error_code ec;
            if(std::filesystem::is_regular_file(candidate, ec)) return candidate;
        }
        return {};
    }

    bool Load_Project_File(const std::filesystem::path& path, const std::filesystem::path& project_root,
                           std::unordered_set<std::string>& active, std::unordered_set<std::string>& loaded,
                           std::vector<std::unique_ptr<vysionc::nodes::node>>& declarations)
    {
        std::error_code ec;
        std::filesystem::path canonical = std::filesystem::weakly_canonical(path, ec);
        if(ec) canonical = std::filesystem::absolute(path, ec).lexically_normal();
        const std::string key = canonical.string();
        if(active.count(key))
        {
            std::fprintf(stderr, "vysionc: erro: dependência circular ao importar '%s'\n", key.c_str());
            return false;
        }
        if(loaded.count(key)) return true;

        std::string source;
        if(!Read_File(key, source))
        {
            std::fprintf(stderr, "vysionc: erro: não foi possível ler '%s'\n", key.c_str());
            return false;
        }
        vysionc::preprocessor pre(source);
        const std::string clean = pre.remove_comments();
        vysionc::tokenizer lexer;
        vysionc::Tokens tokens = lexer(clean);
        vysionc::Ast ast(tokens);
        auto root = ast.program();
        if(!root)
        {
            std::fprintf(stderr, "%s: erro: código com erro de sintaxe\n", key.c_str());
            return false;
        }
        auto& program = static_cast<vysionc::nodes::Program&>(*root);
        active.insert(key);
        std::vector<std::string> imports;
        for(const auto& declaration : program.declarations)
            if(declaration) Collect_Imports(*declaration, imports);
        for(const std::string& package : imports)
        {
            std::filesystem::path imported = Resolve_Import_Path(project_root, canonical, package);
            if(imported.empty())
            {
                std::fprintf(stderr, "%s: erro: package '%s' não encontrado sob '%s'\n", key.c_str(),
                             package.c_str(), project_root.string().c_str());
                active.erase(key);
                return false;
            }
            if(!Load_Project_File(imported, project_root, active, loaded, declarations))
            {
                active.erase(key);
                return false;
            }
        }
        for(auto& declaration : program.declarations) declarations.push_back(std::move(declaration));
        active.erase(key);
        loaded.insert(key);
        return true;
    }

    int Build(const std::string& input)
    {
        const std::string name = Display_Name(input);
        const std::filesystem::path input_path = std::filesystem::absolute(input).lexically_normal();
        std::unordered_set<std::string> active;
        std::unordered_set<std::string> loaded;
        vysionc::nodes::Program program;
        if(!Load_Project_File(input_path, input_path.parent_path(), active, loaded, program.declarations))
        {
            return 1;
        }
        bool module_mode = false;
        for(const auto& declaration : program.declarations)
            if(declaration && Contains_Module_Decl(*declaration)) module_mode = true;

        // 3) Semantic analysis (class name, entry point, types, identifiers).
        vysionc::Sema sema;
        sema.Set_Require_Entry_Point(!module_mode);
        const bool semantic_ok = sema.Analyze(program.declarations, input, loaded.size() > 1 || module_mode);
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
        vysionc::bytegen::ByteGen generator(
            sema.Get_Resolver(), module_mode ? vysionc::bytegen::NameMangler::Mode::KeepNames
                                             : vysionc::bytegen::NameMangler::Mode::Mangled);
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
        std::filesystem::path output_file(input);
        output_file.replace_extension(module_mode ? ".vms" : ".vys");
        const std::string output = output_file.string();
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
