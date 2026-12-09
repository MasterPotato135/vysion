#include <sema/entry_point.hpp>
#include <sema/resolver.hpp>
#include <cctype>

namespace vysionc
{
    namespace
    {
        void Collect(const nodes::node& node, std::vector<const nodes::ClassDecl*>& out)
        {
            if(node.id == vysionc::AstIds::NAMESPACE_DECL)
            {
                const auto& ns = static_cast<const nodes::NamespaceDecl&>(node);
                for(const auto& inner : ns.declarations)
                {
                    if(inner)
                    {
                        Collect(*inner, out);
                    }
                }
                return;
            }
            if(const nodes::ClassDecl* cls = Resolver::As_Class(node))
            {
                out.push_back(cls);
            }
        }

        bool Equal_Ignore_Case(const std::string& a, const std::string& b)
        {
            if(a.size() != b.size())
            {
                return false;
            }
            for(std::size_t i = 0; i < a.size(); ++i)
            {
                if(std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
                {
                    return false;
                }
            }
            return true;
        }

        // char[][] (nenhum ponteiro ou referência).
        bool Is_Argv(const nodes::item& parameter)
        {
            const nodes::Type* type = parameter.t.get();
            return type != nullptr && type->base == LexerIds::CHAR && type->arrays == 2 &&
                   type->pointers == 0 && type->references == 0 && !parameter.is_varg;
        }

        bool Returns_Void(const nodes::FuncDecl& function)
        {
            const nodes::Type* type = function.return_type.get();
            return type != nullptr && type->base == LexerIds::VOID && type->arrays == 0 &&
                   type->pointers == 0 && type->references == 0;
        }

        // Motivo pelo qual um `main` de classe pública não serve de Entry Point (vazio se serve).
        std::string Signature_Problem(const nodes::FuncDecl& function, const nodes::ClassMember& member)
        {
            std::string problems;
            auto add = [&](const std::string& text)
            {
                problems += problems.empty() ? text : ", " + text;
            };
            if(!member.has_access || member.access != LexerIds::PUBLIC)
            {
                add("deve ser public");
            }
            if(!function.is_static)
            {
                add("deve ser static");
            }
            if(!Returns_Void(function))
            {
                add("deve retornar void");
            }
            const std::size_t count = function.params.size();
            const bool parameters_ok = count == 0 || (count == 1 && function.params[0] && Is_Argv(*function.params[0]));
            if(!parameters_ok)
            {
                add("os parâmetros devem ser () ou (char[][] argv)");
            }
            if(function.is_async || function.is_virtual || function.is_override || function.is_inline)
            {
                add("não pode ser async, virtual, override ou inline");
            }
            return problems;
        }

        struct Candidate
        {
            const nodes::FuncDecl* function = nullptr;
            const nodes::ClassMember* member = nullptr;
            const nodes::ClassDecl* owner = nullptr;
        };

        std::string Signature_Text(const nodes::FuncDecl& function)
        {
            return function.params.empty() ? "main()" : "main(char[][] argv)";
        }
    }

    std::string EntryPoint::Stem_Of(const std::string& path)
    {
        std::size_t start = path.find_last_of("/\\");
        std::string name = start == std::string::npos ? path : path.substr(start + 1);
        std::size_t dot = name.find_last_of('.');
        if(dot != std::string::npos && dot != 0)
        {
            name.erase(dot);
        }
        return name;
    }

    void EntryPoint::Collect_Classes(const Program& program, std::vector<const nodes::ClassDecl*>& out)
    {
        for(const auto& node : program)
        {
            if(node)
            {
                Collect(*node, out);
            }
        }
    }

    void EntryPoint::Check_File(const Program& program, const std::string& source_name, Diagnostics& diagnostics,
                               bool project_mode)
    {
        std::vector<const nodes::ClassDecl*> classes;
        Collect_Classes(program, classes);

        for(std::size_t i = project_mode ? classes.size() : 1; i < classes.size(); ++i)
        {
            diagnostics.Report(Severity::Error, DiagnosticKind::MULTIPLE_CLASSES, classes[i], classes[i]->name,
                               "Somente uma classe é permitida por arquivo: '" + classes[i]->name +
                                   "' não pode ser declarada junto de '" + classes[0]->name + "'.");
        }

        if(project_mode || source_name.empty())
        {
            return;
        }
        const std::string expected = Stem_Of(source_name);
        for(const nodes::ClassDecl* cls : classes)
        {
            // Public class named 'main' is never valid: 'main' is the name of the function, not of a class.
            if(cls->is_public && cls->name == "main")
            {
                diagnostics.Report(Severity::Error, DiagnosticKind::PUBLIC_CLASS_NAMED_MAIN, cls, cls->name,
                                   "A classe pública não pode se chamar 'main'. Use outro nome, por exemplo 'Main'.");
            }
            // The class name must match the file name, ignoring letter case (main.vy <-> class Main).
            if(!Equal_Ignore_Case(cls->name, expected))
            {
                diagnostics.Report(Severity::Error, DiagnosticKind::FILE_CLASS_MISMATCH, cls, cls->name,
                                   "O nome da classe '" + cls->name + "' deve ser igual ao nome do arquivo ('" +
                                       expected + "').");
            }
        }
    }

    void EntryPoint::Check_Entry(const Program& program, bool required, Diagnostics& diagnostics)
    {
        std::vector<const nodes::ClassDecl*> classes;
        Collect_Classes(program, classes);

        std::vector<Candidate> valid;
        std::string hidden;   // main() fora de classe pública: não é Entry Point

        for(const nodes::ClassDecl* cls : classes)
        {
            if(!cls->body)
            {
                continue;
            }
            for(const auto& entry : cls->body->members)
            {
                const auto* member = dynamic_cast<const nodes::ClassMember*>(entry.get());
                if(member == nullptr || !member->member)
                {
                    continue;
                }
                const auto* function = dynamic_cast<const nodes::FuncDecl*>(member->member.get());
                if(function == nullptr || function->name != "main")
                {
                    continue;
                }

                if(!cls->is_public)
                {
                    // Só vira diagnóstico se, no fim, não houver nenhum Entry Point válido.
                    if(function->is_static && hidden.empty())
                    {
                        hidden = cls->name;
                    }
                    continue;
                }

                const std::string problem = Signature_Problem(*function, *member);
                if(!problem.empty())
                {
                    diagnostics.Report(Severity::Error, DiagnosticKind::ENTRY_POINT_INVALID, function, cls->name,
                                       "O Entry Point deve ser 'public static void main()' ou "
                                       "'public static void main(char[][] argv)': " + problem + " (classe '" +
                                           cls->name + "').");
                    continue;
                }
                valid.push_back(Candidate{function, member, cls});
            }
        }

        for(std::size_t i = 1; i < valid.size(); ++i)
        {
            diagnostics.Report(Severity::Error, DiagnosticKind::ENTRY_POINT_DUPLICATE, valid[i].function,
                               valid[i].owner->name + "." + Signature_Text(*valid[i].function),
                               "Entry Point duplicado: " + valid[i].owner->name + "." +
                                   Signature_Text(*valid[i].function) + " já é declarado em " +
                                   valid[0].owner->name + "." + Signature_Text(*valid[0].function) +
                                   ". Só pode existir um main().");
        }

        if(!valid.empty() || !required || diagnostics.Has_Errors_Of(DiagnosticKind::ENTRY_POINT_INVALID))
        {
            return;
        }

        std::string message = "Entry Point não encontrado: declare 'public class <Arquivo>' com "
                              "'public static void main()' ou 'public static void main(char[][] argv)'.";
        if(!hidden.empty())
        {
            message += " A classe '" + hidden + "' possui main(), mas não foi declarada como public e, por isso, "
                       "não pode ser o Entry Point.";
        }
        diagnostics.Report(Severity::Error, DiagnosticKind::ENTRY_POINT_NOT_FOUND, nullptr, "main", message);
    }
}
