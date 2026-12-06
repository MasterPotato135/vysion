#include <bytegen/context.hpp>

namespace vysionc
{
    namespace bytegen
    {
        // A ordem de inicialização segue a ordem de declaração dos membros.
        Context::Context(const Resolver& resolver_ref, NameMangler::Mode mode)
            : resolver(resolver_ref),
              types(resolver_ref),
              mangler(mode),
              diagnostics(),
              image(),
              labels(),
              emitter(image.Get(SectionKind::Code), labels, diagnostics),
              symbols()
        {
        }

        LabelId Context::Function_Label(const Symbol& function)
        {
            SymbolInfo& info = symbols.Get_Or_Create(&function);
            if (info.label == kInvalidLabel)
            {
                const nodes::FuncDecl* declaration = function.Function();
                info.kind = SymbolKind::Function;
                info.arity = declaration ? static_cast<uint32_t>(declaration->params.size()) : 0;

                std::vector<std::string> scope;
                if (function.owner != nullptr)
                {
                    scope.push_back(function.owner->name);
                }
                info.mangled = mangler.Function(scope, function.name, info.arity);
                info.label = labels.Create(info.mangled);
            }
            return info.label;
        }

        void Context::Error(const std::string& message, int line, int column)
        {
            diagnostics.Error(message, line, column);
        }
    }
}
