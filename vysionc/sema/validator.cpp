#include <sema/validator.hpp>
#include <algorithm>
#include <functional>
#include <set>

namespace vysionc
{
    namespace
    {
        bool Same_Type(const nodes::Type* left, const nodes::Type* right)
        {
            if(left == nullptr || right == nullptr)
                return left == right;
            if(left->base != right->base || left->pointers != right->pointers ||
               left->references != right->references || left->arrays != right->arrays ||
               left->is_const != right->is_const || left->args.size() != right->args.size())
                return false;
            if(static_cast<bool>(left->name) != static_cast<bool>(right->name))
                return false;
            if(left->name && left->name->Names != right->name->Names)
                return false;
            for(std::size_t i = 0; i < left->args.size(); ++i)
                if(!Same_Type(left->args[i].get(), right->args[i].get()))
                    return false;
            return true;
        }

        bool Same_Interface_Contract(const nodes::FuncDecl& implementation, const nodes::FuncDecl& required)
        {
            if(implementation.is_static != required.is_static ||
               implementation.is_async != required.is_async ||
               implementation.is_sync != required.is_sync ||
               implementation.is_yield != required.is_yield ||
               implementation.params.size() != required.params.size() ||
               !Same_Type(implementation.return_type.get(), required.return_type.get()))
            {
                return false;
            }

            for(std::size_t i = 0; i < implementation.params.size(); ++i)
            {
                const auto& actual = implementation.params[i];
                const auto& expected = required.params[i];
                if(!actual || !expected || actual->is_mut != expected->is_mut ||
                   actual->is_varg != expected->is_varg || !Same_Type(actual->t.get(), expected->t.get()))
                {
                    return false;
                }
            }
            return true;
        }

        bool Reaches(const Symbol& from, const Symbol& target, std::set<const Symbol*>& visited)
        {
            for(const Symbol* base : from.bases)
            {
                if(base == &target)
                {
                    return true;
                }
                if(visited.insert(base).second && Reaches(*base, target, visited))
                {
                    return true;
                }
            }
            return false;
        }
    }

    Validator::Validator(Resolver& resolver, Diagnostics& diagnostics)
        : __Resolver(resolver), __Diagnostics(diagnostics)
    {
    }

    // Toda classe pública é entry point: ela não pode ficar dentro de um namespace.
    void Validator::Check_Public_In_Namespace(const nodes::node& node)
    {
        const nodes::ClassDecl* cls = Resolver::As_Class(node);
        if(cls && cls->is_public)
        {
            __Diagnostics.Report(Severity::Error, DiagnosticKind::INVALID_NAMESPACE, cls, cls->name,
                                 "A classe pública '" + cls->name + "' não pode ficar dentro de um namespace: " +
                                 "ela é o entry point do programa.");
        }
    }

    bool Validator::Validate_Global_Scope(const nodes::node& node)
    {
        if(node.id != vysionc::AstIds::NAMESPACE_DECL)
        {
            if(__File_Namespace)
            {
                Check_Public_In_Namespace(node);
            }
            __Other_Declarations = true;
        }

        switch(node.id)
        {
            case vysionc::AstIds::NAMESPACE_DECL:
            {
                const auto& ns = static_cast<const nodes::NamespaceDecl&>(node);
                if(!ns.name || ns.name->Names.size() != 1)
                {
                    __Diagnostics.Report(Severity::Error, DiagnosticKind::INVALID_NAMESPACE, &node, "",
                                         "Um namespace deve ter um único nome nesta versão.");
                    return false;
                }
                if(!ns.is_file_level)
                {
                    bool valid = true;
                    for(const auto& inner : ns.declarations)
                    {
                        if(!inner)
                        {
                            continue;
                        }
                        Check_Public_In_Namespace(*inner);
                        valid = Validate_Global_Scope(*inner) && valid;
                    }
                    return valid;
                }
                if(__File_Namespace)
                {
                    __Diagnostics.Report(Severity::Error, DiagnosticKind::INVALID_NAMESPACE, &node, ns.name->Names[0],
                                         "O arquivo já declara um namespace; use apenas um 'namespace nome;'.");
                    return false;
                }
                if(__Other_Declarations)
                {
                    __Diagnostics.Report(Severity::Error, DiagnosticKind::INVALID_NAMESPACE, &node, ns.name->Names[0],
                                         "O 'namespace nome;' deve ser a primeira declaração do arquivo.");
                    return false;
                }
                __File_Namespace = true;
                return true;
            }

            case vysionc::AstIds::VAR_DECL:
            case vysionc::AstIds::VOLATILE_DECL:
            case vysionc::AstIds::CLASS_DECL:
            case vysionc::AstIds::STRUCT_DECL:
            case vysionc::AstIds::SEALED_DECL:
            case vysionc::AstIds::PARTIAL_DECL:
            case vysionc::AstIds::ENUM_DECL:
            case vysionc::AstIds::UNION_DECL:
            case vysionc::AstIds::INTERFACE_DECL:
            case vysionc::AstIds::IMPORT_DECL:
            case vysionc::AstIds::MODULE_DECL:
            case vysionc::AstIds::TYPEDEF_DECL:
            case vysionc::AstIds::UNIQUE_DECL:
            case vysionc::AstIds::TEMPLATE_DECL:
                return true;

            case vysionc::AstIds::STATEMENT:
                return false;

            default:
            {
                std::string element;
                std::string what = Describe_Global_Violation(node, element);
                __Diagnostics.Report(Severity::Error, DiagnosticKind::GLOBAL_SCOPE_VIOLATION, &node, element,
                                     "Não é permitido declarar " + what +
                                     " no escopo global; apenas classes, enums, unions, interfaces, typedefs e variáveis globais são aceitas.");
                return false;
            }
        }
    }

    // Herança entre interfaces: só interfaces podem ser base de interfaces.
    void Validator::Link_Interfaces(const std::vector<Symbol*>& interfaces)
    {
        for(Symbol* iface : interfaces)
        {
            const nodes::InterfaceDecl* decl = static_cast<const nodes::InterfaceDecl*>(iface->declaration);
            for(const auto& base : decl->bases)
            {
                if(!base)
                {
                    continue;
                }

                std::string name = Resolver::Join(base->Names);
                Symbol* target = nullptr;
                for(Symbol* candidate : __Resolver.Resolve_Path(base->Names, iface->home))
                {
                    if(candidate->kind == vysionc::AstIds::INTERFACE_DECL)
                    {
                        target = candidate;
                        break;
                    }
                }

                if(!target)
                {
                    __Diagnostics.Report(Severity::Error, DiagnosticKind::UNDECLARED_IDENTIFIER, decl, name,
                                         "A interface base '" + name + "' não foi declarada como interface.");
                    continue;
                }

                if(target == iface)
                {
                    __Diagnostics.Report(Severity::Error, DiagnosticKind::INVALID_INHERITANCE, decl, name,
                                         "A interface '" + iface->name + "' não pode herdar de si mesma.");
                    continue;
                }

                iface->bases.push_back(target);
            }
        }

        for(Symbol* iface : interfaces)
        {
            std::set<const Symbol*> visited;
            if(Reaches(*iface, *iface, visited))
            {
                __Diagnostics.Report(Severity::Error, DiagnosticKind::INVALID_INHERITANCE, iface->declaration,
                                     iface->name, "Herança cíclica envolvendo a interface '" + iface->name + "'.");
            }
        }
    }

    void Validator::Link_Inheritance(const std::vector<Symbol*>& classes)
    {
        for(Symbol* cls : classes)
        {
            const nodes::ClassDecl* decl = cls->Class();
            if(!decl)
            {
                continue;
            }

            for(const auto& base : decl->bases)
            {
                if(!base)
                {
                    continue;
                }

                std::string name = Resolver::Join(base->Names);
                Symbol* target = nullptr;
                for(Symbol* candidate : __Resolver.Resolve_Path(base->Names, cls->home))
                {
                    if(candidate->Is_Type())
                    {
                        target = candidate;
                        break;
                    }
                }

                if(!target)
                {
                    __Diagnostics.Report(Severity::Error, DiagnosticKind::UNDECLARED_IDENTIFIER, decl, name,
                                         "A classe base '" + name + "' não foi declarada.");
                    continue;
                }

                if(target == cls)
                {
                    __Diagnostics.Report(Severity::Error, DiagnosticKind::INVALID_INHERITANCE, decl, name,
                                         "A classe '" + cls->name + "' não pode herdar de si mesma.");
                    continue;
                }

                if(target->is_sealed)
                {
                    __Diagnostics.Report(Severity::Error, DiagnosticKind::INVALID_INHERITANCE, decl, name,
                                         "A classe '" + name + "' é sealed e não pode ser herdada.");
                    continue;
                }

                cls->bases.push_back(target);
            }
        }

        for(Symbol* cls : classes)
        {
            std::set<const Symbol*> visited;
            if(Reaches(*cls, *cls, visited))
            {
                __Diagnostics.Report(Severity::Error, DiagnosticKind::INVALID_INHERITANCE, cls->declaration,
                                     cls->name, "Herança cíclica envolvendo a classe '" + cls->name + "'.");
            }
        }
    }

    void Validator::Validate_Class(const Symbol& cls)
    {
        const nodes::ClassDecl* decl = cls.Class();
        if(!decl || !decl->body)
        {
            return;
        }

        std::set<const Symbol*> checked_interfaces;
        std::vector<const nodes::FuncDecl*> checked_contracts;
        std::function<void(const Symbol&)> validate_interface = [&](const Symbol& iface) {
            if(!checked_interfaces.insert(&iface).second || !iface.declaration ||
               iface.declaration->id != vysionc::AstIds::INTERFACE_DECL)
                return;
            const auto& interface_decl = static_cast<const nodes::InterfaceDecl&>(*iface.declaration);
            if(interface_decl.body && interface_decl.body->id == vysionc::AstIds::INTERFACE_BODY)
            {
                const auto& interface_body = static_cast<const nodes::InterfaceBody&>(*interface_decl.body);
                for(const auto& required : interface_body.signatures)
                {
                    if(!required)
                        continue;
                    const Symbol* expected = __Resolver.Symbol_Of(required.get());
                    std::vector<Symbol*> candidates = __Resolver.Find_Members(cls, required->name);
                    bool implemented = false;
                    for(const Symbol* candidate : candidates)
                    {
                        const nodes::FuncDecl* method = candidate ? candidate->Function() : nullptr;
                        if(!method || !candidate->owner ||
                           candidate->owner->kind == vysionc::AstIds::INTERFACE_DECL ||
                           candidate->access != LexerIds::PUBLIC)
                            continue;
                        if(expected && candidate->signature == expected->signature &&
                           Same_Interface_Contract(*method, *required))
                        {
                            implemented = true;
                            break;
                        }
                    }
                    bool duplicate_contract = std::any_of(
                        checked_contracts.begin(), checked_contracts.end(), [&](const nodes::FuncDecl* previous) {
                            return previous && previous->name == required->name &&
                                   Same_Interface_Contract(*previous, *required);
                        });
                    if(!implemented && !duplicate_contract)
                    {
                        __Diagnostics.Report(Severity::Error, DiagnosticKind::INVALID_INTERFACE,
                                             decl, required->name,
                                             "A classe '" + cls.name + "' nÃ£o implementa " + iface.name +
                                                 "::" + required->name + " com a assinatura declarada.");
                    }
                    checked_contracts.push_back(required.get());
                }
            }
            for(const Symbol* base : iface.bases)
                if(base && base->kind == vysionc::AstIds::INTERFACE_DECL)
                    validate_interface(*base);
        };
        for(const Symbol* base : cls.bases)
            if(base && base->kind == vysionc::AstIds::INTERFACE_DECL)
                validate_interface(*base);

        int destructors = 0;
        for(const auto& member : decl->body->members)
        {
            if(!member || member->id != vysionc::AstIds::CLASS_MEMBER)
            {
                continue;
            }

            const auto& class_member = static_cast<const nodes::ClassMember&>(*member);
            if(!class_member.member)
            {
                continue;
            }

            if(class_member.member->id == vysionc::AstIds::FUNC_DECL)
            {
                Validate_Method(static_cast<const nodes::FuncDecl&>(*class_member.member), cls);
            }
            else if(class_member.member->id == vysionc::AstIds::DESTRUCTOR_DECL)
            {
                ++destructors;
                if(destructors > 1)
                {
                    __Diagnostics.Report(Severity::Error, DiagnosticKind::DUPLICATE_DECLARATION,
                                         class_member.member.get(), cls.name,
                                         "A classe '" + cls.name + "' declara mais de um destrutor.");
                }
            }
        }
    }

    void Validator::Validate_Method(const nodes::FuncDecl& method, const Symbol& owner)
    {
        if(method.is_static && method.is_virtual)
        {
            __Diagnostics.Report(Severity::Error, DiagnosticKind::INVALID_MODIFIER, &method, method.name,
                                 "O método '" + method.name + "' não pode ser static e virtual ao mesmo tempo.");
        }
        if(method.is_static && method.is_override)
        {
            __Diagnostics.Report(Severity::Error, DiagnosticKind::INVALID_MODIFIER, &method, method.name,
                                 "O método '" + method.name + "' não pode ser static e override ao mesmo tempo.");
        }
        if(method.is_static && method.is_final)
        {
            __Diagnostics.Report(Severity::Error, DiagnosticKind::INVALID_MODIFIER, &method, method.name,
                                 "O método '" + method.name + "' não pode ser static e final ao mesmo tempo.");
        }
        if(method.is_async && method.is_sync)
        {
            __Diagnostics.Report(Severity::Error, DiagnosticKind::INVALID_MODIFIER, &method, method.name,
                                 "O método '" + method.name + "' não pode ser async e sync ao mesmo tempo.");
        }

        if(!method.is_override)
        {
            return;
        }

        bool found = false;
        for(const Symbol* base : owner.bases)
        {
            for(Symbol* inherited : __Resolver.Find_Members(*base, method.name))
            {
                const nodes::FuncDecl* base_method = inherited->Function();
                if(!base_method || found)
                {
                    continue;
                }

                if(inherited->owner && inherited->owner->kind == vysionc::AstIds::INTERFACE_DECL)
                {
                    // Interface signatures are contracts, not virtual class methods.
                    continue;
                }

                found = true;
                std::string base_name = inherited->owner ? inherited->owner->name : base->name;
                if(base_method->is_final)
                {
                    __Diagnostics.Report(Severity::Error, DiagnosticKind::INVALID_OVERRIDE, &method, method.name,
                                         "O método '" + method.name + "' de '" + base_name +
                                         "' é final e não pode ser sobrescrito.");
                }
                else if(!base_method->is_virtual && !base_method->is_override)
                {
                    __Diagnostics.Report(Severity::Error, DiagnosticKind::INVALID_OVERRIDE, &method, method.name,
                                         "O método '" + method.name + "' de '" + base_name +
                                         "' não é virtual e não pode ser sobrescrito.");
                }
            }
        }

        if(!found)
        {
            __Diagnostics.Report(Severity::Error, DiagnosticKind::INVALID_OVERRIDE, &method, method.name,
                                 "O método '" + method.name + "' não sobrescreve nenhum método de classe base.");
        }
    }

    std::string Validator::Describe_Global_Violation(const nodes::node& node, std::string& element) const
    {
        switch(node.id)
        {
            case vysionc::AstIds::FUNC_DECL:
                element = static_cast<const nodes::FuncDecl&>(node).name;
                return "a função '" + element + "'";

            case vysionc::AstIds::ASYNC_DECL:
            {
                const auto& wrapper = static_cast<const nodes::AsyncDecl&>(node);
                if(wrapper.func)
                {
                    element = wrapper.func->name;
                }
                return "a função assíncrona '" + element + "'";
            }

            case vysionc::AstIds::IF_STATEMENT:
            case vysionc::AstIds::IF_CONST_STATEMENT:
                return "a estrutura de controle 'if'";
            case vysionc::AstIds::FOR_STATEMENT:
                return "a estrutura de controle 'for'";
            case vysionc::AstIds::WHILE_STATEMENT:
                return "a estrutura de controle 'while'";
            case vysionc::AstIds::MATCH_STATEMENT:
                return "a estrutura de controle 'match'";
            case vysionc::AstIds::BLOCK:
                return "um bloco de código";
            case vysionc::AstIds::RETURN_STATEMENT:
                return "a instrução 'return'";

            case vysionc::AstIds::ENUM_DECL:
                element = static_cast<const nodes::EnumDecl&>(node).name;
                return "o enum '" + element + "'";
            case vysionc::AstIds::INTERFACE_DECL:
                element = static_cast<const nodes::InterfaceDecl&>(node).name;
                return "a interface '" + element + "'";
            case vysionc::AstIds::UNION_DECL:
                element = static_cast<const nodes::UnionDecl&>(node).name;
                return "a union '" + element + "'";
            case vysionc::AstIds::NAMESPACE_DECL:
                return "um namespace";
            case vysionc::AstIds::TYPEDEF_DECL:
                element = static_cast<const nodes::TypedefDecl&>(node).alias;
                return "o typedef '" + element + "'";
            case vysionc::AstIds::UNIQUE_DECL:
                return "um typedef";
            case vysionc::AstIds::TEMPLATE_DECL:
                return "um template";
            case vysionc::AstIds::IMPORT_DECL:
                return "um import";
            case vysionc::AstIds::REQUIRE_DECL:
                return "um require";
            case vysionc::AstIds::MODULE_DECL:
                return "um module";

            default:
                return "uma construção";
        }
    }
}
