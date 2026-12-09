#include <sema/entry_point.hpp>
#include <sema/sema.hpp>

namespace vysionc
{
    Sema::Sema()
        : __Resolver(__Diagnostics),
          __Validator(__Resolver, __Diagnostics),
          __Checker(__Resolver, __Validator, __Diagnostics)
    {
    }

    Sema::~Sema() = default;

    void Sema::Register_Location(const nodes::node* node, SourceLocation location)
    {
        __Diagnostics.Register_Location(node, location);
    }

    void Sema::Set_Require_Entry_Point(bool required)
    {
        __Require_Entry = required;
    }

    bool Sema::Analyze(const std::vector<std::unique_ptr<nodes::node>>& program, const std::string& source_name,
                       bool project_mode)
    {
        std::size_t errors_before = __Diagnostics.Count(Severity::Error);

        // Estrutura do arquivo: uma classe por arquivo, com o nome do arquivo.
        EntryPoint::Check_File(program, source_name, __Diagnostics, project_mode);

        // Passagem 1: escopo global e declarações (permite referências antecipadas).
        __Resolver.Reset();
        for(const auto& node : program)
        {
            if(node)
            {
                __Validator.Validate_Global_Scope(*node);
                __Resolver.Declare_Top_Level(*node);
            }
        }
        __Resolver.Validate_Typedefs();

        // Passagem 2: herança e análise dos corpos.
        __Validator.Link_Inheritance(__Resolver.Classes());
        __Validator.Link_Interfaces(__Resolver.Interfaces());
        __Checker.Check_Program(program);

        // Entry Point: public class + public static void main() | main(char[][] argv).
        EntryPoint::Check_Entry(program, __Require_Entry, __Diagnostics);

        return __Diagnostics.Count(Severity::Error) == errors_before;
    }

    const Diagnostics& Sema::Get_Diagnostics() const
    {
        return __Diagnostics;
    }

    Resolver& Sema::Get_Resolver()
    {
        return __Resolver;
    }

    const Resolver& Sema::Get_Resolver() const
    {
        return __Resolver;
    }
}
