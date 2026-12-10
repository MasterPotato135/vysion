#include <sema/resolver.hpp>
#include <builtins/namespace.hpp>
#include <functional>
#include <set>
#include <cstdlib>
#include <algorithm>

namespace vysionc
{
    bool Resolver::Evaluate_Inline_Constant(const nodes::node* expression, const Scope& scope,
                                            int64_t& value, int depth) const
    {
        if(!expression || depth > 64) return false;
        if(expression->id == vysionc::AstIds::PRIMARY_EXPR)
            return Evaluate_Inline_Constant(static_cast<const nodes::PrimaryExpr*>(expression)->value.get(), scope, value, depth + 1);
        if(expression->id == vysionc::AstIds::POSTFIX_EXPR)
        {
            const auto& postfix = static_cast<const nodes::PostfixExpr&>(*expression);
            return postfix.parts.empty() && Evaluate_Inline_Constant(postfix.primary.get(), scope, value, depth + 1);
        }
        if(expression->id == vysionc::AstIds::INTEGER_LITERAL)
        {
            std::string text = static_cast<const nodes::ValueExpr*>(expression)->value;
            text.erase(std::remove(text.begin(), text.end(), '_'), text.end());
            int base = 10;
            const char* begin = text.c_str();
            if(text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X'))
            {
                base = 16;
                begin += 2;
            }
            char* end = nullptr;
            value = std::strtoll(begin, &end, base);
            return end && *end == '\0';
        }
        if(expression->id == vysionc::AstIds::BOOLEAN_LITERAL)
        {
            const std::string& text = static_cast<const nodes::ValueExpr*>(expression)->value;
            value = (text == "True" || text == "true" || text == "1");
            return text == "True" || text == "true" || text == "False" || text == "false";
        }
        if(expression->id == vysionc::AstIds::VALUE_EXPR)
        {
            const std::string& name = static_cast<const nodes::ValueExpr*>(expression)->value;
            auto found = Find(name, &scope);
            if(found.symbols.size() != 1 || !found.symbols.front()->declaration ||
               !found.symbols.front()->type || !found.symbols.front()->type->is_const) return false;
            const nodes::node* init = nullptr;
            if(found.symbols.front()->declaration->id == vysionc::AstIds::FIELD_DECL)
                init = static_cast<const nodes::FieldDecl*>(found.symbols.front()->declaration)->init.get();
            else if(found.symbols.front()->declaration->id == vysionc::AstIds::VAR_DECL)
                init = static_cast<const nodes::VarDecl*>(found.symbols.front()->declaration)->init.get();
            return init && Evaluate_Inline_Constant(init, scope, value, depth + 1);
        }
        if(expression->id == vysionc::AstIds::UNARY_EXPR)
        {
            const auto& unary = static_cast<const nodes::UnaryExpr&>(*expression);
            int64_t operand = 0;
            if(!Evaluate_Inline_Constant(unary.operand.get(), scope, operand, depth + 1)) return false;
            switch(unary.op)
            {
                case LexerIds::OP_LOGICAL_NOT: value = operand == 0; return true;
                case LexerIds::OP_SUB: value = -operand; return true;
                case LexerIds::OP_BITWISE_NOT: value = ~operand; return true;
                default: return false;
            }
        }
        if(expression->id != vysionc::AstIds::BINARY_EXPR) return false;
        const auto& binary = static_cast<const nodes::Binary&>(*expression);
        if(binary.operands.empty() || binary.ops.size() + 1 != binary.operands.size()) return false;
        std::vector<int64_t> values;
        std::vector<LexerIds> ops;
        auto precedence = [](LexerIds op) {
            switch(op) {
                case LexerIds::OP_LOGICAL_OR: return 1; case LexerIds::OP_LOGICAL_AND: return 2;
                case LexerIds::OP_BITWISE_OR: return 3; case LexerIds::OP_BITWISE_XOR: return 4;
                case LexerIds::OP_BITWISE_AND: return 5;
                case LexerIds::OP_EQUAL: case LexerIds::OP_NOT_EQUAL: return 6;
                case LexerIds::OP_LESS: case LexerIds::OP_LESS_EQUAL: case LexerIds::OP_GREATER: case LexerIds::OP_GREATER_EQUAL: return 7;
                case LexerIds::OP_SHIFT_LEFT: case LexerIds::OP_SHIFT_RIGHT: return 8;
                case LexerIds::OP_ADD: case LexerIds::OP_SUB: return 9;
                case LexerIds::OP_MUL: case LexerIds::OP_DIV: case LexerIds::OP_MOD: return 10;
                default: return 0;
            }
        };
        auto reduce = [&]() {
            if(values.size() < 2 || ops.empty()) return false;
            int64_t b = values.back(); values.pop_back(); int64_t a = values.back(); values.pop_back();
            int64_t r = 0; LexerIds op = ops.back(); ops.pop_back();
            switch(op) {
                case LexerIds::OP_ADD: r=a+b; break; case LexerIds::OP_SUB: r=a-b; break;
                case LexerIds::OP_MUL: r=a*b; break; case LexerIds::OP_DIV: if(!b)return false; r=a/b; break;
                case LexerIds::OP_MOD: if(!b)return false; r=a%b; break;
                case LexerIds::OP_BITWISE_AND: r=a&b; break; case LexerIds::OP_BITWISE_OR: r=a|b; break;
                case LexerIds::OP_BITWISE_XOR: r=a^b; break;
                case LexerIds::OP_SHIFT_LEFT: if(b<0||b>63)return false; r=a<<b; break;
                case LexerIds::OP_SHIFT_RIGHT: if(b<0||b>63)return false; r=a>>b; break;
                case LexerIds::OP_EQUAL: r=a==b; break; case LexerIds::OP_NOT_EQUAL: r=a!=b; break;
                case LexerIds::OP_LESS: r=a<b; break; case LexerIds::OP_LESS_EQUAL: r=a<=b; break;
                case LexerIds::OP_GREATER: r=a>b; break; case LexerIds::OP_GREATER_EQUAL: r=a>=b; break;
                case LexerIds::OP_LOGICAL_AND: r=(a!=0&&b!=0); break; case LexerIds::OP_LOGICAL_OR: r=(a!=0||b!=0); break;
                default: return false;
            }
            values.push_back(r); return true;
        };
        for(size_t i=0; i<binary.operands.size(); ++i) {
            int64_t v=0;
            if(!Evaluate_Inline_Constant(binary.operands[i].get(), scope, v, depth+1)) return false;
            values.push_back(v);
            if(i<binary.ops.size()) {
                LexerIds op=binary.ops[i]; if(!precedence(op)) return false;
                while(!ops.empty() && precedence(ops.back())>=precedence(op)) if(!reduce()) return false;
                ops.push_back(op);
            }
        }
        while(!ops.empty()) if(!reduce()) return false;
        if(values.size()!=1) return false;
        value=values.front(); return true;
    }

    namespace
    {
        std::string Type_Key(const nodes::Type& type)
        {
            std::string key = type.name ? Resolver::Join(type.name->Names)
                                        : std::to_string(static_cast<int>(type.base));
            key += std::string(static_cast<std::size_t>(type.pointers), '*');
            key += std::string(static_cast<std::size_t>(type.references), '&');
            key += std::string(static_cast<std::size_t>(type.arrays), '[');
            for(const auto& argument : type.args)
            {
                if(argument)
                {
                    key += "<" + Type_Key(*argument) + ">";
                }
            }
            return key;
        }

        // Signature of a parameter list. Shared by functions and constructors.
        std::string Signature_Of(const std::vector<std::unique_ptr<nodes::item>>& params)
        {
            std::string signature;
            for(const auto& parameter : params)
            {
                if(!parameter)
                {
                    continue;
                }
                signature += parameter->t ? Type_Key(*parameter->t) : std::string("?");
                if(parameter->is_varg)
                {
                    signature += "...";
                }
                signature += ",";
            }
            return signature;
        }

        // Coleta membros de uma classe e de suas bases. Um método da base
        // com a mesma assinatura de um método já encontrado na classe derivada
        // é ocultado (override) e não entra no resultado.
        void Collect_Members(const Symbol& cls, const std::string& name,
                             std::set<const Symbol*>& visited, std::vector<Symbol*>& out)
        {
            if(!visited.insert(&cls).second)
            {
                return;
            }

            if(cls.body)
            {
                for(Symbol* candidate : cls.body->Find_Local(name))
                {
                    bool shadowed = false;
                    if(candidate->Is_Function())
                    {
                        for(const Symbol* existing : out)
                        {
                            if(existing->Is_Function() && existing->signature == candidate->signature)
                            {
                                shadowed = true;
                            }
                        }
                    }
                    if(!shadowed)
                    {
                        out.push_back(candidate);
                    }
                }
            }

            for(const Symbol* base : cls.bases)
            {
                if(base)
                {
                    Collect_Members(*base, name, visited, out);
                }
            }
        }
    }

    Resolver::Resolver(Diagnostics& diagnostics) : __Diagnostics(diagnostics)
    {
        Reset();
    }

    void Resolver::Reset()
    {
        __By_Declaration.clear();
        __Classes.clear();
        __Interfaces.clear();
        __Typedefs.clear();
        __Formats.clear();
        __File_Scope = nullptr;
        __Stack.clear();
        __Scopes.clear();
        __Global = Create_Scope(ScopeKind::Global, nullptr);
        __Stack.push_back(__Global);

        // The built-in namespace system is always available, without import.
        Scope* system_body = Create_Scope(ScopeKind::Global, nullptr);
        builtins::Declare_System_Namespace(*__Global, *system_body);
    }

    Scope* Resolver::Global() const
    {
        return __Global;
    }

    Scope* Resolver::Current() const
    {
        return __Stack.back();
    }

    void Resolver::Enter(Scope* scope)
    {
        __Stack.push_back(scope);
    }

    void Resolver::Leave()
    {
        if(__Stack.size() > 1)
        {
            __Stack.pop_back();
        }
    }

    Scope* Resolver::Create_Scope(ScopeKind kind, Scope* parent)
    {
        __Scopes.push_back(std::make_unique<Scope>(kind, parent));
        return __Scopes.back().get();
    }

    Scope& Resolver::Top_Scope()
    {
        return __File_Scope ? *__File_Scope : *__Global;
    }

    // `namespace nome;` abre o namespace do arquivo: as declarações seguintes entram nele.
    // `namespace nome { ... }` declara um bloco; o conteúdo entra no namespace enquanto é declarado.
    void Resolver::Declare_Namespace(const nodes::NamespaceDecl& decl)
    {
        if(!decl.name || decl.name->Names.size() != 1)
        {
            return;   // validado pelo Validator (um único nome por namespace nesta versão)
        }

        auto symbol = std::make_unique<Symbol>();
        symbol->name = decl.name->Names[0];
        symbol->kind = vysionc::AstIds::NAMESPACE_DECL;
        symbol->declaration = &decl;
        symbol->access = LexerIds::PUBLIC;
        symbol->home = &Top_Scope();
        Symbol* ns = Declare(Top_Scope(), std::move(symbol), decl);
        if(!ns)
        {
            return;
        }

        Scope* body = Create_Scope(ScopeKind::Namespace, &Top_Scope());
        body->owner = ns;
        ns->body = body;

        if(decl.is_file_level)
        {
            __File_Scope = body;
            return;
        }

        Scope* saved = __File_Scope;
        __File_Scope = body;
        for(const auto& inner : decl.declarations)
        {
            if(inner)
            {
                Declare_Top_Level(*inner);
            }
        }
        __File_Scope = saved;
    }

    void Resolver::Declare_Top_Level(const nodes::node& node)
    {
        switch(node.id)
        {
            case vysionc::AstIds::TEMPLATE_DECL:
            {
                const auto& declaration = static_cast<const nodes::TemplateDecl&>(node);
                for(const auto& instance : declaration.instances)
                {
                    if(instance)
                    {
                        Declare_Top_Level(*instance);
                    }
                }
                break;
            }

            case vysionc::AstIds::VAR_DECL:
                Declare_Variable(static_cast<const nodes::VarDecl&>(node), Top_Scope());
                break;

            case vysionc::AstIds::VOLATILE_DECL:
            {
                const auto& wrapper = static_cast<const nodes::VolatileDecl&>(node);
                if(wrapper.var)
                {
                    Declare_Variable(*wrapper.var, Top_Scope());
                }
                break;
            }

            case vysionc::AstIds::CLASS_DECL:
            case vysionc::AstIds::STRUCT_DECL:
            case vysionc::AstIds::SEALED_DECL:
            case vysionc::AstIds::PARTIAL_DECL:
            {
                const nodes::ClassDecl* cls = As_Class(node);
                if(cls)
                {
                    Declare_Class(*cls, node, Top_Scope(), node.id == vysionc::AstIds::SEALED_DECL,
                                  nullptr, LexerIds::PUBLIC);
                }
                break;
            }

            case vysionc::AstIds::FUNC_DECL:
                Declare_Function(static_cast<const nodes::FuncDecl&>(node), Top_Scope(), nullptr, LexerIds::PUBLIC);
                break;

            case vysionc::AstIds::ENUM_DECL:
                Declare_Enum(static_cast<const nodes::EnumDecl&>(node), node, Top_Scope(), nullptr, LexerIds::PUBLIC);
                break;

            case vysionc::AstIds::UNION_DECL:
                Declare_Union(static_cast<const nodes::UnionDecl&>(node), node, Top_Scope(), LexerIds::PUBLIC);
                break;

            case vysionc::AstIds::INTERFACE_DECL:
                Declare_Interface(static_cast<const nodes::InterfaceDecl&>(node), node, Top_Scope(), LexerIds::PUBLIC);
                break;

            case vysionc::AstIds::TYPEDEF_DECL:
            {
                const auto& alias = static_cast<const nodes::TypedefDecl&>(node);
                if(alias.is_format)
                {
                    auto duplicate = std::find_if(__Formats.begin(), __Formats.end(), [&](const auto* existing) {
                        return existing && existing->alias == alias.alias;
                    });
                    if(duplicate != __Formats.end())
                        __Diagnostics.Report(Severity::Error, DiagnosticKind::DUPLICATE_DECLARATION, &alias,
                                             alias.alias, "O formato tipado '" + alias.alias + "' foi declarado mais de uma vez.");
                    else
                        __Formats.push_back(&alias);
                }
                else Declare_Typedef(alias, Top_Scope());
                break;
            }

            case vysionc::AstIds::UNIQUE_DECL:
            {
                const auto& wrapper = static_cast<const nodes::UniqueDecl&>(node);
                if(wrapper.typedef_decl)
                {
                    Declare_Typedef(*wrapper.typedef_decl, Top_Scope());
                }
                break;
            }

            case vysionc::AstIds::NAMESPACE_DECL:
                Declare_Namespace(static_cast<const nodes::NamespaceDecl&>(node));
                break;

            case vysionc::AstIds::ASYNC_DECL:
            {
                const auto& wrapper = static_cast<const nodes::AsyncDecl&>(node);
                if(wrapper.func)
                {
                    Declare_Function(*wrapper.func, Top_Scope(), nullptr, LexerIds::PUBLIC);
                }
                break;
            }

            default:
                break;
        }
    }

    Symbol* Resolver::Declare_Local(const std::string& name, vysionc::AstIds kind,
                                    const nodes::node& origin, const nodes::Type* type)
    {
        auto symbol = std::make_unique<Symbol>();
        symbol->name = name;
        symbol->kind = kind;
        symbol->declaration = &origin;
        symbol->type = type;
        symbol->home = Current();
        return Declare(*Current(), std::move(symbol), origin);
    }

    Lookup Resolver::Find(const std::string& name, const Scope* from) const
    {
        Lookup result;
        for(const Scope* scope = from; scope; scope = scope->parent)
        {
            std::vector<Symbol*> local = scope->Find_Local(name);
            if(!local.empty())
            {
                result.symbols = local;
                result.scope = scope;
                return result;
            }

            if(scope->kind == ScopeKind::Class && scope->owner)
            {
                std::set<const Symbol*> visited;
                std::vector<Symbol*> inherited;
                for(const Symbol* base : scope->owner->bases)
                {
                    if(base)
                    {
                        Collect_Members(*base, name, visited, inherited);
                    }
                }
                if(!inherited.empty())
                {
                    result.symbols = inherited;
                    result.scope = scope;
                    return result;
                }
            }
        }
        return result;
    }

    std::vector<Symbol*> Resolver::Find_Members(const Symbol& cls, const std::string& name) const
    {
        std::vector<Symbol*> members;
        std::set<const Symbol*> visited;
        Collect_Members(cls, name, visited, members);
        return members;
    }

    std::vector<Symbol*> Resolver::Resolve_Path(const std::vector<std::string>& names, const Scope* from) const
    {
        if(names.empty())
        {
            return {};
        }

        std::vector<Symbol*> current = Find(names[0], from).symbols;
        for(std::size_t i = 1; i < names.size(); ++i)
        {
            if(current.size() != 1 || !current[0]->body)
            {
                return {};
            }
            current = Find_Members(*current[0], names[i]);
        }
        return current;
    }

    Symbol* Resolver::Find_Type(const std::vector<std::string>& names, const Scope* from) const
    {
        for(Symbol* symbol : Resolve_Path(names, from))
        {
            if(symbol->Is_Type())
            {
                return symbol;
            }
        }
        return nullptr;
    }

    bool Resolver::Validate_Typedefs() const
    {
        std::set<const Symbol*> active;
        std::set<const Symbol*> complete;
        std::function<bool(const Symbol*)> visit_alias;
        std::function<bool(const nodes::Type&, const Scope*, const nodes::TypedefDecl&)> visit_type;

        visit_type = [&](const nodes::Type& type, const Scope* scope, const nodes::TypedefDecl& origin)
        {
            bool valid = true;
            if(type.name && !(type.name->Names.size() == 1 && type.name->Names[0] == "atomic"))
            {
                Symbol* referenced = Find_Type(type.name->Names, scope);
                if(!referenced)
                {
                    __Diagnostics.Report(Severity::Error, DiagnosticKind::UNDECLARED_IDENTIFIER, &origin,
                                         Join(type.name->Names),
                                         "O tipo '" + Join(type.name->Names) + "' usado pelo typedef não foi declarado.");
                    valid = false;
                }
                else if(referenced->kind == vysionc::AstIds::TYPEDEF_DECL)
                {
                    valid = visit_alias(referenced) && valid;
                }
            }

            for(const auto& argument : type.args)
            {
                if(argument)
                {
                    valid = visit_type(*argument, scope, origin) && valid;
                }
            }
            return valid;
        };

        visit_alias = [&](const Symbol* symbol)
        {
            if(complete.count(symbol) != 0)
            {
                return true;
            }
            const auto* alias = static_cast<const nodes::TypedefDecl*>(symbol->declaration);
            if(active.count(symbol) != 0)
            {
                __Diagnostics.Report(Severity::Error, DiagnosticKind::TYPE_MISMATCH, alias, alias->alias,
                                     "Ciclo de typedef detectado para '" + alias->alias + "'.");
                return false;
            }

            active.insert(symbol);
            const bool valid = alias->target && visit_type(*alias->target, symbol->home, *alias);
            active.erase(symbol);
            complete.insert(symbol);
            return valid;
        };

        bool valid = true;
        for(const Symbol* alias : __Typedefs)
        {
            valid = visit_alias(alias) && valid;
        }
        return valid;
    }

    const nodes::TypedefDecl* Resolver::Find_Format(const std::string& alias) const
    {
        for(const nodes::TypedefDecl* format : __Formats)
            if(format && format->alias == alias)
                return format;
        return nullptr;
    }

    Symbol* Resolver::Declare_Typedef(const nodes::TypedefDecl& decl, Scope& parent)
    {
        auto symbol = std::make_unique<Symbol>();
        symbol->name = decl.alias;
        symbol->kind = vysionc::AstIds::TYPEDEF_DECL;
        symbol->declaration = &decl;
        symbol->type = decl.target.get();
        symbol->home = &parent;
        Symbol* declared = Declare(parent, std::move(symbol), decl);
        if(declared)
        {
            __Typedefs.push_back(declared);
        }
        return declared;
    }

    Symbol* Resolver::Symbol_Of(const nodes::node* declaration) const
    {
        auto found = __By_Declaration.find(declaration);
        return found == __By_Declaration.end() ? nullptr : found->second;
    }

    const std::vector<Symbol*>& Resolver::Interfaces() const
    {
        return __Interfaces;
    }

    const std::vector<Symbol*>& Resolver::Classes() const
    {
        return __Classes;
    }

    const nodes::ClassDecl* Resolver::As_Class(const nodes::node& node)
    {
        switch(node.id)
        {
            case vysionc::AstIds::CLASS_DECL:
            case vysionc::AstIds::STRUCT_DECL:
                return static_cast<const nodes::ClassDecl*>(&node);
            case vysionc::AstIds::SEALED_DECL:
                return static_cast<const nodes::SealedDecl&>(node).cls.get();
            case vysionc::AstIds::PARTIAL_DECL:
                return static_cast<const nodes::PartialDecl&>(node).cls.get();
            default:
                return nullptr;
        }
    }

    std::string Resolver::Join(const std::vector<std::string>& names)
    {
        std::string joined;
        for(std::size_t i = 0; i < names.size(); ++i)
        {
            if(i > 0)
            {
                joined += "::";
            }
            joined += names[i];
        }
        return joined;
    }

    bool Resolver::Is_Constant_Declaration(const nodes::FuncDecl& function)
    {
        (void)function;
        return false;
    }

    Symbol* Resolver::Declare(Scope& scope, std::unique_ptr<Symbol> symbol, const nodes::node& origin)
    {
        std::string name = symbol->name;
        Symbol* declared = scope.Declare(std::move(symbol));
        if(!declared)
        {
            __Diagnostics.Report(Severity::Error, DiagnosticKind::DUPLICATE_DECLARATION, &origin, name,
                                 "'" + name + "' já foi declarado neste escopo.");
            return nullptr;
        }

        if(declared->declaration)
        {
            __By_Declaration[declared->declaration] = declared;
        }
        return declared;
    }

    Symbol* Resolver::Declare_Variable(const nodes::VarDecl& variable, Scope& scope)
    {
        auto symbol = std::make_unique<Symbol>();
        symbol->name = variable.name;
        symbol->kind = vysionc::AstIds::VAR_DECL;
        symbol->declaration = &variable;
        symbol->type = variable.type.get();
        symbol->home = &scope;
        return Declare(scope, std::move(symbol), variable);
    }

    Symbol* Resolver::Declare_Function(const nodes::FuncDecl& function, Scope& scope,
                                       const Symbol* owner, LexerIds access)
    {
        auto symbol = std::make_unique<Symbol>();
        symbol->name = function.name;
        symbol->kind = vysionc::AstIds::FUNC_DECL;
        symbol->declaration = &function;
        symbol->type = function.return_type.get();
        symbol->signature = Signature_Of(function.params);
        symbol->is_static = function.is_static || (owner != nullptr && owner->is_static_class);
        symbol->is_constant = Is_Constant_Declaration(function);
        symbol->owner = owner;
        symbol->access = access;
        symbol->home = &scope;
        return Declare(scope, std::move(symbol), function);
    }

    // An enum is a type whose scope holds its members, so Platform.WINDOWS resolves like a class member.
    Symbol* Resolver::Declare_Union(const nodes::UnionDecl& decl, const nodes::node& origin, Scope& parent,
                                    LexerIds access)
    {
        auto symbol = std::make_unique<Symbol>();
        symbol->name = decl.name;
        symbol->kind = vysionc::AstIds::UNION_DECL;
        symbol->declaration = &decl;
        symbol->access = access;
        symbol->home = &parent;
        return Declare(parent, std::move(symbol), origin);
    }

    Symbol* Resolver::Declare_Interface(const nodes::InterfaceDecl& decl, const nodes::node& origin, Scope& parent,
                                        LexerIds access)
    {
        auto symbol = std::make_unique<Symbol>();
        symbol->name = decl.name;
        symbol->kind = vysionc::AstIds::INTERFACE_DECL;
        symbol->declaration = &decl;
        symbol->access = access;
        symbol->home = &parent;
        Symbol* interface_symbol = Declare(parent, std::move(symbol), origin);
        if(!interface_symbol)
        {
            return nullptr;
        }

        // Assinaturas ficam no escopo da interface; o despacho depende do modelo de objetos (fora desta versão).
        Scope* body = Create_Scope(ScopeKind::Class, &parent);
        body->owner = interface_symbol;
        interface_symbol->body = body;
        __Interfaces.push_back(interface_symbol);

        if(decl.body && decl.body->id == vysionc::AstIds::INTERFACE_BODY)
        {
            const auto& members = static_cast<const nodes::InterfaceBody&>(*decl.body);
            for(const auto& signature : members.signatures)
            {
                if(signature)
                {
                    Declare_Function(*signature, *body, interface_symbol, LexerIds::PUBLIC);
                }
            }
        }
        return interface_symbol;
    }

    Symbol* Resolver::Declare_Enum(const nodes::EnumDecl& decl, const nodes::node& origin, Scope& parent,
                                   const Symbol* owner, LexerIds access)
    {
        auto symbol = std::make_unique<Symbol>();
        symbol->name = decl.name;
        symbol->kind = vysionc::AstIds::ENUM_DECL;
        symbol->declaration = &decl;
        symbol->owner = owner;
        symbol->access = access;
        symbol->home = &parent;
        Symbol* enum_symbol = Declare(parent, std::move(symbol), origin);
        if(!enum_symbol)
        {
            return nullptr;
        }

        Scope* body = Create_Scope(ScopeKind::Class, &parent);
        body->owner = enum_symbol;
        enum_symbol->body = body;

        for(std::size_t i = 0; i < decl.names.size(); ++i)
        {
            auto member = std::make_unique<Symbol>();
            member->name = decl.names[i];
            member->kind = vysionc::AstIds::ENUM_MEMBER;
            member->declaration = &decl;
            member->owner = enum_symbol;
            member->access = LexerIds::PUBLIC;
            member->enum_index = static_cast<int>(i);
            member->home = body;

            // Members are added straight to the scope: Declare() would map the enum declaration to a member.
            if(!body->Declare(std::move(member)))
            {
                __Diagnostics.Report(Severity::Error, DiagnosticKind::DUPLICATE_DECLARATION, &decl,
                                     decl.names[i], "O membro '" + decl.names[i] + "' já existe em '" +
                                     decl.name + "'.");
            }
        }
        return enum_symbol;
    }

    Symbol* Resolver::Declare_Class(const nodes::ClassDecl& cls, const nodes::node& origin, Scope& parent,
                                    bool sealed, const Symbol* owner, LexerIds access)
    {
        auto symbol = std::make_unique<Symbol>();
        symbol->name = cls.name;
        symbol->kind = cls.is_struct ? vysionc::AstIds::STRUCT_DECL : vysionc::AstIds::CLASS_DECL;
        symbol->declaration = &cls;
        symbol->is_sealed = sealed || cls.is_sealed;
        symbol->is_public = cls.is_public;
        symbol->is_static_class = cls.is_static_class;
        symbol->owner = owner;
        symbol->access = access;
        symbol->home = &parent;

        Symbol* class_symbol = Declare(parent, std::move(symbol), origin);
        if(!class_symbol)
        {
            return nullptr;
        }

        Scope* body = Create_Scope(ScopeKind::Class, &parent);
        body->owner = class_symbol;
        class_symbol->body = body;
        __Classes.push_back(class_symbol);

        if(!cls.body)
        {
            return class_symbol;
        }

        auto& class_members = cls.body->members;
        for(std::size_t member_index = 0; member_index < class_members.size(); ++member_index)
        {
            const auto& member = class_members[member_index];
            if(member && member->id == vysionc::AstIds::IF_INLINE_DECL)
            {
                auto& inline_decl = static_cast<nodes::IfInlineDecl&>(*member);
                int64_t condition = 0;
                if(!Evaluate_Inline_Constant(inline_decl.cond.get(), *body, condition))
                {
                    __Diagnostics.Report(Severity::Error, DiagnosticKind::NOT_CONSTANT_EXPRESSION,
                                         &inline_decl, "if inline",
                                         "A condição de 'if inline' deve ser uma expressão constante suportada.");
                    class_members.erase(class_members.begin() + member_index);
                    --member_index;
                    continue;
                }
                inline_decl.selected = condition != 0;
                inline_decl.resolved = true;
                if(!inline_decl.selected)
                {
                    class_members.erase(class_members.begin() + member_index);
                    --member_index;
                    continue;
                }
                auto selected_members = std::move(inline_decl.members);
                auto at = class_members.begin() + member_index;
                at = class_members.erase(at);
                class_members.insert(at, std::make_move_iterator(selected_members.begin()),
                                     std::make_move_iterator(selected_members.end()));
                --member_index;
                continue;
            }
            if(!member || member->id != vysionc::AstIds::CLASS_MEMBER)
            {
                continue;
            }

            const auto& class_member = static_cast<const nodes::ClassMember&>(*member);
            if(!class_member.member)
            {
                continue;
            }

            const nodes::node& inner = *class_member.member;
            switch(inner.id)
            {
                case vysionc::AstIds::FUNC_DECL:
                    Declare_Function(static_cast<const nodes::FuncDecl&>(inner), *body,
                                     class_symbol, class_member.access);
                    break;

                case vysionc::AstIds::ENUM_DECL:
                    Declare_Enum(static_cast<const nodes::EnumDecl&>(inner), inner, *body,
                                 class_symbol, class_member.access);
                    break;

                case vysionc::AstIds::CONSTRUCTOR_DECL:
                {
                    // Constructors live in the class scope under an internal name that no identifier can use,
                    // so they never collide with members. Overloads are told apart by signature.
                    const auto& constructor = static_cast<const nodes::ConstructorDecl&>(inner);
                    auto symbol = std::make_unique<Symbol>();
                    symbol->name = "<constructor>";
                    symbol->kind = vysionc::AstIds::CONSTRUCTOR_DECL;
                    symbol->declaration = &constructor;
                    symbol->signature = Signature_Of(constructor.params);
                    symbol->owner = class_symbol;
                    symbol->access = class_member.access;
                    symbol->home = body;
                    if(!body->Declare(std::move(symbol)))
                    {
                        // The internal name must not leak into the message: report it as a constructor.
                        __Diagnostics.Report(Severity::Error, DiagnosticKind::DUPLICATE_DECLARATION, &constructor,
                                             cls.name,
                                             "A classe '" + cls.name + "' já declara um construtor com esta assinatura.");
                    }
                    break;
                }

                case vysionc::AstIds::FIELD_DECL:
                case vysionc::AstIds::PROPERTY_DECL:
                {
                    std::string name;
                    const nodes::Type* type = nullptr;
                    if(inner.id == vysionc::AstIds::FIELD_DECL)
                    {
                        const auto& field = static_cast<const nodes::FieldDecl&>(inner);
                        name = field.name;
                        type = field.type.get();
                    }
                    else
                    {
                        const auto& property = static_cast<const nodes::PropertyDecl&>(inner);
                        name = property.name;
                        type = property.type.get();
                    }

                    auto member_symbol = std::make_unique<Symbol>();
                    member_symbol->name = name;
                    member_symbol->kind = inner.id;
                    member_symbol->declaration = &inner;
                    member_symbol->type = type;
                    member_symbol->owner = class_symbol;
                    member_symbol->access = class_member.access;
                    member_symbol->is_static = class_symbol->is_static_class ||
                                               ((inner.id == vysionc::AstIds::FIELD_DECL ||
                                                 inner.id == vysionc::AstIds::PROPERTY_DECL) &&
                                                static_cast<const nodes::FieldDecl&>(inner).is_static);
                    member_symbol->home = body;
                    Declare(*body, std::move(member_symbol), inner);
                    break;
                }

                case vysionc::AstIds::CLASS_DECL:
                {
                    // A nested class with instances: declared in the outer class scope like a static one.
                    const auto& nested = static_cast<const nodes::ClassDecl&>(inner);
                    Declare_Class(nested, inner, *body, false, class_symbol, class_member.access);
                    break;
                }

                case vysionc::AstIds::STATIC_CLASS_DECL:
                {
                    const auto& nested = static_cast<const nodes::StaticClassDecl&>(inner);
                    if(nested.cls)
                    {
                        Declare_Class(*nested.cls, inner, *body, false, class_symbol, class_member.access);
                    }
                    break;
                }

                default:
                    break;
            }
        }

        return class_symbol;
    }
}
