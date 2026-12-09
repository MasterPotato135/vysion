#include <bytegen/context.hpp>
#include <algorithm>

namespace vysionc
{
    namespace bytegen
    {
        // Initialization order follows the member declaration order.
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
                std::string name = function.name;
                if (function.kind == vysionc::AstIds::CONSTRUCTOR_DECL)
                {
                    // Constructors have no FuncDecl: arity comes from the constructor, the name from its signature.
                    const auto* constructor = static_cast<const nodes::ConstructorDecl*>(function.declaration);
                    info.arity = constructor ? static_cast<uint32_t>(constructor->params.size()) : 0;
                    name = "<constructor>" + function.signature;
                }

                std::vector<std::string> scope;
                if (function.owner != nullptr)
                {
                    scope.push_back(function.owner->name);
                }
                info.mangled = mangler.Function(scope, name, info.arity);
                info.label = labels.Create(info.mangled);
            }
            return info.label;
        }

        bool Context::Add_Function_Export(const std::string& name, LabelId label)
        {
            if(std::any_of(exports.begin(), exports.end(), [&](const PendingExport& item) { return item.name == name; }))
            {
                Error("símbolo exportado duplicado: " + name);
                return false;
            }
            exports.push_back(PendingExport{name, SectionKind::Code, label, 0});
            return true;
        }

        bool Context::Add_Data_Export(const std::string& name, uint32_t offset)
        {
            if(std::any_of(exports.begin(), exports.end(), [&](const PendingExport& item) { return item.name == name; }))
            {
                Error("símbolo exportado duplicado: " + name);
                return false;
            }
            exports.push_back(PendingExport{name, SectionKind::Data, kInvalidLabel, offset});
            return true;
        }

        uint32_t Context::Type_Id(const TypeInfo& type)
        {
            std::string key = types.To_String(type);
            auto found = type_ids.find(key);
            if (found != type_ids.end())
            {
                return found->second;
            }
            uint32_t id = static_cast<uint32_t>(type_ids.size()) + 1;
            type_ids.emplace(key, id);
            return id;
        }

        void Context::Error(const std::string& message, int line, int column)
        {
            diagnostics.Error(message, line, column);
        }
    }
}
