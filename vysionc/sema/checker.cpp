#include <sema/checker.hpp>
#include <algorithm>

namespace vysionc
{
    namespace
    {
        std::vector<std::string> Split_Path(const std::string& text)
        {
            std::vector<std::string> parts;
            std::size_t start = 0;
            while(true)
            {
                std::size_t at = text.find("::", start);
                if(at == std::string::npos)
                {
                    parts.push_back(text.substr(start));
                    break;
                }
                parts.push_back(text.substr(start, at - start));
                start = at + 2;
            }
            return parts;
        }

        bool Accepts_Arity(const std::vector<std::unique_ptr<nodes::item>>& params, std::size_t count)
        {
            std::size_t required = 0;
            std::size_t fixed = 0;
            bool variadic = false;
            for(const auto& parameter : params)
            {
                if(!parameter)
                {
                    continue;
                }
                if(parameter->is_varg)
                {
                    variadic = true;
                    continue;
                }
                ++fixed;
                if(!parameter->default_value)
                {
                    ++required;
                }
            }

            if(count < required)
            {
                return false;
            }
            return variadic || count <= fixed;
        }

        std::string Name_Of(const Expr_Result& result)
        {
            return result.symbols.size() == 1 ? result.symbols[0]->name : std::string();
        }

        LexerIds Compound_Base_Operator(LexerIds op)
        {
            switch(op)
            {
                case LexerIds::OP_ADD_ASSIGN: return LexerIds::OP_ADD;
                case LexerIds::OP_SUB_ASSIGN: return LexerIds::OP_SUB;
                case LexerIds::OP_MUL_ASSIGN: return LexerIds::OP_MUL;
                case LexerIds::OP_DIV_ASSIGN: return LexerIds::OP_DIV;
                default: return LexerIds::UNKNOWN;
            }
        }

        std::unique_ptr<nodes::Type> Clone_Type(const nodes::Type& source)
        {
            auto type = std::make_unique<nodes::Type>();
            type->id = source.id;
            type->is_const = source.is_const;
            type->is_root = source.is_root;
            type->base = source.base;
            type->pointers = source.pointers;
            type->references = source.references;
            type->arrays = source.arrays;
            if(source.name)
            {
                type->name = std::make_unique<nodes::namespace_access>();
                type->name->id = source.name->id;
                type->name->Names = source.name->Names;
            }
            for(const auto& argument : source.args)
            {
                type->args.push_back(argument ? Clone_Type(*argument) : nullptr);
            }
            return type;
        }

        std::unique_ptr<nodes::Type> Type_From_Info(const TypeInfo& info)
        {
            auto type = std::make_unique<nodes::Type>();
            type->id = vysionc::AstIds::TYPE;
            type->base = info.base;
            type->is_const = info.is_const;
            type->pointers = info.pointers;
            type->references = info.references;
            type->arrays = info.arrays;

            if(info.klass != nullptr || info.unique_alias != nullptr || info.is_atomic)
            {
                type->base = LexerIds::UNKNOWN;
                type->name = std::make_unique<nodes::namespace_access>();
                type->name->id = vysionc::AstIds::NAMESPACE_ACCESS;
                if(info.klass != nullptr)
                {
                    std::vector<std::string> path;
                    for(const Symbol* current = info.klass; current != nullptr; current = current->owner)
                    {
                        path.push_back(current->name);
                    }
                    type->name->Names.assign(path.rbegin(), path.rend());
                }
                else if(info.unique_alias != nullptr)
                {
                    type->name->Names.push_back(info.unique_alias->alias);
                }
                else if(info.is_atomic && info.atomic_value)
                {
                    type->name->Names.push_back("atomic");
                    type->args.push_back(Type_From_Info(*info.atomic_value));
                }
            }
            return type;
        }
    }

    Checker::Checker(Resolver& resolver, Validator& validator, Diagnostics& diagnostics)
        : __Resolver(resolver), __Validator(validator), __Diagnostics(diagnostics), __Types(resolver)
    {
    }

    void Checker::Check_Program(const std::vector<std::unique_ptr<nodes::node>>& program)
    {
        for(const auto& node : program)
        {
            if(node && node->id != vysionc::AstIds::TEMPLATE_DECL)
            {
                Check_Top_Level(*node);
            }
        }
        for(const auto& node : program)
        {
            if(node && node->id == vysionc::AstIds::TEMPLATE_DECL)
            {
                Check_Top_Level(*node);
            }
        }
    }

    void Checker::Error(DiagnosticKind kind, const nodes::node* origin, const std::string& element,
                        const std::string& message)
    {
        __Diagnostics.Report(Severity::Error, kind, origin, element, message);
    }

    void Checker::Check_Top_Level(const nodes::node& node)
    {
        switch(node.id)
        {
            case vysionc::AstIds::TEMPLATE_DECL:
            {
                const auto& declaration = static_cast<const nodes::TemplateDecl&>(node);
                if(!declaration.unsupported_reason.empty())
                {
                    Error(DiagnosticKind::GENERAL, &node, "template", declaration.unsupported_reason);
                    break;
                }
                for(const auto& instance : declaration.instances)
                {
                    if(instance && instance->template_used)
                    {
                        Check_Top_Level(*instance);
                    }
                }
                break;
            }

            case vysionc::AstIds::VAR_DECL:
                Check_Global_Var(static_cast<const nodes::VarDecl&>(node));
                break;

            case vysionc::AstIds::VOLATILE_DECL:
            {
                const auto& wrapper = static_cast<const nodes::VolatileDecl&>(node);
                if(wrapper.var)
                {
                    Check_Global_Var(*wrapper.var);
                }
                break;
            }

            case vysionc::AstIds::CLASS_DECL:
            case vysionc::AstIds::STRUCT_DECL:
            case vysionc::AstIds::SEALED_DECL:
            case vysionc::AstIds::PARTIAL_DECL:
            {
                const nodes::ClassDecl* decl = Resolver::As_Class(node);
                Symbol* symbol = decl ? __Resolver.Symbol_Of(decl) : nullptr;
                if(symbol)
                {
                    Check_Class(*symbol, *decl);
                }
                break;
            }

            case vysionc::AstIds::NAMESPACE_DECL:
            {
                // Bloco de namespace: as declarações internas são verificadas aqui.
                // O namespace de arquivo não tem declarações internas (as seguintes são irmãs no programa).
                const auto& ns = static_cast<const nodes::NamespaceDecl&>(node);
                for(const auto& inner : ns.declarations)
                {
                    if(inner)
                    {
                        Check_Top_Level(*inner);
                    }
                }
                break;
            }

            case vysionc::AstIds::UNION_DECL:
                Check_Union(static_cast<const nodes::UnionDecl&>(node));
                break;

            case vysionc::AstIds::INTERFACE_DECL:
                Check_Interface(static_cast<const nodes::InterfaceDecl&>(node));
                break;

            case vysionc::AstIds::FUNC_DECL:
                Check_Function(static_cast<const nodes::FuncDecl&>(node));
                break;

            case vysionc::AstIds::TYPEDEF_DECL:
            {
                const auto& format = static_cast<const nodes::TypedefDecl&>(node);
                if(format.is_format)
                {
                    for(std::size_t i = 0; i < format.format_rules.size(); ++i)
                    {
                        const auto& rule = format.format_rules[i];
                        if(rule.type) Check_Type(rule.type.get(), format);
                        std::string key = rule.specifier;
                        if(key.size() >= 2 && key.front() == '"' && key.back() == '"')
                            key = key.substr(1, key.size() - 2);
                        if(key.empty())
                            Error(DiagnosticKind::INVALID_ARGUMENTS, &format, format.alias,
                                  "Um especificador de format tipado não pode ser vazio.");
                        for(std::size_t j = 0; j < i; ++j)
                            if(format.format_rules[j].specifier == rule.specifier)
                                Error(DiagnosticKind::DUPLICATE_DECLARATION, &format, key,
                                      "O especificador '" + key + "' foi declarado mais de uma vez.");
                    }
                }
                else if(format.target) Check_Type(format.target.get(), format);
                break;
            }

            case vysionc::AstIds::ASYNC_DECL:
            {
                const auto& wrapper = static_cast<const nodes::AsyncDecl&>(node);
                if(wrapper.func)
                {
                    Check_Function(*wrapper.func);
                }
                break;
            }

            case vysionc::AstIds::STATEMENT:
                Check_Global_Statement(static_cast<const nodes::ExprStatement&>(node));
                break;

            default:
                break;
        }
    }

    void Checker::Check_Global_Var(const nodes::VarDecl& variable)
    {
        Check_Type(variable.type.get(), variable);
        if(!variable.init)
        {
            return;
        }

        Global_Context saved = __Global;
        __Global = Global_Context::Initializer;
        Expr_Result value = Analyze_Expression(variable.init.get());
        __Global = saved;

        if(variable.type)
        {
            Check_Assignable(value.type, __Types.From_Type(*variable.type), *variable.init, variable.name);
        }
    }

    void Checker::Check_Union(const nodes::UnionDecl& decl)
    {
        if(decl.types.size() < 2)
        {
            Error(DiagnosticKind::INVALID_UNION, &decl, decl.name,
                  "A union '" + decl.name + "' deve declarar pelo menos dois tipos distintos.");
        }

        std::vector<TypeInfo> members;
        for(const auto& type : decl.types)
        {
            if(!type)
            {
                continue;
            }
            Check_Type(type.get(), decl);

            TypeInfo member = __Types.From_Type(*type);
            if(member.is_unknown)
            {
                continue;
            }
            if(member.klass && member.klass->kind == vysionc::AstIds::UNION_DECL)
            {
                Error(DiagnosticKind::INVALID_UNION, type.get(), decl.name,
                      "A union '" + decl.name + "' não pode conter outra union.");
                continue;
            }

            bool repeated = false;
            for(const TypeInfo& previous : members)
            {
                if(previous.Same_As(member))
                {
                    repeated = true;
                    break;
                }
            }
            if(repeated)
            {
                Error(DiagnosticKind::INVALID_UNION, type.get(), decl.name,
                      "O tipo '" + __Types.To_String(member) + "' aparece mais de uma vez na union '" + decl.name + "'.");
            }
            else
            {
                members.push_back(member);
            }
        }
    }

    void Checker::Check_Interface(const nodes::InterfaceDecl& decl)
    {
        if(!decl.body || decl.body->id != vysionc::AstIds::INTERFACE_BODY)
        {
            return;
        }

        const auto& members = static_cast<const nodes::InterfaceBody&>(*decl.body);
        for(const auto& signature : members.signatures)
        {
            if(!signature)
            {
                continue;
            }
            if(signature->body)
            {
                Error(DiagnosticKind::INVALID_INTERFACE, signature.get(), signature->name,
                      "Métodos de interface não podem ter corpo; a implementação fica na classe.");
            }
            Check_Type(signature->return_type.get(), *signature);
            for(const auto& parameter : signature->params)
            {
                if(!parameter)
                {
                    continue;
                }
                Check_Type(parameter->t.get(), *parameter);
            }
        }
    }

    void Checker::Check_Global_Statement(const nodes::ExprStatement& statement)
    {
        int before = __Non_Constant_Calls;
        __Global = Global_Context::Statement;
        Analyze_Expression(statement.value.get());
        __Global = Global_Context::None;

        // Se uma chamada não constante já foi reportada, esta é a violação.
        if(__Non_Constant_Calls == before)
        {
            Error(DiagnosticKind::GLOBAL_SCOPE_VIOLATION, &statement, "",
                  "Não é permitido executar expressões ou instruções no escopo global.");
        }
    }

    void Checker::Check_Class(const Symbol& cls, const nodes::ClassDecl& decl)
    {
        if(!cls.body)
        {
            return;
        }

        __Classes.push_back(&cls);
        __Resolver.Enter(cls.body);
        __Validator.Validate_Class(cls);

        if(decl.body)
        {
            for(const auto& member : decl.body->members)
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

                // A static class is a namespace: only static functions and nested static classes.
                if(decl.is_static_class &&
                   (class_member.member->id == vysionc::AstIds::CONSTRUCTOR_DECL ||
                    (class_member.member->id == vysionc::AstIds::FIELD_DECL &&
                     !static_cast<const nodes::FieldDecl&>(*class_member.member).is_static)))
                {
                    Error(DiagnosticKind::INVALID_CONTEXT, class_member.member.get(), cls.name,
                          "A classe estática '" + cls.name + "' só pode conter membros estáticos.");
                }

                const nodes::node& inner = *class_member.member;
                switch(inner.id)
                {
                    case vysionc::AstIds::FRIEND_DECL:
                    {
                        const auto& friend_decl = static_cast<const nodes::FriendDecl&>(inner);
                        if(!friend_decl.name)
                        {
                            break;
                        }
                        if(friend_decl.is_class)
                        {
                            Symbol* target = __Resolver.Find_Type(friend_decl.name->Names, __Resolver.Current());
                            if(!target)
                            {
                                Error(DiagnosticKind::UNDECLARED_IDENTIFIER, &inner,
                                      Resolver::Join(friend_decl.name->Names),
                                      "A classe friend declarada nao existe.");
                            }
                            else if(target == &cls)
                            {
                                Error(DiagnosticKind::INVALID_MODIFIER, &inner, target->name,
                                      "Uma classe nao pode declarar a si mesma como friend.");
                            }
                            else if(std::find(cls.friend_classes.begin(), cls.friend_classes.end(), target) ==
                                    cls.friend_classes.end())
                            {
                                cls.friend_classes.push_back(target);
                            }
                            break;
                        }

                        std::vector<Symbol*> candidates =
                            __Resolver.Resolve_Path(friend_decl.name->Names, __Resolver.Current());
                        Check_Type(friend_decl.return_type.get(), inner);
                        for(const auto& parameter : friend_decl.params)
                        {
                            if(parameter)
                            {
                                Check_Type(parameter->t.get(), *parameter);
                            }
                        }
                        std::vector<const Symbol*> matches;
                        for(Symbol* candidate : candidates)
                        {
                            const nodes::FuncDecl* function = candidate ? candidate->Function() : nullptr;
                            if(!function || !friend_decl.return_type ||
                               !function->return_type ||
                               !__Types.From_Type(*function->return_type).Same_As(
                                   __Types.From_Type(*friend_decl.return_type)) ||
                               function->params.size() != friend_decl.params.size())
                            {
                                continue;
                            }
                            bool same_signature = true;
                            for(std::size_t i = 0; i < function->params.size(); ++i)
                            {
                                const auto& expected = friend_decl.params[i];
                                const auto& actual = function->params[i];
                                if(!expected || !actual || !expected->t || !actual->t ||
                                   expected->is_mut != actual->is_mut ||
                                   !__Types.From_Type(*expected->t).Same_As(__Types.From_Type(*actual->t)))
                                {
                                    same_signature = false;
                                    break;
                                }
                            }
                            if(same_signature)
                            {
                                matches.push_back(candidate);
                            }
                        }
                        if(matches.size() != 1)
                        {
                            Error(matches.empty() ? DiagnosticKind::UNDECLARED_IDENTIFIER
                                                  : DiagnosticKind::GENERAL,
                                  &inner, Resolver::Join(friend_decl.name->Names),
                                  matches.empty() ? "A funcao friend nao foi encontrada com a assinatura declarada."
                                                  : "A declaracao friend corresponde a mais de uma funcao.");
                        }
                        else if(std::find(cls.friend_functions.begin(), cls.friend_functions.end(), matches[0]) ==
                                cls.friend_functions.end())
                        {
                            cls.friend_functions.push_back(matches[0]);
                        }
                        break;
                    }

                    case vysionc::AstIds::FUNC_DECL:
                        Check_Function(static_cast<const nodes::FuncDecl&>(inner));
                        break;

                    case vysionc::AstIds::CONSTRUCTOR_DECL:
                    {
                        const auto& constructor = static_cast<const nodes::ConstructorDecl&>(inner);
                        Function_Context context;
                        context.kind = Function_Kind::Constructor;
                        context.name = cls.name;
                        Check_Callable(constructor.params, constructor.body.get(), nullptr, context, inner);
                        break;
                    }

                    case vysionc::AstIds::DESTRUCTOR_DECL:
                    {
                        static const std::vector<std::unique_ptr<nodes::item>> no_parameters;
                        const auto& destructor = static_cast<const nodes::DestructorDecl&>(inner);
                        Function_Context context;
                        context.kind = Function_Kind::Destructor;
                        context.name = "~" + cls.name;
                        Check_Callable(no_parameters, destructor.body.get(), nullptr, context, inner);
                        break;
                    }

                    case vysionc::AstIds::FIELD_DECL:
                    {
                        const auto& field = static_cast<const nodes::FieldDecl&>(inner);
                        Check_Type(field.type.get(), inner);
                        if(field.init)
                        {
                            Function_Context context;
                            context.kind = Function_Kind::Initializer;
                            context.name = field.name;
                            __Functions.push_back(context);
                            Expr_Result value = Analyze_Expression(field.init.get());
                            __Functions.pop_back();
                            if(field.type)
                            {
                                Check_Assignable(value.type, __Types.From_Type(*field.type), *field.init, field.name);
                            }
                        }
                        break;
                    }

                    case vysionc::AstIds::PROPERTY_DECL:
                    {
                        const auto& property = static_cast<const nodes::PropertyDecl&>(inner);
                        Check_Type(property.type.get(), inner);
                        if(property.has_custom_accessors || !property.has_getter || !property.has_setter)
                        {
                            Error(DiagnosticKind::GENERAL, &inner, property.name,
                                  "only read/write auto-properties using get; and set; are supported");
                        }
                        break;
                    }

                    case vysionc::AstIds::STATIC_CLASS_DECL:
                    {
                        const auto& nested = static_cast<const nodes::StaticClassDecl&>(inner);
                        Symbol* symbol = nested.cls ? __Resolver.Symbol_Of(nested.cls.get()) : nullptr;
                        if(symbol)
                        {
                            Check_Class(*symbol, *nested.cls);
                        }
                        break;
                    }

                    case vysionc::AstIds::CLASS_DECL:
                    {
                        // Nested instance classes must be checked too: override, access and bodies.
                        const auto& nested = static_cast<const nodes::ClassDecl&>(inner);
                        Symbol* symbol = __Resolver.Symbol_Of(&nested);
                        if(symbol)
                        {
                            Check_Class(*symbol, nested);
                        }
                        break;
                    }

                    default:
                        break;
                }
            }
        }

        __Resolver.Leave();
        __Classes.pop_back();
    }

    void Checker::Check_Function(const nodes::FuncDecl& function)
    {
        Function_Context context;
        context.kind = Function_Kind::Function;
        context.name = function.name;
        context.symbol = __Resolver.Symbol_Of(&function);
        context.is_static = function.is_static;
        context.is_async = function.is_async;
        context.is_generator = function.is_yield;

        if(function.is_yield && (function.is_async || function.is_sync))
        {
            Error(DiagnosticKind::INVALID_MODIFIER, &function, function.name,
                  "Uma função yield não pode ser async nem sync.");
        }
        if(function.is_yield && !function.return_type)
        {
            Error(DiagnosticKind::TYPE_MISMATCH, &function, function.name,
                  "Uma função yield deve declarar o tipo dos valores produzidos.");
        }

        if(function.operator_op != LexerIds::UNKNOWN)
        {
            if(function.is_static || __Classes.empty())
            {
                Error(DiagnosticKind::INVALID_MODIFIER, &function, function.name,
                      "Um overload de operador deve ser membro de instancia de uma classe.");
            }
            if(function.params.size() != 1)
            {
                Error(DiagnosticKind::INVALID_ARGUMENTS, &function, function.name,
                      "Um overload de operador recebe exatamente um parametro.");
            }
        }

        if(function.return_type)
        {
            context.return_type = __Types.From_Type(*function.return_type);
            context.returns_void = function.is_yield || context.return_type.Is_Void();
        }
        else
        {
            context.returns_void = true;
        }

        Check_Callable(function.params, function.body.get(), function.return_type.get(), context, function);
    }

    void Checker::Check_Callable(const std::vector<std::unique_ptr<nodes::item>>& params, const nodes::Block* body,
                                 const nodes::Type* return_type, Function_Context context, const nodes::node& origin)
    {
        Global_Context saved = __Global;
        __Global = Global_Context::None;

        Check_Type(return_type, origin);
        __Resolver.Enter(__Resolver.Create_Scope(ScopeKind::Function, __Resolver.Current()));

        for(size_t index = 0; index < params.size(); ++index)
        {
            const auto& parameter = params[index];
            if(!parameter)
            {
                continue;
            }
            if(parameter->is_varg && index + 1 != params.size())
            {
                Error(DiagnosticKind::INVALID_ARGUMENTS, parameter.get(), parameter->name,
                      "vargs deve ser o último parâmetro da função.");
            }
            if(parameter->t && parameter->t->base == LexerIds::FORMAT && !parameter->is_varg)
                Error(DiagnosticKind::INVALID_MODIFIER, parameter.get(), parameter->name,
                      "O tipo format só pode ser usado em um parâmetro vargs.");
            Check_Type(parameter->t.get(), *parameter);
            if(parameter->is_varg && parameter->t && parameter->t->base != LexerIds::FORMAT)
            {
                TypeInfo element = __Types.From_Type(*parameter->t);
                if(!element.Is_Integral() && !element.Is_Floating() &&
                   !(element.pointers > 0 || element.arrays > 0 || element.references > 0))
                {
                    Error(DiagnosticKind::TYPE_MISMATCH, parameter.get(), parameter->name,
                          "vargs tipado exige tipo escalar de ate 8 bytes ou referencia.");
                }
            }
            if(parameter->default_value)
            {
                Analyze_Expression(parameter->default_value.get());
            }
            __Resolver.Declare_Local(parameter->name, vysionc::AstIds::PARAMETER, *parameter, parameter->t.get());
        }

        __Functions.push_back(context);
        if(body)
        {
            Check_Block(*body, false);
        }
        bool has_return = __Functions.back().has_return;
        __Functions.pop_back();

        if(context.kind == Function_Kind::Function && body && !has_return &&
           !context.returns_void && !context.return_type.is_unknown)
        {
            Error(DiagnosticKind::INVALID_RETURN, &origin, context.name,
                  "A função '" + context.name + "' deve retornar '" + __Types.To_String(context.return_type) +
                  "', mas não possui instrução return.");
        }

        __Resolver.Leave();
        __Global = saved;
    }

    void Checker::Check_Local_Var(const nodes::VarDecl& variable)
    {
        Check_Type(variable.type.get(), variable);
        TypeInfo declared_type = variable.type ? __Types.From_Type(*variable.type) : TypeInfo::Unknown();
        TypeInfo yield_element = TypeInfo::Unknown();
        if(variable.init)
        {
            Expr_Result value = Analyze_Expression(variable.init.get());
            if(variable.is_yield)
            {
                if(!value.type.is_generator || !value.type.generated)
                {
                    Error(DiagnosticKind::TYPE_MISMATCH, variable.init.get(), variable.name,
                          "A declaração 'yield T nome' exige uma função generator compatível.");
                }
                else
                {
                    yield_element = *value.type.generated;
                    Check_Assignable(yield_element, declared_type, *variable.init, variable.name);
                }
            }
            else if(value.type.is_generator)
            {
                Error(DiagnosticKind::TYPE_MISMATCH, variable.init.get(), variable.name,
                      "O resultado de uma função yield deve ser vinculado com 'yield T nome'.");
            }
            else if(variable.type)
            {
                Check_Assignable(value.type, declared_type, *variable.init, variable.name);
            }
        }
        else if(variable.is_yield)
        {
            Error(DiagnosticKind::INVALID_ARGUMENTS, &variable, variable.name,
                  "A declaração 'yield T nome' exige um generator inicializador.");
        }
        // Declarada após a análise do inicializador: 'int x = x;' não se auto-referencia.
        __Resolver.Declare_Local(variable.name, vysionc::AstIds::VAR_DECL, variable, variable.type.get());
        if(variable.is_yield && !yield_element.is_unknown)
        {
            if(Function_Context* function = Current_Function())
            {
                function->yield_bindings.push_back(yield_element);
            }
        }
    }

    void Checker::Check_Type(const nodes::Type* type, const nodes::node& origin)
    {
        if(!type)
        {
            return;
        }

        bool atomic_type = type->name && type->name->Names.size() == 1 &&
                           type->name->Names[0] == "atomic";
        bool module_type = type->name && type->name->Names.size() == 1 &&
                           type->name->Names[0] == "module_t";
        if(type->name && !atomic_type && !module_type && __Types.From_Type(*type).is_unknown)
        {
            std::string name = Resolver::Join(type->name->Names);
            Error(DiagnosticKind::UNDECLARED_IDENTIFIER, &origin, name,
                  "O tipo '" + name + "' não foi declarado.");
        }

        if(atomic_type && type->args.size() != 1)
        {
            Error(DiagnosticKind::TYPE_MISMATCH, &origin, "atomic",
                  "atomic<T> exige exatamente um tipo inteiro como argumento.");
        }
        if(module_type && type->args.size() > 1)
            Error(DiagnosticKind::TYPE_MISMATCH, &origin, "module_t",
                  "module_t aceita no máximo um tipo de interface.");
        for(const auto& argument : type->args)
        {
            Check_Type(argument.get(), origin);
        }
        if(atomic_type && type->args.size() == 1 && type->args[0] &&
           !__Types.From_Type(*type->args[0]).Is_Integral())
        {
            Error(DiagnosticKind::TYPE_MISMATCH, &origin, "atomic",
                  "atomic<T> aceita somente tipos inteiros.");
        }
    }

    void Checker::Check_Block(const nodes::Block& block, bool own_scope)
    {
        const Function_Context* function = __Functions.empty() ? nullptr : &__Functions.back();
        const std::size_t yield_binding_count = function ? function->yield_bindings.size() : 0;
        if(own_scope)
        {
            __Resolver.Enter(__Resolver.Create_Scope(ScopeKind::Block, __Resolver.Current()));
        }

        for(const auto& statement : block.statements)
        {
            if(statement)
            {
                Check_Statement(*statement);
            }
        }

        if(own_scope)
        {
            __Resolver.Leave();
        }
        if(Function_Context* current = Current_Function())
        {
            current->yield_bindings.resize(yield_binding_count);
        }
    }

    void Checker::Check_Statement(const nodes::node& statement)
    {
        switch(statement.id)
        {
            case vysionc::AstIds::BLOCK:
                Check_Block(static_cast<const nodes::Block&>(statement), true);
                break;

            case vysionc::AstIds::STATEMENT:
            {
                const auto& expression = static_cast<const nodes::ExprStatement&>(statement);
                if(expression.value && expression.value->id == vysionc::AstIds::VAR_DECL)
                {
                    Check_Local_Var(static_cast<const nodes::VarDecl&>(*expression.value));
                }
                else
                {
                    Analyze_Expression(expression.value.get());
                }
                break;
            }

            case vysionc::AstIds::LET_TUPLE_STATEMENT:
            {
                const auto& binding = static_cast<const nodes::LetTupleStatement&>(statement);
                Expr_Result value = Analyze_Expression(binding.value.get());
                if(!value.type.is_tuple || value.type.tuple_items.size() != binding.names.size())
                {
                    Error(DiagnosticKind::TYPE_MISMATCH, &statement, "let",
                          "a quantidade de nomes em let deve corresponder aos itens da tupla.");
                    break;
                }
                binding.types.clear();
                for(std::size_t i = 0; i < binding.names.size(); ++i)
                {
                    const TypeInfo& item = value.type.tuple_items[i];
                    if(item.is_unknown || item.is_atomic || item.is_tuple || item.is_promise ||
                       item.klass || item.pointers > 0 || item.arrays > 0)
                    {
                        Error(DiagnosticKind::TYPE_MISMATCH, &statement, binding.names[i],
                              "let com tupla neste backend exige itens inteiros escalares.");
                        binding.types.push_back(nullptr);
                        continue;
                    }
                    auto type = std::make_unique<nodes::Type>();
                    type->id = vysionc::AstIds::TYPE;
                    type->base = item.base;
                    binding.types.push_back(std::move(type));
                    __Resolver.Declare_Local(binding.names[i], vysionc::AstIds::VAR_DECL, statement,
                                             binding.types.back().get());
                }
                break;
            }

            case vysionc::AstIds::IF_CONST_STATEMENT:
                Check_If_Const(static_cast<const nodes::IfConstStatement&>(statement));
                break;

            case vysionc::AstIds::IF_STATEMENT:
            {
                const auto& branch = static_cast<const nodes::IfStatement&>(statement);
                for(std::size_t i = 0; i < branch.conds.size(); ++i)
                {
                    Check_Condition(branch.conds[i].get());
                    if(i < branch.bodies.size() && branch.bodies[i])
                    {
                        Check_Block(*branch.bodies[i], true);
                    }
                }
                if(branch.else_body)
                {
                    Check_Block(*branch.else_body, true);
                }
                break;
            }

            case vysionc::AstIds::WHILE_STATEMENT:
            {
                const auto& loop = static_cast<const nodes::WhileStatement&>(statement);
                Check_Condition(loop.cond.get());
                Adjust_Depth(true, 1);
                if(loop.body)
                {
                    Check_Block(*loop.body, true);
                }
                Adjust_Depth(true, -1);
                break;
            }

            case vysionc::AstIds::FOR_STATEMENT:
            {
                const auto& loop = static_cast<const nodes::ForStatement&>(statement);
                Analyze_Expression(loop.iterated.get());
                Expr_Result iterable = Analyze_Expression(loop.iterable.get());
                if(iterable.type.arrays > 0 && iterable.type.pointers == 0 && iterable.type.references == 0)
                {
                    TypeInfo element_type = iterable.type;
                    --element_type.arrays;
                    if(loop.var_type)
                    {
                        TypeInfo declared_type = __Types.From_Type(*loop.var_type);
                        Check_Assignable(element_type, declared_type, *loop.var_type, loop.var_name);
                    }
                    else if(!loop.var_name.empty())
                    {
                        bool inferred = false;
                        if(iterable.symbols.size() == 1 && iterable.symbols[0]->type &&
                           iterable.symbols[0]->type->arrays > 0)
                        {
                            loop.var_type = Clone_Type(*iterable.symbols[0]->type);
                            --loop.var_type->arrays;
                            inferred = true;
                        }
                        if(!inferred)
                        {
                            loop.var_type = Type_From_Info(element_type);
                        }
                    }
                }

                __Resolver.Enter(__Resolver.Create_Scope(ScopeKind::Block, __Resolver.Current()));
                if(loop.var_type)
                {
                    Check_Type(loop.var_type.get(), statement);
                }
                if(!loop.var_name.empty())
                {
                    __Resolver.Declare_Local(loop.var_name, vysionc::AstIds::VAR_DECL, statement,
                                             loop.var_type.get());
                }
                Adjust_Depth(true, 1);
                if(loop.body)
                {
                    Check_Block(*loop.body, true);
                }
                Adjust_Depth(true, -1);
                __Resolver.Leave();
                break;
            }

            case vysionc::AstIds::MATCH_STATEMENT:
            {
                const auto& match = static_cast<const nodes::MatchStatement&>(statement);
                Expr_Result subject = Analyze_Expression(match.subject.get());
                for(const auto& match_case : match.cases)
                {
                    if(!match_case)
                    {
                        continue;
                    }
                    Expr_Result case_value = Analyze_Expression(match_case->value.get());
                    if(match_case->value && !subject.type.is_unknown && !case_value.type.is_unknown)
                    {
                        Check_Assignable(case_value.type, subject.type, *match_case->value, "case");
                    }
                    if(match_case->value && !Is_Constant_Expression(match_case->value.get()))
                    {
                        Error(DiagnosticKind::NOT_CONSTANT_EXPRESSION, match_case->value.get(), "",
                              "O valor de 'case' deve ser uma expressão constante.");
                    }
                    Adjust_Depth(false, 1);
                    if(match_case->body)
                    {
                        Check_Block(*match_case->body, true);
                    }
                    Adjust_Depth(false, -1);
                }
                break;
            }

            case vysionc::AstIds::RETURN_STATEMENT:
                Check_Return(static_cast<const nodes::ReturnStatement&>(statement));
                break;

            case vysionc::AstIds::YIELD_STATEMENT:
            {
                const auto& yielded = static_cast<const nodes::YieldStatement&>(statement);
                Function_Context* function = Current_Function();
                if(!function || !function->is_generator)
                {
                    Error(DiagnosticKind::INVALID_MODIFIER, &statement, "yield",
                          "A instrução 'yield' só pode aparecer em uma função declarada com o modificador yield.");
                    Analyze_Expression(yielded.value.get());
                }
                else
                {
                    Expr_Result value = Analyze_Expression(yielded.value.get());
                    Check_Assignable(value.type, function->return_type, statement, "yield");
                }
                break;
            }

            case vysionc::AstIds::YIELD_WHEN_STATEMENT:
            {
                const auto& loop = static_cast<const nodes::YieldWhenStatement&>(statement);
                Function_Context* function = Current_Function();
                if(!function || function->yield_bindings.empty())
                {
                    Error(DiagnosticKind::INVALID_MODIFIER, &statement, "when yield.update()",
                          "O laço yield precisa de uma declaração 'yield T nome' ativa.");
                }
                if(function)
                {
                    ++function->yield_loop_depth;
                }
                Adjust_Depth(true, 1);
                if(loop.body)
                {
                    Check_Block(*loop.body, true);
                }
                Adjust_Depth(true, -1);
                if(Function_Context* current = Current_Function())
                {
                    --current->yield_loop_depth;
                }
                break;
            }

            case vysionc::AstIds::BREAK_STATEMENT:
                Check_Jump(statement, true);
                break;

            case vysionc::AstIds::CONTINUE_STATEMENT:
                Check_Jump(statement, false);
                break;

            case vysionc::AstIds::SYNC_STATEMENT:
            {
                const auto& sync = static_cast<const nodes::SyncStatement&>(statement);
                if(sync.inner && sync.inner->id == vysionc::AstIds::VAR_DECL)
                {
                    Check_Local_Var(static_cast<const nodes::VarDecl&>(*sync.inner));
                }
                else
                {
                    Analyze_Expression(sync.inner.get());
                }
                break;
            }

            default:
                break;
        }
    }

    void Checker::Check_Return(const nodes::ReturnStatement& statement)
    {
        Function_Context* function = Current_Function();
        if(!function)
        {
            Error(DiagnosticKind::INVALID_RETURN, &statement, "return",
                  "A instrução 'return' só pode aparecer dentro de uma função.");
            Analyze_Expression(statement.value.get());
            return;
        }

        // Copia os dados necessários antes de analisar a expressão: uma lambda
        // pode alterar a pilha de contextos e invalidar o ponteiro.
        Function_Kind kind = function->kind;
        bool returns_void = function->returns_void;
        TypeInfo expected = function->return_type;
        std::string name = function->name;
        bool is_async = function->is_async;
        function->has_return = true;

        if(!statement.value)
        {
            if(kind == Function_Kind::Function && !returns_void && !expected.is_unknown)
            {
                Error(DiagnosticKind::INVALID_RETURN, &statement, name,
                      "A função '" + name + "' deve retornar '" + __Types.To_String(expected) +
                      "', mas a instrução return não possui valor.");
            }
            return;
        }

        Expr_Result value = Analyze_Expression(statement.value.get());
        switch(kind)
        {
            case Function_Kind::Function:
                if(returns_void)
                {
                    Error(DiagnosticKind::INVALID_RETURN, &statement, name,
                          "A função '" + name + "' é void e não pode retornar valor.");
                }
                else
                {
                    TypeInfo returned = value.type;
                    // An async function returning a promise<T> resolves it: the value it returns is T.
                    // A plain function must return promise<T> as it is.
                    if(is_async && returned.is_promise && returned.promised && !expected.is_promise)
                    {
                        returned = *returned.promised;
                    }
                    Check_Assignable(returned, expected, *statement.value, name);
                }
                break;

            case Function_Kind::Constructor:
            case Function_Kind::Destructor:
            case Function_Kind::Initializer:
                Error(DiagnosticKind::INVALID_RETURN, &statement, name,
                      "Este tipo de construção não pode retornar valor.");
                break;

            case Function_Kind::Lambda:
                break;
        }
    }

    void Checker::Check_Jump(const nodes::node& statement, bool is_break)
    {
        Function_Context* function = Current_Function();
        bool valid = function && (is_break ? (function->loop_depth > 0 || function->match_depth > 0)
                                           : function->loop_depth > 0);
        if(!valid)
        {
            Error(DiagnosticKind::INVALID_JUMP, &statement, is_break ? "break" : "continue",
                  is_break ? "'break' só pode aparecer dentro de laço ou match."
                           : "'continue' só pode aparecer dentro de laço.");
        }
    }

    void Checker::Check_Condition(const nodes::Expr* condition)
    {
        if(!condition)
        {
            return;
        }

        Expr_Result result = Analyze_Expression(condition);
        const TypeInfo& type = result.type;
        if(type.is_unknown || type.is_null || type.Is_Boolean() || type.Is_Numeric() || type.Is_Pointer())
        {
            return;
        }

        Error(DiagnosticKind::TYPE_MISMATCH, condition, "",
              "A condição deve ser booleana ou numérica, mas é '" + __Types.To_String(type) + "'.");
    }

    namespace
    {
        // Integer literal: decimal or 0x hexadecimal, with '_' separators.
        bool Parse_Constant_Integer(const std::string& text, int64_t& out)
        {
            std::string clean;
            for(char c : text)
            {
                if(c != '_')
                {
                    clean += c;
                }
            }
            if(clean.empty())
            {
                return false;
            }

            const bool hex = clean.size() > 2 && clean[0] == '0' && (clean[1] == 'x' || clean[1] == 'X');
            char* end = nullptr;
            const long long value = std::strtoll(hex ? clean.c_str() + 2 : clean.c_str(), &end, hex ? 16 : 10);
            if(end == nullptr || *end != '\0')
            {
                return false;
            }
            out = static_cast<int64_t>(value);
            return true;
        }

        // Character literal: a single character or one of the common escape sequences.
        bool Parse_Constant_Char(const std::string& text, int64_t& out)
        {
            std::string content = text;
            if(content.size() >= 2 && content.front() == '\'' && content.back() == '\'')
            {
                content = content.substr(1, content.size() - 2);
            }
            if(content.size() == 1)
            {
                out = static_cast<unsigned char>(content[0]);
                return true;
            }
            if(content.size() == 2 && content[0] == '\\')
            {
                switch(content[1])
                {
                    case 'n': out = '\n'; return true;
                    case 't': out = '\t'; return true;
                    case 'r': out = '\r'; return true;
                    case '0': out = 0; return true;
                    case '\\': out = '\\'; return true;
                    case '\'': out = '\''; return true;
                    case '"': out = '"'; return true;
                    default: return false;
                }
            }
            return false;
        }

        // Binary operator precedence, mirroring the code generator (0 = not a value operator).
        int Constant_Precedence(LexerIds op)
        {
            switch(op)
            {
                case LexerIds::OP_LOGICAL_OR: return 1;
                case LexerIds::OP_LOGICAL_AND: return 2;
                case LexerIds::OP_BITWISE_OR: return 3;
                case LexerIds::OP_BITWISE_XOR: return 4;
                case LexerIds::OP_BITWISE_AND: return 5;
                case LexerIds::OP_EQUAL:
                case LexerIds::OP_NOT_EQUAL: return 6;
                case LexerIds::OP_LESS:
                case LexerIds::OP_GREATER:
                case LexerIds::OP_LESS_EQUAL:
                case LexerIds::OP_GREATER_EQUAL: return 7;
                case LexerIds::OP_SHIFT_LEFT:
                case LexerIds::OP_SHIFT_RIGHT: return 8;
                case LexerIds::OP_ADD:
                case LexerIds::OP_SUB: return 9;
                case LexerIds::OP_MUL:
                case LexerIds::OP_DIV:
                case LexerIds::OP_MOD: return 10;
                default: return 0;
            }
        }

        // Applies one binary operator to two compile-time values. Fails on division by zero.
        bool Apply_Constant_Operator(LexerIds op, int64_t a, int64_t b, int64_t& out)
        {
            switch(op)
            {
                case LexerIds::OP_ADD: out = a + b; return true;
                case LexerIds::OP_SUB: out = a - b; return true;
                case LexerIds::OP_MUL: out = a * b; return true;
                case LexerIds::OP_DIV:
                    if(b == 0) return false;
                    out = a / b;
                    return true;
                case LexerIds::OP_MOD:
                    if(b == 0) return false;
                    out = a % b;
                    return true;
                case LexerIds::OP_BITWISE_AND: out = a & b; return true;
                case LexerIds::OP_BITWISE_OR: out = a | b; return true;
                case LexerIds::OP_BITWISE_XOR: out = a ^ b; return true;
                case LexerIds::OP_SHIFT_LEFT:
                    if(b < 0 || b > 63) return false;
                    out = a << b;
                    return true;
                case LexerIds::OP_SHIFT_RIGHT:
                    if(b < 0 || b > 63) return false;
                    out = a >> b;
                    return true;
                case LexerIds::OP_EQUAL: out = a == b; return true;
                case LexerIds::OP_NOT_EQUAL: out = a != b; return true;
                case LexerIds::OP_LESS: out = a < b; return true;
                case LexerIds::OP_GREATER: out = a > b; return true;
                case LexerIds::OP_LESS_EQUAL: out = a <= b; return true;
                case LexerIds::OP_GREATER_EQUAL: out = a >= b; return true;
                case LexerIds::OP_LOGICAL_AND: out = (a != 0 && b != 0); return true;
                case LexerIds::OP_LOGICAL_OR: out = (a != 0 || b != 0); return true;
                default: return false;
            }
        }
    }

    // Computes the value of a compile-time constant expression.
    // Returns false when the expression is not constant or its value cannot be computed here.
    // Tamanho em bytes do tipo, em tempo de compilação. Ponteiros e referências têm 8 bytes (alvo x64).
    // Arrays e classes ainda não têm layout definido e retornam falso.
    namespace
    {
    }

    // Nome simples que resolve para variável (e não para tipo): sizeof(c) mede a variável.
    bool Checker::Is_Variable_Name(const nodes::Type& type)
    {
        if(!type.name || type.name->Names.size() != 1 || type.pointers || type.references || type.arrays ||
           !type.args.empty() || type.base != LexerIds::UNKNOWN)
        {
            return false;
        }
        if(__Resolver.Find_Type(type.name->Names, __Resolver.Current()))
        {
            return false;
        }
        for(Symbol* symbol : __Resolver.Resolve_Path(type.name->Names, __Resolver.Current()))
        {
            if(symbol->Is_Variable())
            {
                return true;
            }
        }
        return false;
    }

    bool Checker::Size_Of_Type(const TypeInfo& type, int64_t& out,
                               std::unordered_set<const Symbol*>& visiting)
    {
        if(type.is_unknown || type.is_tuple || type.is_module || type.is_generator || type.is_promise)
        {
            return false;
        }
        if(type.is_atomic)
        {
            return type.atomic_value && Size_Of_Type(*type.atomic_value, out, visiting);
        }
        // Arrays keep their reference representation. A class value, pointer, or
        // reference measures the managed instance instead of the 8-byte handle.
        if(type.arrays > 0)
        {
            out = 8;
            return true;
        }
        if(type.klass)
        {
            return Size_Of_Class(*type.klass, out, visiting);
        }
        if(type.pointers > 0 || type.references > 0 || type.is_null)
        {
            out = 8;
            return true;
        }

        switch(type.base)
        {
            case LexerIds::CHAR:
            case LexerIds::BYTE:
            case LexerIds::BOOLEAN: out = 1; return true;
            case LexerIds::SHORT:
            case LexerIds::USHORT: out = 2; return true;
            case LexerIds::INT:
            case LexerIds::UINT:
            case LexerIds::FLOAT: out = 4; return true;
            case LexerIds::LONG:
            case LexerIds::ULONG:
            case LexerIds::DOUBLE: out = 8; return true;
            default: return false;
        }
    }

    bool Checker::Size_Of_Class(const Symbol& klass, int64_t& out,
                                std::unordered_set<const Symbol*>& visiting)
    {
        if(klass.is_static_class || !visiting.insert(&klass).second)
        {
            return false;
        }

        int64_t size = 8; // runtime type id, matching the object allocation layout
        std::unordered_set<const Symbol*> inheritance_path;
        auto append_fields = [&](auto&& self, const Symbol& current) -> bool
        {
            if(!inheritance_path.insert(&current).second)
            {
                return false;
            }
            for(const Symbol* base : current.bases)
            {
                if(base && !self(self, *base))
                {
                    inheritance_path.erase(&current);
                    return false;
                }
            }

            const nodes::ClassDecl* declaration = current.Class();
            if(!declaration || !declaration->body)
            {
                inheritance_path.erase(&current);
                return true;
            }
            for(const auto& outer : declaration->body->members)
            {
                if(!outer || outer->id != vysionc::AstIds::CLASS_MEMBER)
                {
                    continue;
                }
                const auto& wrapper = static_cast<const nodes::ClassMember&>(*outer);
                if(!wrapper.member || wrapper.member->id != vysionc::AstIds::FIELD_DECL)
                {
                    continue;
                }
                const auto& field = static_cast<const nodes::FieldDecl&>(*wrapper.member);
                if(field.is_static)
                {
                    continue;
                }
                if(!field.type)
                {
                    inheritance_path.erase(&current);
                    return false;
                }

                TypeInfo field_type = __Types.From_Type(*field.type);
                int64_t field_size = 0;
                int64_t alignment = 0;
                // Class-valued fields are managed references. Their declared class has
                // a separate instance layout, just like array fields hold a reference.
                if(field_type.klass && field_type.pointers == 0 && field_type.references == 0 &&
                   field_type.arrays == 0)
                {
                    field_size = alignment = 8;
                }
                else if(!Size_Of_Type(field_type, field_size, visiting))
                {
                    inheritance_path.erase(&current);
                    return false;
                }
                alignment = field_size >= 8 ? 8 : field_size;
                if(alignment <= 0 || size > INT64_MAX - (alignment - 1))
                {
                    inheritance_path.erase(&current);
                    return false;
                }
                size = (size + alignment - 1) / alignment * alignment;
                if(size > INT64_MAX - field_size)
                {
                    inheritance_path.erase(&current);
                    return false;
                }
                size += field_size;
            }
            inheritance_path.erase(&current);
            return true;
        };

        const bool valid = append_fields(append_fields, klass);
        visiting.erase(&klass);
        if(!valid || size > INT64_MAX - 7)
        {
            return false;
        }
        out = (size + 7) / 8 * 8;
        return true;
    }

    bool Checker::Evaluate_Constant(const nodes::node* expression, int64_t& out, int depth)
    {
        // Bounds the recursion, e.g. for self-referencing const declarations.
        constexpr int kMaxDepth = 64;
        if(!expression || depth > kMaxDepth)
        {
            return false;
        }

        switch(expression->id)
        {
            case vysionc::AstIds::INTEGER_LITERAL:
                return Parse_Constant_Integer(static_cast<const nodes::ValueExpr&>(*expression).value, out);

            case vysionc::AstIds::CHARACTER_LITERAL:
                return Parse_Constant_Char(static_cast<const nodes::ValueExpr&>(*expression).value, out);

            case vysionc::AstIds::BOOLEAN_LITERAL:
            {
                const std::string& text = static_cast<const nodes::ValueExpr&>(*expression).value;
                if(text == "True" || text == "true")
                {
                    out = 1;
                    return true;
                }
                if(text == "False" || text == "false")
                {
                    out = 0;
                    return true;
                }
                return false;
            }

            case vysionc::AstIds::PRIMARY_EXPR:
                return Evaluate_Constant(static_cast<const nodes::PrimaryExpr&>(*expression).value.get(), out,
                                         depth + 1);

            case vysionc::AstIds::UNARY_EXPR:
            {
                const auto& unary = static_cast<const nodes::UnaryExpr&>(*expression);
                int64_t operand = 0;
                if(!Evaluate_Constant(unary.operand.get(), operand, depth + 1))
                {
                    return false;
                }
                switch(unary.op)
                {
                    case LexerIds::OP_LOGICAL_NOT: out = (operand == 0); return true;
                    case LexerIds::OP_SUB: out = -operand; return true;
                    case LexerIds::OP_BITWISE_NOT: out = ~operand; return true;
                    default: return false;
                }
            }

            case vysionc::AstIds::BINARY_EXPR:
                return Evaluate_Constant_Binary(static_cast<const nodes::Binary&>(*expression), out, depth + 1);

            case vysionc::AstIds::VALUE_EXPR:
            case vysionc::AstIds::POSTFIX_EXPR:
            {
                // An enum member such as Platform.WINDOWS has a compile-time value of its own.
                const Expr_Result reference = Analyze_Expression(expression);
                if(reference.symbols.size() == 1 && reference.symbols.front() &&
                   reference.symbols.front()->kind == vysionc::AstIds::ENUM_MEMBER)
                {
                    return Evaluate_Enum_Member(*reference.symbols.front(), out, depth + 1);
                }

                // The reference must name exactly one const variable whose initializer is constant.
                if(reference.symbols.size() != 1 || !reference.type.is_const)
                {
                    return false;
                }
                const Symbol* symbol = reference.symbols.front();
                if(!symbol || !symbol->Is_Variable() || !symbol->declaration)
                {
                    return false;
                }

                // Both const globals/locals (VAR_DECL) and const class fields (FIELD_DECL) carry their initializer.
                const nodes::node* initializer = nullptr;
                if(symbol->declaration->id == vysionc::AstIds::VAR_DECL)
                {
                    initializer = static_cast<const nodes::VarDecl&>(*symbol->declaration).init.get();
                }
                else if(symbol->declaration->id == vysionc::AstIds::FIELD_DECL)
                {
                    initializer = static_cast<const nodes::FieldDecl&>(*symbol->declaration).init.get();
                }
                else
                {
                    return false;
                }
                return Evaluate_Constant(initializer, out, depth + 1);
            }

            case vysionc::AstIds::SIZEOF_EXPR:
            {
                auto found = __Sizeof_Values.find(expression);
                if(found == __Sizeof_Values.end())
                {
                    return false;
                }
                out = found->second;
                return true;
            }

            default:
                // Floats, strings, null, casts and typeid are not folded yet.
                return false;
        }
    }

    // Value of an enum member. An explicit initializer is evaluated as a constant.
    // Without one, the value is the previous member's value plus one, and the first member is 0.
    bool Checker::Evaluate_Enum_Member(const Symbol& member, int64_t& out, int depth)
    {
        if(!member.declaration || member.declaration->id != vysionc::AstIds::ENUM_DECL || member.enum_index < 0)
        {
            return false;
        }
        const auto& decl = static_cast<const nodes::EnumDecl&>(*member.declaration);
        const std::size_t index = static_cast<std::size_t>(member.enum_index);
        if(index >= decl.names.size())
        {
            return false;
        }

        // Walk back to the closest explicit value, then count forward to this member.
        std::size_t anchor = index;
        while(anchor > 0 && (anchor >= decl.values.size() || !decl.values[anchor]))
        {
            --anchor;
        }
        int64_t base = 0;
        if(anchor < decl.values.size() && decl.values[anchor])
        {
            if(!Evaluate_Constant(decl.values[anchor].get(), base, depth + 1))
            {
                return false;
            }
        }
        out = base + static_cast<int64_t>(index - anchor);
        return true;
    }

    bool Checker::Is_Constant_Expression(const nodes::node* expression)
    {
        int64_t ignored = 0;
        return Evaluate_Constant(expression, ignored, 0);
    }

    // Shunting-yard evaluation of a flat operand/operator sequence, using the same precedence as codegen.
    bool Checker::Evaluate_Constant_Binary(const nodes::Binary& binary, int64_t& out, int depth)
    {
        if(binary.operands.empty() || binary.ops.size() + 1 != binary.operands.size())
        {
            return false;
        }

        std::vector<int64_t> values;
        std::vector<LexerIds> pending;

        auto reduce = [&]() -> bool {
            if(values.size() < 2 || pending.empty())
            {
                return false;
            }
            const int64_t right = values.back();
            values.pop_back();
            const int64_t left = values.back();
            values.pop_back();
            const LexerIds op = pending.back();
            pending.pop_back();
            int64_t result = 0;
            if(!Apply_Constant_Operator(op, left, right, result))
            {
                return false;
            }
            values.push_back(result);
            return true;
        };

        for(std::size_t i = 0; i < binary.operands.size(); ++i)
        {
            int64_t value = 0;
            if(!Evaluate_Constant(binary.operands[i].get(), value, depth + 1))
            {
                return false;
            }
            values.push_back(value);

            if(i < binary.ops.size())
            {
                const LexerIds current = binary.ops[i];
                if(Constant_Precedence(current) == 0)
                {
                    return false;
                }
                while(!pending.empty() && Constant_Precedence(pending.back()) >= Constant_Precedence(current))
                {
                    if(!reduce())
                    {
                        return false;
                    }
                }
                pending.push_back(current);
            }
        }

        while(!pending.empty())
        {
            if(!reduce())
            {
                return false;
            }
        }

        if(values.size() != 1)
        {
            return false;
        }
        out = values.front();
        return true;
    }

    // if const: the first condition that evaluates to true selects its branch. Conditions after the
    // selected one are discarded, so they do not have to be constant.
    void Checker::Check_If_Const(const nodes::IfConstStatement& statement)
    {
        constexpr std::size_t kUnresolved = static_cast<std::size_t>(-1);
        std::size_t selected = kUnresolved;

        for(std::size_t i = 0; i < statement.conds.size(); ++i)
        {
            const nodes::Expr* condition = statement.conds[i].get();
            int64_t value = 0;
            if(condition)
            {
                // A análise antes da avaliação registra valores de sizeof, que são constantes de compilação.
                Analyze_Expression(condition);
            }
            if(!condition || !Evaluate_Constant(condition, value, 0))
            {
                Error(DiagnosticKind::NOT_CONSTANT_EXPRESSION, condition, "",
                      "A condição de 'if const' deve ser uma expressão constante.");
                break;
            }
            if(value != 0)
            {
                selected = i;
                break;
            }
            if(i + 1 == statement.conds.size())
            {
                selected = statement.conds.size();   // no condition holds: else body (if any)
            }
        }

        statement.selected_branch = selected;

        for(const auto& condition : statement.conds)
        {
            Check_Condition(condition.get());
        }
        for(const auto& body : statement.bodies)
        {
            if(body)
            {
                Check_Block(*body, true);
            }
        }
        if(statement.else_body)
        {
            Check_Block(*statement.else_body, true);
        }
    }

    void Checker::Adjust_Depth(bool is_loop, int delta)
    {
        Function_Context* function = Current_Function();
        if(!function)
        {
            return;
        }
        if(is_loop)
        {
            function->loop_depth += delta;
        }
        else
        {
            function->match_depth += delta;
        }
    }

    void Checker::Check_Assignable(const TypeInfo& from, const TypeInfo& to, const nodes::node& origin,
                                   const std::string& element)
    {
        TypeInfo actual = from.is_atomic && from.atomic_value ? *from.atomic_value : from;
        TypeInfo expected = to.is_atomic && to.atomic_value ? *to.atomic_value : to;
        switch(__Types.Convert(actual, expected))
        {
            case Conversion::Narrowing:
            {
                // A constant integer is checked by its value, not by its type: byte b = 10; is accepted,
                // byte b = 300; is rejected.
                int64_t value = 0;
                if(actual.Is_Integral() && expected.Is_Integral() && Evaluate_Constant(&origin, value, 0))
                {
                    if(Integer_Fits(expected.base, value))
                    {
                        break;
                    }
                    Error(DiagnosticKind::CONSTANT_OUT_OF_RANGE, &origin, element,
                          "O valor " + std::to_string(value) + " não cabe no tipo '" +
                          __Types.To_String(expected) + "'.");
                    break;
                }
                // Conversão com perda de dados nunca é implícita: o programador deve pedir
                // explicitamente com loss_cast<T>(valor).
                Error(DiagnosticKind::NARROWING_CONVERSION, &origin, element,
                      "Conversão de '" + __Types.To_String(from) + "' para '" + __Types.To_String(to) +
                      "' perde dados. Use loss_cast<" + __Types.To_String(to) + ">(valor).");
                break;
            }

            case Conversion::Incompatible:
                Error(DiagnosticKind::TYPE_MISMATCH, &origin, element,
                      "O tipo '" + __Types.To_String(from) + "' é incompatível com o tipo esperado '" +
                      __Types.To_String(to) + "'.");
                break;

            default:
                break;
        }
    }

    void Checker::Check_Cast(const TypeInfo& from, const TypeInfo& to, const nodes::node& origin,
                             const nodes::node& operand, LexerIds kind)
    {
        TypeInfo actual = from.is_atomic && from.atomic_value ? *from.atomic_value : from;
        if(actual.is_unknown || to.is_unknown)
        {
            return;
        }

        // cast<T>(union) recupera um tipo membro; cast<union>(valor) aceita um tipo membro.
        if(kind == LexerIds::CAST && (Is_Union_Type(actual) || Is_Union_Type(to)))
        {
            if(Is_Union_Type(actual) && !Is_Union_Type(to))
            {
                bool member = false;
                for(const TypeInfo& candidate : __Types.Union_Members(*actual.klass))
                {
                    member = member || candidate.Same_As(to);
                }
                if(!member)
                {
                    Error(DiagnosticKind::TYPE_MISMATCH, &origin, "cast",
                          "'" + __Types.To_String(to) + "' não é um tipo membro da union '" +
                          __Types.To_String(actual) + "'.");
                }
            }
            else if(!Is_Union_Type(actual) && __Types.Convert(actual, to) == Conversion::Incompatible)
            {
                Error(DiagnosticKind::TYPE_MISMATCH, &origin, "cast",
                      "O tipo '" + __Types.To_String(actual) + "' não é membro da union '" +
                      __Types.To_String(to) + "'.");
            }
            return;
        }

        // reinterpret<T>(v): mesmos bits, outro tipo. Só entre primitivos escalares do mesmo tamanho em bits.
        if(kind == LexerIds::REINTERPRET)
        {
            auto width = [](const TypeInfo& t) -> int {
                if(t.klass || t.pointers > 0 || t.arrays > 0 || t.references > 0 || t.is_promise || t.is_tuple)
                {
                    return 0;
                }
                if(t.base == LexerIds::FLOAT)
                {
                    return 32;
                }
                if(t.base == LexerIds::DOUBLE)
                {
                    return 64;
                }
                if(t.base == LexerIds::BOOLEAN)
                {
                    return 8;
                }
                return t.Is_Integral() ? Integer_Bits(t.base) : 0;
            };
            int from_bits = width(actual);
            int to_bits = width(to);
            if(from_bits == 0 || to_bits == 0 || from_bits != to_bits)
            {
                Error(DiagnosticKind::TYPE_MISMATCH, &origin, "reinterpret",
                      "reinterpret<" + __Types.To_String(to) + ">(...) exige primitivos escalares do mesmo tamanho; '" +
                      __Types.To_String(from) + "' não pode ser reinterpretado.");
            }
            return;
        }

        if(kind == LexerIds::LOSS_CAST)
        {
            // loss_cast<T>(v) só faz sentido entre tipos numéricos.
            if(!actual.Is_Numeric() || !to.Is_Numeric())
            {
                Error(DiagnosticKind::TYPE_MISMATCH, &origin, "loss_cast",
                      "loss_cast<" + __Types.To_String(to) + ">(...) só converte entre tipos numéricos; '" +
                      __Types.To_String(from) + "' não pode ser convertido.");
            }
            return;
        }

        if(kind == LexerIds::CAST && actual.Is_Numeric() && to.Is_Numeric() &&
           __Types.Convert(actual, to) == Conversion::Narrowing)
        {
            // Uma constante que cabe no tipo de destino não perde dados.
            int64_t value = 0;
            if(actual.Is_Integral() && to.Is_Integral() && Evaluate_Constant(&operand, value, 0) &&
               Integer_Fits(to.base, value))
            {
                return;
            }
            Error(DiagnosticKind::NARROWING_CONVERSION, &origin, "cast",
                  "Conversão de '" + __Types.To_String(from) + "' para '" + __Types.To_String(to) +
                  "' perde dados. Use loss_cast<" + __Types.To_String(to) + ">(valor).");
        }
    }

    Expr_Result Checker::Analyze_Expression(const nodes::node* expression)
    {
        Expr_Result result;
        if(!expression)
        {
            return result;
        }

        switch(expression->id)
        {
            case vysionc::AstIds::VALUE_EXPR:
                return Analyze_Value(static_cast<const nodes::ValueExpr&>(*expression), *expression);

            case vysionc::AstIds::INTEGER_LITERAL:
                result.type = TypeInfo::Primitive(LexerIds::INT);
                result.is_rvalue = true;
                break;

            case vysionc::AstIds::FLOAT_LITERAL:
                result.type = TypeInfo::Primitive(LexerIds::DOUBLE);
                result.is_rvalue = true;
                break;

            case vysionc::AstIds::CHARACTER_LITERAL:
                result.type = TypeInfo::Primitive(LexerIds::CHAR);
                result.is_rvalue = true;
                break;

            case vysionc::AstIds::BOOLEAN_LITERAL:
                result.type = TypeInfo::Primitive(LexerIds::BOOLEAN);
                result.is_rvalue = true;
                break;

            case vysionc::AstIds::NULL_LITERAL:
                result.type = TypeInfo::Null();
                result.is_rvalue = true;
                break;

            case vysionc::AstIds::STRING_LITERAL:
            {
                // A string literal is a char[] (regras.txt: char[] Buf = new char[auto]"Hello World").
                TypeInfo text = TypeInfo::Primitive(LexerIds::CHAR);
                text.arrays = 1;
                result.type = text;
                result.is_rvalue = true;
                break;
            }

            case vysionc::AstIds::FORMAT_LITERAL:
                result.type = TypeInfo::Primitive(LexerIds::CHAR);
                result.type.arrays = 1;
                result.is_rvalue = true;
                break;

            case vysionc::AstIds::ASSIGNMENT_EXPR:
                return Analyze_Assignment(static_cast<const nodes::AssignmentExpr&>(*expression));

            case vysionc::AstIds::BINARY_EXPR:
                return Analyze_Binary(static_cast<const nodes::Binary&>(*expression));

            case vysionc::AstIds::UNARY_EXPR:
                return Analyze_Unary(static_cast<const nodes::UnaryExpr&>(*expression));

            case vysionc::AstIds::POSTFIX_EXPR:
                return Analyze_Postfix(static_cast<const nodes::PostfixExpr&>(*expression));

            case vysionc::AstIds::PRIMARY_EXPR:
                return Analyze_Expression(static_cast<const nodes::PrimaryExpr&>(*expression).value.get());

            case vysionc::AstIds::LAMBDA_EXPR:
                return Analyze_Lambda(static_cast<const nodes::LambdaExpr&>(*expression));

            default:
                return Analyze_Special(*expression);
        }
        return result;
    }

    Expr_Result Checker::Analyze_Special(const nodes::node& expression)
    {
        Expr_Result result;
        switch(expression.id)
        {
            case vysionc::AstIds::NEW_EXPR:
            {
                const auto& created = static_cast<const nodes::NewExpr&>(expression);
                Check_Type(created.type.get(), expression);
                std::vector<Expr_Result> arguments;
                for(const auto& argument : created.args)
                {
                    arguments.push_back(Analyze_Expression(argument.get()));
                }

                // The length of new T[N] must be an integer and must not be negative when it is constant.
                if(created.size)
                {
                    Expr_Result size = Analyze_Expression(created.size.get());
                    int64_t length = 0;
                    if(!size.type.is_unknown && !size.type.Is_Integral())
                    {
                        Error(DiagnosticKind::INVALID_ARRAY_SIZE, created.size.get(), "array",
                              "O tamanho do array deve ser inteiro.");
                    }
                    else if(Evaluate_Constant(created.size.get(), length, 0) && length < 0)
                    {
                        Error(DiagnosticKind::INVALID_ARRAY_SIZE, created.size.get(), "array",
                              "O tamanho do array não pode ser negativo.");
                    }
                }

                // new T[auto] needs a literal to take its length from.
                if(created.is_auto_size && !created.init)
                {
                    Error(DiagnosticKind::INVALID_ARRAY_SIZE, &expression, "array",
                          "new T[auto] exige um inicializador literal.");
                }

                if(created.type)
                {
                    result.type = __Types.From_Type(*created.type);
                    if(created.is_array)
                    {
                        // new T[...] yields T[]: one more array level than the element type.
                        result.type.arrays += 1;
                    }
                }

                if(created.init)
                {
                    Expr_Result initializer = Analyze_Expression(created.init.get());
                    if(!result.type.is_unknown)
                    {
                        Check_Assignable(initializer.type, result.type, *created.init, "array");
                    }
                }

                if(result.type.klass && result.type.klass->is_static_class && !created.is_array)
                {
                    Error(DiagnosticKind::INVALID_CONTEXT, &expression, result.type.klass->name,
                          "A classe estática '" + result.type.klass->name + "' não pode ser instanciada.");
                }

                // new Class(...) must match one of the class constructors.
                if(created.type && !created.is_array && result.type.klass && !result.type.klass->is_static_class && !result.type.is_unknown &&
                   result.type.pointers == 0 && result.type.arrays == 0)
                {
                    bool implicit_copy = arguments.size() == 1 && arguments[0].type.klass == result.type.klass &&
                                         arguments[0].type.pointers == 0 && arguments[0].type.arrays == 0;
                    bool explicit_copy = false;
                    if(implicit_copy && result.type.klass->body)
                    {
                        for(const Symbol* constructor : result.type.klass->body->Find_Local("<constructor>"))
                        {
                            const auto* declaration = constructor && constructor->declaration
                                                          ? static_cast<const nodes::ConstructorDecl*>(constructor->declaration)
                                                          : nullptr;
                            if(declaration && declaration->params.size() == 1 && declaration->params[0] &&
                               declaration->params[0]->t &&
                               __Types.From_Type(*declaration->params[0]->t).Same_As(arguments[0].type))
                            {
                                explicit_copy = true;
                                break;
                            }
                        }
                    }
                    if(!implicit_copy || explicit_copy)
                    {
                        Check_Constructor_Call(*result.type.klass, expression, arguments);
                    }
                }

                // Literal types take one initializer value directly; this is not a constructor call.
                if(!result.type.is_unknown && !result.type.klass && !result.type.is_tuple &&
                   result.type.arrays == 0 && result.type.pointers == 0 &&
                   (result.type.Is_Integral() || result.type.Is_Boolean()))
                {
                    if(arguments.size() > 1)
                    {
                        Error(DiagnosticKind::INVALID_ARGUMENTS, &expression, "new",
                              "A inicialização de um tipo literal aceita no máximo um valor.");
                    }
                    else if(arguments.size() == 1)
                    {
                        Check_Assignable(arguments[0].type, result.type, *created.args[0], "new");
                    }
                }

                if(!created.is_array && result.type.arrays == 1 && !result.type.klass)
                {
                    if(arguments.size() > 1)
                    {
                        Error(DiagnosticKind::INVALID_ARGUMENTS, &expression, "new array",
                              "A inicialização de um array aceita no máximo um valor.");
                    }
                    else if(arguments.size() == 1)
                    {
                        const auto* string_literal = dynamic_cast<const nodes::StringLiteral*>(created.args[0].get());
                        if(result.type.base != LexerIds::CHAR || !string_literal)
                        {
                            Error(DiagnosticKind::TYPE_MISMATCH, created.args[0].get(), "array",
                                  "O inicializador direto de array atualmente exige um literal de string e char[].");
                        }
                        else
                        {
                            Check_Assignable(arguments[0].type, result.type, *created.args[0], "new array");
                        }
                    }
                }

                // new tuple<T1, T2>(a, b): one argument per item, each convertible to its item type.
                // An untyped 'tuple' carries no item types, so it is not checked here.
                if(created.type && created.type->base == LexerIds::TUPLE && !created.type->args.empty() &&
                   result.type.is_tuple)
                {
                    const auto& items = result.type.tuple_items;
                    if(arguments.size() != items.size())
                    {
                        Error(DiagnosticKind::INVALID_ARGUMENTS, &expression, "tuple",
                              "A tupla tem " + std::to_string(items.size()) + " item(ns), mas recebeu " +
                              std::to_string(arguments.size()) + ".");
                    }
                    else
                    {
                        for(std::size_t i = 0; i < items.size(); ++i)
                        {
                            Check_Assignable(arguments[i].type, items[i], *created.args[i], "tuple");
                        }
                    }
                }

                result.is_rvalue = true;
                break;
            }

            case vysionc::AstIds::TUPLE_EXPR:
            {
                const auto& tuple = static_cast<const nodes::TupleExpr&>(expression);
                for(const auto& item : tuple.items)
                {
                    Analyze_Expression(item.get());
                }
                result.is_rvalue = true;
                break;
            }

            case vysionc::AstIds::CAST_EXPR:
            {
                const auto& cast = static_cast<const nodes::CastExpr&>(expression);
                Check_Type(cast.target.get(), expression);
                Expr_Result operand = Analyze_Expression(cast.operand.get());
                if(cast.target)
                {
                    result.type = __Types.From_Type(*cast.target);
                    Check_Cast(operand.type, result.type, expression, *cast.operand, cast.kind);
                }
                result.is_rvalue = true;
                break;
            }

            case vysionc::AstIds::TYPEID_EXPR:
            {
                const auto& typeid_expr = static_cast<const nodes::TypeidExpr&>(expression);
                Check_Type(typeid_expr.type.get(), expression);
                if(typeid_expr.expr)
                {
                    Analyze_Expression(typeid_expr.expr.get());
                }
                result.type = TypeInfo::Primitive(LexerIds::ULONG);
                result.is_rvalue = true;
                break;
            }

            case vysionc::AstIds::UNIONID_EXPR:
            {
                Expr_Result operand = Analyze_Expression(static_cast<const nodes::UnionidExpr&>(expression).operand.get());
                if(!operand.type.is_unknown && !Is_Union_Type(operand.type))
                {
                    Error(DiagnosticKind::TYPE_MISMATCH, &expression, "unionid",
                          "unionid exige uma union, mas recebeu '" + __Types.To_String(operand.type) + "'.");
                }
                result.is_rvalue = true;
                break;
            }

            case vysionc::AstIds::SIZEOF_EXPR:
            {
                const auto& sizeof_expr = static_cast<const nodes::SizeofExpr&>(expression);
                const bool use_expr = sizeof_expr.expr && (!sizeof_expr.type || Is_Variable_Name(*sizeof_expr.type));

                TypeInfo measured;
                if(use_expr)
                {
                    measured = Analyze_Expression(sizeof_expr.expr.get()).type;
                }
                else
                {
                    Check_Type(sizeof_expr.type.get(), expression);
                    measured = __Types.From_Type(*sizeof_expr.type);
                }

                int64_t bytes = 0;
                std::unordered_set<const Symbol*> visiting;
                if(!measured.is_unknown && Size_Of_Type(measured, bytes, visiting))
                {
                    __Sizeof_Values[&expression] = bytes;
                }
                else if(!measured.is_unknown)
                {
                    Error(DiagnosticKind::TYPE_MISMATCH, &expression, "sizeof",
                          "tipo sem layout suportado por sizeof.");
                }

                result.type = TypeInfo::Primitive(LexerIds::INT);
                result.is_rvalue = true;
                break;
            }

            case vysionc::AstIds::PULL_EXPR:
            {
                const auto& pull = static_cast<const nodes::PullExpr&>(expression);
                Check_Type(pull.type.get(), expression);
                Lookup found = __Resolver.Find(pull.target, __Resolver.Current());
                const nodes::item* parameter = nullptr;
                for(Symbol* symbol : found.symbols)
                {
                    if(symbol->kind == vysionc::AstIds::PARAMETER)
                    {
                        parameter = dynamic_cast<const nodes::item*>(symbol->declaration);
                    }
                }
                if(parameter == nullptr || !parameter->is_varg)
                {
                    Error(DiagnosticKind::INVALID_ARGUMENTS, &expression, pull.target,
                          "pull<T>() só pode ser usado sobre um parâmetro vargs, mas '" + pull.target + "' não é.");
                }
                if(pull.type)
                {
                    result.type = __Types.From_Type(*pull.type);
                }
                result.is_rvalue = true;
                break;
            }

            case vysionc::AstIds::PROMISE_EXPR:
                Check_Type(static_cast<const nodes::PromiseExpr&>(expression).type.get(), expression);
                result.is_rvalue = true;
                break;

            case vysionc::AstIds::REQUIRE_EXPR:
            {
                const auto& required = static_cast<const nodes::RequireExpr&>(expression);
                Expr_Result path = Analyze_Expression(required.path.get());
                if(path.type.base != LexerIds::CHAR || path.type.arrays != 1)
                    Error(DiagnosticKind::TYPE_MISMATCH, &expression, "require",
                          "require(path) exige um caminho do tipo char[].");
                result.type.base = LexerIds::VOID;
                result.type.is_unknown = false;
                result.type.is_module = true;
                result.is_rvalue = true;
                break;
            }

            case vysionc::AstIds::AWAIT_EXPR:
            {
                const auto& await_expr = static_cast<const nodes::AwaitExpr&>(expression);
                Expr_Result operand = Analyze_Expression(await_expr.operand.get());
                if(operand.type.is_promise && operand.type.promised)
                {
                    if(!operand.type.async_mut_items.empty())
                    {
                        std::vector<TypeInfo> items;
                        if(!operand.type.async_result_void)
                        {
                            items.push_back(*operand.type.promised);
                        }
                        items.insert(items.end(), operand.type.async_mut_items.begin(),
                                     operand.type.async_mut_items.end());
                        result.type = TypeInfo::Tuple(items);
                    }
                    else
                    {
                        result.type = *operand.type.promised;
                    }
                }
                else if(!operand.type.is_unknown)
                {
                    Error(DiagnosticKind::TYPE_MISMATCH, &expression, "await",
                          "'await' exige um valor do tipo promise<T>, mas é '" +
                          __Types.To_String(operand.type) + "'.");
                }
                result.is_rvalue = true;
                break;
            }

            default:
                break;
        }
        return result;
    }

    Expr_Result Checker::Analyze_Value(const nodes::ValueExpr& value, const nodes::node& origin)
    {
        Expr_Result result;

        if(value.value == "this")
        {
            if(__Classes.empty() || In_Static_Context())
            {
                Error(DiagnosticKind::INVALID_CONTEXT, &origin, value.value,
                      "'" + value.value + "' não pode ser usado fora de método de instância.");
                return result;
            }
            result.type = TypeInfo::Class(__Classes.back());
            result.is_rvalue = true;
            return result;
        }

        std::vector<std::string> names = Split_Path(value.value);
        std::vector<Symbol*> symbols;
        const Scope* scope = nullptr;

        // Hello.size() on an array variable: its length is produced by the bytegen.
        if(names.size() == 2 && names[1] == "size")
        {
            Lookup owner = __Resolver.Find(names[0], __Resolver.Current());
            for(const Symbol* candidate : owner.symbols)
            {
                if(candidate->type && candidate->type->arrays > 0)
                {
                    result.is_rvalue = true;
                    return result;
                }
            }
        }

        if(names.size() == 2 &&
           (names[1] == "load" || names[1] == "store" ||
            names[1] == "fetch_add" || names[1] == "fetch_sub"))
        {
            Lookup receiver = __Resolver.Find(names[0], __Resolver.Current());
            if(receiver.symbols.size() == 1 && receiver.symbols[0]->Is_Variable())
            {
                TypeInfo type = __Types.From_Symbol(*receiver.symbols[0]);
                if(type.is_atomic)
                {
                    result.type = type;
                    result.atomic_method = names[1];
                    result.is_rvalue = true;
                    return result;
                }
            }
        }

        // Member paths that start at 'this' or at a variable: this.x, p.x, p.m().
        // Each segment after the first is a member of the type reached so far.
        if(names.size() >= 2)
        {
            if(names[0] == "this")
            {
                if(__Classes.empty() || In_Static_Context())
                {
                    Error(DiagnosticKind::INVALID_CONTEXT, &origin, names[0],
                          "'this' não pode ser usado fora de método de instância.");
                    return result;
                }
                return Analyze_Member_Path(names, TypeInfo::Class(__Classes.back()), origin);
            }

            Lookup head = __Resolver.Find(names[0], __Resolver.Current());
            if(head.symbols.size() == 1 && head.symbols[0]->Is_Variable())
            {
                return Analyze_Member_Path(names, __Types.From_Symbol(*head.symbols[0]), origin);
            }
        }

        if(names.size() == 1)
        {
            Lookup found = __Resolver.Find(names[0], __Resolver.Current());
            symbols = found.symbols;
            scope = found.scope;
        }
        else
        {
            symbols = __Resolver.Resolve_Path(names, __Resolver.Current());
        }

        if(symbols.empty())
        {
            std::string name = Resolver::Join(names);
            Error(DiagnosticKind::UNDECLARED_IDENTIFIER, &origin, name,
                  "O identificador '" + name + "' não foi declarado.");
            return result;
        }

        // Métodos de instância não podem ser usados a partir de método static.
        if(scope && scope->kind == ScopeKind::Class && !__Classes.empty() && In_Static_Context())
        {
            bool only_instance = std::all_of(symbols.begin(), symbols.end(), [](const Symbol* symbol) {
                return symbol->Is_Function() && !symbol->is_static;
            });
            if(only_instance)
            {
                Error(DiagnosticKind::INVALID_CONTEXT, &origin, names[0],
                      "O membro de instância '" + names[0] + "' não pode ser acessado em contexto static.");
            }
        }

        result.symbols = symbols;
        if(symbols.size() == 1)
        {
            if(symbols[0]->kind == vysionc::AstIds::ENUM_MEMBER)
            {
                result.type = TypeInfo::Class(symbols[0]->owner);
            }
            else
            {
                result.type = __Types.From_Symbol(*symbols[0]);
            }
            if(symbols[0]->declaration &&
               symbols[0]->declaration->id == vysionc::AstIds::VAR_DECL)
            {
                const auto& variable = static_cast<const nodes::VarDecl&>(*symbols[0]->declaration);
                if(variable.init && (result.type.is_unknown || result.type.is_promise) &&
                   __Resolving_Initializer_Types.insert(symbols[0]).second)
                {
                    Expr_Result initializer = Analyze_Expression(variable.init.get());
                    __Resolving_Initializer_Types.erase(symbols[0]);
                    if(result.type.is_unknown)
                    {
                        result.type = initializer.type;
                    }
                    else if(result.type.is_promise && initializer.type.is_promise &&
                            result.type.promised && initializer.type.promised &&
                            result.type.promised->Same_As(*initializer.type.promised))
                    {
                        result.type.async_mut_items = initializer.type.async_mut_items;
                        result.type.async_mut_indices = initializer.type.async_mut_indices;
                        result.type.async_result_void = initializer.type.async_result_void;
                    }
                }
            }
        }
        result.is_rvalue = !std::any_of(symbols.begin(), symbols.end(), [](const Symbol* symbol) {
            return symbol->Is_Variable();
        });
        return result;
    }

    Expr_Result Checker::Analyze_Assignment(const nodes::AssignmentExpr& expression)
    {
        Expr_Result target = Analyze_Expression(expression.target.get());
        Expr_Result value = Analyze_Expression(expression.value.get());
        std::string element = Name_Of(target);

        if(target.is_rvalue)
        {
            Error(DiagnosticKind::INVALID_ASSIGNMENT, expression.target.get(), element,
                  "A expressão à esquerda da atribuição não pode ser modificada.");
        }
        else if(target.type.is_const)
        {
            Error(DiagnosticKind::INVALID_ASSIGNMENT, expression.target.get(), element,
                  "'" + element + "' é const e não pode ser modificado.");
        }
        else if(expression.op == LexerIds::OP_ASSIGN && expression.value)
        {
            Check_Assignable(value.type, target.type, *expression.value, element);
        }
        else if(expression.op != LexerIds::OP_ASSIGN && expression.value)
        {
            if(target.type.klass != nullptr)
            {
                if(const Symbol* method = Find_Operator(target.type, expression.op))
                {
                    Check_Assignable(value.type, Operator_Parameter(*method->Function()), *expression.value, element);
                }
                else
                {
                    Error(DiagnosticKind::INVALID_ASSIGNMENT, expression.target.get(), element,
                          "O tipo '" + __Types.To_String(target.type) +
                          "' nao possui overload para a atribuicao composta.");
                }
            }
            else
            {
                LexerIds base = Compound_Base_Operator(expression.op);
                bool valid = false;
                __Types.Binary(target.type, value.type, base, valid);
                if(base == LexerIds::UNKNOWN || !valid)
                {
                    Error(DiagnosticKind::INVALID_ASSIGNMENT, expression.target.get(), element,
                          "O operador de atribuicao composta nao e valido para os tipos '" +
                          __Types.To_String(target.type) + "' e '" + __Types.To_String(value.type) + "'.");
                }
            }
        }

        Expr_Result result;
        result.type = target.type;
        result.is_rvalue = true;
        return result;
    }

    const Symbol* Checker::Find_Operator(const TypeInfo& type, LexerIds op)
    {
        if(type.klass == nullptr || type.is_atomic || type.pointers != 0 || type.arrays != 0)
        {
            return nullptr;
        }

        for(const Symbol* candidate : __Resolver.Find_Members(*type.klass, Operator_Method_Name(op)))
        {
            const nodes::FuncDecl* declaration = candidate->Function();
            if(declaration != nullptr && !declaration->is_static && declaration->operator_op == op &&
               declaration->params.size() == 1)
            {
                return candidate;
            }
        }
        return nullptr;
    }

    TypeInfo Checker::Operator_Parameter(const nodes::FuncDecl& declaration)
    {
        return __Types.From_Type(*declaration.params[0]->t);
    }

    TypeInfo Checker::Operator_Result(const nodes::FuncDecl& declaration)
    {
        if(declaration.return_type)
        {
            return __Types.From_Type(*declaration.return_type);
        }
        return TypeInfo::Primitive(LexerIds::VOID);
    }

    Expr_Result Checker::Analyze_Binary(const nodes::Binary& expression)
    {
        Expr_Result result;
        if(expression.operands.empty())
        {
            return result;
        }

        TypeInfo accumulated = Analyze_Expression(expression.operands[0].get()).type;
        for(std::size_t i = 1; i < expression.operands.size(); ++i)
        {
            LexerIds op = (i - 1 < expression.ops.size()) ? expression.ops[i - 1] : LexerIds::UNKNOWN;
            Expr_Result operand = Analyze_Expression(expression.operands[i].get());

            // A binary operator on a class value uses its overload when one is declared.
            if(expression.operands.size() == 2)
            {
                if(const Symbol* method = Find_Operator(accumulated, op))
                {
                    const nodes::FuncDecl* declaration = method->Function();
                    Check_Assignable(operand.type, Operator_Parameter(*declaration), *expression.operands[1],
                                     "operator");
                    result.type = Operator_Result(*declaration);
                    result.is_rvalue = true;
                    return result;
                }
            }

            bool valid = true;
            TypeInfo next = __Types.Binary(accumulated, operand.type, op, valid);
            if(!valid)
            {
                Error(DiagnosticKind::TYPE_MISMATCH, &expression, Operator_Name(op),
                      "O operador '" + std::string(Operator_Name(op)) + "' não é aplicável entre '" +
                      __Types.To_String(accumulated) + "' e '" + __Types.To_String(operand.type) + "'.");
            }
            accumulated = next;
        }

        result.type = accumulated;
        result.is_rvalue = true;
        return result;
    }

    Expr_Result Checker::Analyze_Unary(const nodes::UnaryExpr& expression)
    {
        Expr_Result operand = Analyze_Expression(expression.operand.get());
        std::string element = Name_Of(operand);

        bool is_increment = expression.op == LexerIds::OP_INCREMENT || expression.op == LexerIds::OP_DECREMENT;
        if(is_increment)
        {
            if(operand.is_rvalue)
            {
                Error(DiagnosticKind::INVALID_ASSIGNMENT, &expression, element,
                      "O operando de '" + std::string(Operator_Name(expression.op)) + "' não pode ser modificado.");
            }
            else if(operand.type.is_const)
            {
                Error(DiagnosticKind::INVALID_ASSIGNMENT, &expression, element,
                      "'" + element + "' é const e não pode ser modificado.");
            }
        }

        bool valid = true;
        TypeInfo type = __Types.Unary(operand.type, expression.op, valid);
        if(!valid)
        {
            Error(DiagnosticKind::TYPE_MISMATCH, &expression, Operator_Name(expression.op),
                  "O operador '" + std::string(Operator_Name(expression.op)) + "' não é aplicável a '" +
                  __Types.To_String(operand.type) + "'.");
        }

        Expr_Result result;
        result.type = type;
        result.is_rvalue = true;
        return result;
    }

    Expr_Result Checker::Analyze_Postfix(const nodes::PostfixExpr& expression)
    {
        const nodes::node* primary_node = expression.primary.get();
        if(const auto* primary_expr = dynamic_cast<const nodes::PrimaryExpr*>(primary_node))
        {
            primary_node = primary_expr->value.get();
        }
        const auto* primary = dynamic_cast<const nodes::ValueExpr*>(primary_node);
        if(primary && primary->value == "yield" && expression.parts.size() == 2)
        {
            const auto* member = dynamic_cast<const nodes::MemberExpr*>(expression.parts[0].get());
            const auto* call = dynamic_cast<const nodes::CallExpr*>(expression.parts[1].get());
            if(member && member->name == "back" && call && call->args.empty())
            {
                Expr_Result result;
                Function_Context* function = Current_Function();
                if(!function || function->yield_loop_depth <= 0 || function->yield_bindings.empty())
                {
                    Error(DiagnosticKind::INVALID_MODIFIER, &expression, "yield.back()",
                          "'yield.back()' só pode ser usado dentro de 'when yield.update()'.");
                    return result;
                }
                result.type = function->yield_bindings.back();
                result.is_rvalue = true;
                return result;
            }
        }

        Expr_Result current = Analyze_Expression(expression.primary.get());

        for(const auto& part : expression.parts)
        {
            if(!part)
            {
                continue;
            }

            switch(part->id)
            {
                case vysionc::AstIds::CALL_EXPR:
                {
                    const auto& call = static_cast<const nodes::CallExpr&>(*part);
                    std::vector<Expr_Result> arguments;
                    for(const auto& argument : call.args)
                    {
                        arguments.push_back(Analyze_Expression(argument.get()));
                    }
                    current = Analyze_Call(call, current, arguments);
                    break;
                }

                case vysionc::AstIds::INDEX_EXPR:
                {
                    const auto& index = static_cast<const nodes::IndexExpr&>(*part);
                    Expr_Result index_value = Analyze_Expression(index.index.get());
                    if(!index_value.type.is_unknown && !index_value.type.Is_Integral())
                    {
                        Error(DiagnosticKind::TYPE_MISMATCH, index.index.get(), "[]",
                              "O indice deve ter tipo inteiro.");
                    }
                    Expr_Result element;
                    const nodes::item* varg_parameter = nullptr;
                    if(current.symbols.size() == 1 && current.symbols[0] &&
                       current.symbols[0]->kind == vysionc::AstIds::PARAMETER)
                    {
                        varg_parameter = dynamic_cast<const nodes::item*>(current.symbols[0]->declaration);
                    }
                    if(varg_parameter && varg_parameter->is_varg)
                    {
                        if(varg_parameter->t)
                        {
                            element.type = __Types.From_Type(*varg_parameter->t);
                        }
                        element.is_rvalue = true;
                    }
                    else if(!current.type.is_unknown && current.type.arrays > 0)
                    {
                        element.type = current.type;
                        element.type.arrays -= 1;
                        element.is_rvalue = false;
                    }
                    current = element;
                    break;
                }

                case vysionc::AstIds::MEMBER_EXPR:
                    current = Analyze_Member(static_cast<const nodes::MemberExpr&>(*part), current);
                    break;

                default:
                    current = Expr_Result{};
                    break;
            }
        }

        return current;
    }

    Expr_Result Checker::Analyze_Call(const nodes::CallExpr& call, const Expr_Result& callee,
                                      const std::vector<Expr_Result>& arguments)
    {
        Expr_Result result;
        if(!callee.module_method.empty())
        {
            if(callee.module_method == "has")
            {
                if(arguments.size() != 1 || arguments[0].type.base != LexerIds::CHAR ||
                   arguments[0].type.arrays != 1)
                    Error(DiagnosticKind::INVALID_ARGUMENTS, &call, "module_t.has",
                          "has exige exatamente um nome de símbolo do tipo char[].");
                result.type = TypeInfo::Primitive(LexerIds::BOOLEAN);
            }
            else
            {
                Symbol* target = nullptr;
                if(callee.type.module_api)
                    for(Symbol* candidate : __Resolver.Find_Members(*callee.type.module_api, callee.module_method))
                        if(candidate->Is_Function() && candidate->is_static)
                        {
                            target = candidate;
                            break;
                        }
                if(callee.type.module_api && !target)
                    Error(DiagnosticKind::UNDECLARED_MEMBER, &call, callee.module_method,
                          "A assinatura tipada não declara a função exportada '" + callee.module_method + "'.");
                if(target && target->Function())
                {
                    const nodes::FuncDecl* fn = target->Function();
                    if(fn->params.size() != arguments.size())
                        Error(DiagnosticKind::INVALID_ARGUMENTS, &call, callee.module_method,
                              "quantidade de argumentos incompatível com a assinatura do módulo.");
                    for(std::size_t i = 0; i < std::min(fn->params.size(), arguments.size()); ++i)
                        if(fn->params[i] && fn->params[i]->t)
                            Check_Assignable(arguments[i].type, __Types.From_Type(*fn->params[i]->t),
                                             *call.args[i], callee.module_method);
                    result.type = fn->return_type ? __Types.From_Type(*fn->return_type)
                                                  : TypeInfo::Primitive(LexerIds::VOID);
                }
                else result.type = TypeInfo::Primitive(LexerIds::VOID);
            }
            result.is_rvalue = true;
            return result;
        }
        if(callee.type.is_atomic && callee.type.atomic_value && !callee.atomic_method.empty())
        {
            TypeInfo inner = *callee.type.atomic_value;
            bool valid_method = callee.atomic_method == "load" || callee.atomic_method == "store" ||
                                callee.atomic_method == "fetch_add" || callee.atomic_method == "fetch_sub";
            std::size_t expected = callee.atomic_method == "load" ? 0 : 1;
            if(!valid_method || arguments.size() != expected)
            {
                Error(DiagnosticKind::INVALID_ARGUMENTS, &call, callee.atomic_method,
                      "método atomic<T> inexistente ou com quantidade de argumentos inválida.");
                return result;
            }
            if(expected == 1)
            {
                Check_Assignable(arguments[0].type, inner, *call.args[0], callee.atomic_method);
            }
            result.type = callee.atomic_method == "store" ? TypeInfo::Primitive(LexerIds::VOID) : inner;
            result.is_rvalue = true;
            return result;
        }
        // __id() on a class instance: no arguments, returns the runtime type id as ulong.
        if(callee.intrinsic_method == "__id")
        {
            if(!arguments.empty())
            {
                Error(DiagnosticKind::INVALID_ARGUMENTS, &call, "__id",
                      "__id() não recebe argumentos.");
            }
            result.type = TypeInfo::Primitive(LexerIds::ULONG);
            result.is_rvalue = true;
            return result;
        }

        if(callee.symbols.empty())
        {
            return result;   // callee desconhecido: a causa já foi reportada
        }

        // Construção de objeto: o nome referencia uma classe.
        bool only_types = std::all_of(callee.symbols.begin(), callee.symbols.end(), [](const Symbol* symbol) {
            return symbol->Is_Type();
        });
        if(only_types)
        {
            result.type = TypeInfo::Class(callee.symbols[0]);
            result.is_rvalue = true;
            return result;
        }

        std::vector<Symbol*> functions;
        for(Symbol* symbol : callee.symbols)
        {
            if(symbol->Is_Function())
            {
                functions.push_back(symbol);
            }
        }

        // Variáveis podem guardar lambdas; o tipo não é conhecido aqui.
        if(functions.empty())
        {
            bool only_variables = std::all_of(callee.symbols.begin(), callee.symbols.end(), [](const Symbol* symbol) {
                return symbol->Is_Variable();
            });
            if(!only_variables)
            {
                std::string name = Name_Of(callee);
                Error(DiagnosticKind::NOT_CALLABLE, &call, name,
                      "'" + name + "' não é uma função e não pode ser chamado.");
            }
            result.is_rvalue = true;
            return result;
        }

        std::string name = functions[0]->name;

        // Escopo global: somente chamadas constantes são permitidas.
        if(__Global != Global_Context::None)
        {
            bool constant = std::any_of(functions.begin(), functions.end(), [](const Symbol* symbol) {
                return symbol->is_constant;
            });
            if(!constant)
            {
                ++__Non_Constant_Calls;
                if(__Global == Global_Context::Initializer)
                {
                    Error(DiagnosticKind::GLOBAL_INIT_NON_CONSTANT_CALL, &call, name,
                          "A chamada não constante de '" + name +
                          "' não é permitida na inicialização de variável global.");
                }
                else
                {
                    Error(DiagnosticKind::GLOBAL_NON_CONSTANT_CALL, &call, name,
                          "A chamada não constante de '" + name + "' não é permitida no escopo global.");
                }
            }
        }

        std::vector<Symbol*> matching;
        for(Symbol* function : functions)
        {
            const nodes::FuncDecl* declaration = function->Function();
            if(declaration && Accepts_Arity(declaration->params, arguments.size()))
            {
                matching.push_back(function);
            }
        }

        if(matching.empty())
        {
            Error(DiagnosticKind::INVALID_ARGUMENTS, &call, name,
                  "Nenhuma sobrecarga de '" + name + "' aceita " + std::to_string(arguments.size()) +
                  " argumento(s).");
            return result;
        }

        if(matching.size() == 1)
        {
            const nodes::FuncDecl* declaration = matching[0]->Function();
            const nodes::FuncDecl* callee_declaration = declaration;
            const bool is_async = callee_declaration != nullptr && callee_declaration->is_async;
            const bool is_generator = callee_declaration != nullptr && callee_declaration->is_yield;
            std::size_t count = std::min(declaration->params.size(), arguments.size());
            for(std::size_t i = 0; i < count; ++i)
            {
                const auto& parameter = declaration->params[i];
                if(!parameter || parameter->is_varg || !parameter->t)
                {
                    break;
                }
                if(i < call.args.size() && call.args[i])
                {
                    TypeInfo parameter_type = __Types.From_Type(*parameter->t);
                    if(is_async && parameter->is_mut)
                    {
                        if(!parameter_type.is_atomic || !arguments[i].type.is_atomic ||
                           !parameter_type.Same_As(arguments[i].type) || arguments[i].is_rvalue)
                        {
                            Error(DiagnosticKind::TYPE_MISMATCH, call.args[i].get(), parameter->name,
                                  "argumento de parâmetro mut async deve ser uma variável atomic<T> compatível.");
                        }
                    }
                    else
                    {
                        Check_Assignable(arguments[i].type, parameter_type, *call.args[i], parameter->name);
                    }
                }
            }

            if(!declaration->params.empty() && declaration->params.back() &&
               declaration->params.back()->is_varg && declaration->params.back()->t &&
               declaration->params.back()->t->base != LexerIds::FORMAT)
            {
                const std::size_t fixed = declaration->params.size() - 1;
                TypeInfo expected = __Types.From_Type(*declaration->params.back()->t);
                for(std::size_t i = fixed; i < arguments.size() && i < call.args.size(); ++i)
                {
                    if(call.args[i])
                    {
                        Check_Assignable(arguments[i].type, expected, *call.args[i],
                                         declaration->params.back()->name);
                    }
                }
            }

            if(!declaration->params.empty() && declaration->params.back() &&
               declaration->params.back()->is_varg && declaration->params.back()->t &&
               declaration->params.back()->t->base == LexerIds::FORMAT)
            {
                const std::size_t fixed = declaration->params.size() - 1;
                const nodes::TypedefDecl* schema = nullptr;
                if(fixed > 0 && declaration->params[0] && declaration->params[0]->t &&
                   declaration->params[0]->t->name && !declaration->params[0]->t->name->Names.empty())
                {
                    const auto& names = declaration->params[0]->t->name->Names;
                    schema = __Resolver.Find_Format(names.back());
                }
                if(!schema)
                {
                    Error(DiagnosticKind::TYPE_MISMATCH, &call, name,
                          "O primeiro parâmetro de uma função com vargs format deve usar um tipo com regras format declaradas.");
                }
                else if(fixed == 0 || call.args.empty() || !call.args[0])
                {
                    Error(DiagnosticKind::INVALID_ARGUMENTS, &call, name,
                          "Uma chamada com vargs format precisa fornecer a string de formato no primeiro parâmetro.");
                }
                else
                {
                    const nodes::ValueExpr* literal = dynamic_cast<const nodes::StringLiteral*>(call.args[0].get());
                    if(!literal)
                        literal = dynamic_cast<const nodes::FormatLiteral*>(call.args[0].get());
                    if(!literal)
                    {
                        if(const auto* primary = dynamic_cast<const nodes::PrimaryExpr*>(call.args[0].get()))
                        {
                            literal = dynamic_cast<const nodes::StringLiteral*>(primary->value.get());
                            if(!literal)
                                literal = dynamic_cast<const nodes::FormatLiteral*>(primary->value.get());
                        }
                    }
                    if(!literal)
                    {
                        Error(DiagnosticKind::NOT_CONSTANT_EXPRESSION, call.args[0].get(), name,
                              "A string de uma chamada com vargs format deve ser literal para validar os argumentos.");
                    }
                    else
                    {
                        std::string format_text = literal->value;
                        if(format_text.size() >= 2 && format_text.front() == '"' && format_text.back() == '"')
                            format_text = format_text.substr(1, format_text.size() - 2);
                        std::size_t extra = fixed;
                        for(std::size_t cursor = 0; cursor < format_text.size();)
                        {
                            if(format_text[cursor] != '%')
                            {
                                ++cursor;
                                continue;
                            }
                            const nodes::TypedefDecl::Rule* matched_rule = nullptr;
                            std::string matched_key;
                            for(const auto& rule : schema->format_rules)
                            {
                                std::string key = rule.specifier;
                                if(key.size() >= 2 && key.front() == '"' && key.back() == '"')
                                    key = key.substr(1, key.size() - 2);
                                if(key.size() > matched_key.size() && format_text.compare(cursor, key.size(), key) == 0)
                                {
                                    matched_rule = &rule;
                                    matched_key = std::move(key);
                                }
                            }
                            if(!matched_rule)
                            {
                                Error(DiagnosticKind::INVALID_ARGUMENTS, call.args[0].get(), "%",
                                      "O especificador de formato na string não possui uma regra declarada.");
                                ++cursor;
                                continue;
                            }
                            if(extra >= arguments.size())
                            {
                                Error(DiagnosticKind::INVALID_ARGUMENTS, &call, matched_key,
                                      "Falta um argumento para o especificador '" + matched_key + "'.");
                            }
                            else if(matched_rule->type)
                            {
                                Check_Assignable(arguments[extra].type, __Types.From_Type(*matched_rule->type),
                                                 *call.args[extra], matched_key);
                            }
                            ++extra;
                            cursor += matched_key.size();
                        }
                        if(extra != arguments.size())
                            Error(DiagnosticKind::INVALID_ARGUMENTS, &call, name,
                                  "A quantidade de argumentos extras não corresponde aos especificadores da string.");
                    }
                }
            }

            if(matching[0]->type)
            {
                result.type = __Types.From_Type(*matching[0]->type);
            }
            else if(is_async)
            {
                result.type = TypeInfo::Primitive(LexerIds::VOID);
            }

            // Calling an async function starts it and yields a promise for its result.
            if(is_generator && !result.type.is_unknown)
            {
                result.type = TypeInfo::Generator(result.type);
            }
            else if(is_async && !result.type.is_unknown)
            {
                result.type = TypeInfo::Promise(result.type);
                result.type.async_result_void = result.type.promised && result.type.promised->Is_Void();
                for(std::size_t i = 0; i < callee_declaration->params.size(); ++i)
                {
                    const nodes::item& parameter = *callee_declaration->params[i];
                    TypeInfo parameter_type = parameter.t ? __Types.From_Type(*parameter.t) : TypeInfo::Unknown();
                    if(!parameter.is_mut)
                    {
                        continue;
                    }
                    if(!parameter_type.is_atomic || !parameter_type.atomic_value)
                    {
                        Error(DiagnosticKind::TYPE_MISMATCH, &call, parameter.name,
                              "parâmetros mut de funções async devem usar atomic<T>.");
                        continue;
                    }
                    if(!parameter_type.atomic_value->Is_Integral())
                    {
                        Error(DiagnosticKind::TYPE_MISMATCH, &call, parameter.name,
                              "atomic<T> mut em async exige um tipo inteiro escalar.");
                        continue;
                    }
                    result.type.async_mut_items.push_back(*parameter_type.atomic_value);
                    result.type.async_mut_indices.push_back(static_cast<uint32_t>(i));
                }
            }
        }

        result.is_rvalue = true;
        return result;
    }

    // Picks the constructor of 'klass' for a new expression and reports a mismatch.
    // Only the constructors declared by the class itself are considered: they are not inherited.
    void Checker::Check_Constructor_Call(const Symbol& klass, const nodes::node& origin,
                                         const std::vector<Expr_Result>& arguments)
    {
        std::vector<Symbol*> constructors;
        if(klass.body)
        {
            constructors = klass.body->Find_Local("<constructor>");
        }

        if(constructors.empty())
        {
            // No declared constructor: only the implicit default constructor exists.
            if(!arguments.empty())
            {
                Error(DiagnosticKind::INVALID_ARGUMENTS, &origin, klass.name,
                      "'" + klass.name + "' não declara construtor e não aceita " +
                      std::to_string(arguments.size()) + " argumento(s).");
            }
            return;
        }

        bool arity_matches = false;
        for(const Symbol* constructor : constructors)
        {
            const auto& declaration = static_cast<const nodes::ConstructorDecl&>(*constructor->declaration);
            if(!Accepts_Arity(declaration.params, arguments.size()))
            {
                continue;
            }
            arity_matches = true;

            bool convertible = true;
            for(std::size_t i = 0; i < arguments.size() && i < declaration.params.size(); ++i)
            {
                const auto& parameter = declaration.params[i];
                if(!parameter || parameter->is_varg || !parameter->t)
                {
                    continue;
                }
                TypeInfo expected = __Types.From_Type(*parameter->t);
                if(__Types.Convert(arguments[i].type, expected) == Conversion::Incompatible)
                {
                    convertible = false;
                    break;
                }
            }
            if(convertible)
            {
                return;   // this constructor accepts the arguments
            }
        }

        if(!arity_matches)
        {
            Error(DiagnosticKind::INVALID_ARGUMENTS, &origin, klass.name,
                  "Nenhum construtor de '" + klass.name + "' aceita " + std::to_string(arguments.size()) +
                  " argumento(s).");
        }
        else
        {
            Error(DiagnosticKind::INVALID_ARGUMENTS, &origin, klass.name,
                  "Nenhum construtor de '" + klass.name + "' aceita os tipos dos argumentos informados.");
        }
    }

    // Resolves a dotted path whose first segment is a variable or 'this'.
    // 'start' is the type of that first segment. Every later segment must be a member of the type before it.
    Expr_Result Checker::Analyze_Member_Path(const std::vector<std::string>& names, const TypeInfo& start,
                                             const nodes::node& origin)
    {
        Expr_Result result;

        TypeInfo current = start;
        std::vector<Symbol*> members;

        for(std::size_t i = 1; i < names.size(); ++i)
        {
            if(current.is_unknown)
            {
                return result;   // unknown type: the cause is reported where the value was declared
            }
            if(!current.klass || current.arrays > 0)
            {
                Error(DiagnosticKind::UNDECLARED_MEMBER, &origin, names[i],
                      "O tipo '" + __Types.To_String(current) + "' não possui membros.");
                return result;
            }

            members = __Resolver.Find_Members(*current.klass, names[i]);

            // Runtime intrinsic __id() as the last segment of a path on a class instance (see Analyze_Member).
            if(members.empty() && names[i] == "__id" && i + 1 == names.size() && !current.klass->is_static_class &&
               current.arrays == 0 && current.pointers == 0)
            {
                result.type = TypeInfo::Primitive(LexerIds::ULONG);
                result.intrinsic_method = names[i];
                result.is_rvalue = true;
                return result;
            }

            if(members.empty())
            {
                Error(DiagnosticKind::UNDECLARED_MEMBER, &origin, names[i],
                      "O membro '" + names[i] + "' não existe em '" + current.klass->name + "'.");
                return result;
            }

            Symbol* first = members[0];
            if(!Can_Access(*first))
            {
                std::string owner_name = first->owner ? first->owner->name : current.klass->name;
                Error(DiagnosticKind::INVALID_MODIFIER, &origin, names[i],
                      "O membro '" + names[i] + "' é privado de '" + owner_name + "'.");
            }

            const bool is_variable = members.size() == 1 && first->Is_Variable();
            if(i + 1 < names.size() && !is_variable)
            {
                // A method or an overload set cannot be the owner of a further member.
                Error(DiagnosticKind::UNDECLARED_MEMBER, &origin, names[i],
                      "'" + names[i] + "' não é um campo e não possui membros.");
                return result;
            }
            current = is_variable ? __Types.From_Symbol(*first) : TypeInfo::Unknown();
        }

        result.symbols = members;
        if(members.size() == 1)
        {
            result.type = __Types.From_Symbol(*members[0]);
            result.is_rvalue = !members[0]->Is_Variable();
        }
        else
        {
            result.is_rvalue = true;
        }
        return result;
    }

    Expr_Result Checker::Analyze_Member(const nodes::MemberExpr& member, const Expr_Result& object)
    {
        Expr_Result result;

        if(object.type.is_module)
        {
            result.type = object.type;
            result.module_method = member.name;
            result.is_rvalue = true;
            return result;
        }

        if(object.type.is_atomic && object.type.atomic_value)
        {
            result.type = object.type;
            result.atomic_method = member.name;
            return result;
        }

        const Symbol* klass = nullptr;
        if(object.symbols.size() == 1 && (object.symbols[0]->Is_Type() || object.symbols[0]->Is_Namespace()))
        {
            klass = object.symbols[0];
        }
        else if(!object.type.is_unknown && object.type.klass && object.type.arrays == 0)
        {
            klass = object.type.klass;
        }

        if(!klass)
        {
            return result;   // tipo desconhecido: não há como verificar o membro
        }

        std::vector<Symbol*> members = __Resolver.Find_Members(*klass, member.name);

        // __id() is a runtime intrinsic: it reads the type id stored in the object header. A user-declared
        // member with the same name always wins, so the intrinsic only applies when nothing else matches.
        const bool is_instance = !(object.symbols.size() == 1 &&
                                   (object.symbols[0]->Is_Type() || object.symbols[0]->Is_Namespace()));
        if(members.empty() && member.name == "__id" && is_instance && !klass->is_static_class &&
           object.type.arrays == 0 && object.type.pointers == 0)
        {
            result.type = TypeInfo::Primitive(LexerIds::ULONG);
            result.intrinsic_method = member.name;
            result.is_rvalue = true;
            return result;
        }

        if(members.empty())
        {
            Error(DiagnosticKind::UNDECLARED_MEMBER, &member, member.name,
                  "O membro '" + member.name + "' não existe em '" + klass->name + "'.");
            return result;
        }

        Symbol* first = members[0];
        if(!Can_Access(*first))
        {
            std::string owner_name = first->owner ? first->owner->name : klass->name;
            Error(DiagnosticKind::INVALID_MODIFIER, &member, member.name,
                  "O membro '" + member.name + "' é privado de '" + owner_name + "'.");
        }

        result.symbols = members;
        if(members.size() == 1)
        {
            result.type = __Types.From_Symbol(*first);
            result.is_rvalue = !first->Is_Variable();
        }
        else
        {
            result.is_rvalue = true;
        }
        return result;
    }

    Expr_Result Checker::Analyze_Lambda(const nodes::LambdaExpr& lambda)
    {
        Function_Context context;
        context.kind = Function_Kind::Lambda;
        context.is_static = In_Static_Context();

        Global_Context saved = __Global;
        __Global = Global_Context::None;

        __Resolver.Enter(__Resolver.Create_Scope(ScopeKind::Function, __Resolver.Current()));
        for(const auto& parameter : lambda.params)
        {
            if(!parameter)
            {
                continue;
            }
            Check_Type(parameter->t.get(), *parameter);
            __Resolver.Declare_Local(parameter->name, vysionc::AstIds::PARAMETER, *parameter, parameter->t.get());
        }

        __Functions.push_back(context);
        if(lambda.body)
        {
            Check_Block(*lambda.body, false);
        }
        if(lambda.expr)
        {
            Analyze_Expression(lambda.expr.get());
        }
        __Functions.pop_back();

        __Resolver.Leave();
        __Global = saved;

        Expr_Result result;
        result.is_rvalue = true;
        return result;
    }

    Function_Context* Checker::Current_Function()
    {
        return __Functions.empty() ? nullptr : &__Functions.back();
    }

    bool Checker::In_Static_Context() const
    {
        return __Functions.empty() || __Functions.back().is_static;
    }

    bool Checker::Inside_Class(const Symbol* owner) const
    {
        if(!owner)
        {
            return true;
        }
        return std::find(__Classes.begin(), __Classes.end(), owner) != __Classes.end();
    }

    bool Checker::Can_Access(const Symbol& member) const
    {
        if(member.access == LexerIds::PUBLIC || member.owner == nullptr || Inside_Class(member.owner))
        {
            return true;
        }

        const Symbol& owner = *member.owner;
        const Function_Context* function = __Functions.empty() ? nullptr : &__Functions.back();
        if(function && function->symbol &&
           std::find(owner.friend_functions.begin(), owner.friend_functions.end(), function->symbol) !=
               owner.friend_functions.end())
        {
            return true;
        }
        for(const Symbol* current : __Classes)
        {
            if(!current)
            {
                continue;
            }
            if(std::find(owner.friend_classes.begin(), owner.friend_classes.end(), current) !=
               owner.friend_classes.end())
            {
                return true;
            }
            if(member.access == LexerIds::PROTECTED && __Types.Is_Derived(*current, owner))
            {
                return true;
            }
        }
        return false;
    }
}
