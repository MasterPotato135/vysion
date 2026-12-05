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

    bool Sema::Analyze(const std::vector<std::unique_ptr<nodes::node>>& program)
    {
        std::size_t errors_before = __Diagnostics.Count(Severity::Error);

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

        // Passagem 2: herança e análise dos corpos.
        __Validator.Link_Inheritance(__Resolver.Classes());
        __Checker.Check_Program(program);

        return __Diagnostics.Count(Severity::Error) == errors_before;
    }

    const Diagnostics& Sema::Get_Diagnostics() const
    {
        return __Diagnostics;
    }
}
