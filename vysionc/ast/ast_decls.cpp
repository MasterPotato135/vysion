/*
    // Declarations
    VAR_DECL,
    VAR_MOD,
    FUNC_DECL,
    CLASS_DECL,
    STRUCT_DECL,
    INTERFACE_DECL,
    ENUM_DECL,
    UNION_DECL,
    NAMESPACE_DECL,
    TYPEDEF_DECL,
    TEMPLATE_DECL,
    IMPORT_DECL,
    REQUIRE_DECL,
    MODULE_DECL,
*/

#include <ast/ast_funcs.hpp>
#include <parser/parserTypes.hpp>

namespace vysionc
{
    std::unique_ptr<nodes::node> Ast_func::Transform_Node()
    {
        using Rule = std::unique_ptr<nodes::node> (Ast_func::*)();
        static const Rule rules[] = {
            &Ast_func::Transform_NamespaceDecl,
            &Ast_func::Transform_ImportDecl,
            &Ast_func::Transform_RequireDecl,
            &Ast_func::Transform_ModuleDecl,
            &Ast_func::Transform_TemplateDecl,
            &Ast_func::Transform_TypedefDecl,
            &Ast_func::Transform_UniqueDecl,
            &Ast_func::Transform_PartialDecl,
            &Ast_func::Transform_SealedDecl,
            &Ast_func::Transform_ClassDecl,
            &Ast_func::Transform_StructDecl,
            &Ast_func::Transform_InterfaceDecl,
            &Ast_func::Transform_EnumDecl,
            &Ast_func::Transform_UnionDecl,
            &Ast_func::Transform_AsyncDecl,
            &Ast_func::Transform_VolatileDecl,
            &Ast_func::Transform_FuncDecl,
            &Ast_func::Transform_Vardecl
        };

        int start = __Cursor;
        for(auto rule : rules)
        {
            __Cursor = start;
            auto node = (this->*rule)();
            if(node)
            {
                return node;
            }
        }

        __Cursor = start;
        return nullptr;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_Vardecl()
    {
        int start = __Cursor;
        auto var = std::make_unique<nodes::VarDecl>();
        var->id = vysionc::AstIds::VAR_DECL;
        if(Match_Token(LexerIds::YIELD))
        {
            var->is_yield = true;
        }
        if(Match_Token(LexerIds::VOLATILE))
        {
            var->is_volatile = true;
        }
        var->type = Node_Cast<nodes::Type>(Transform_Type());
        if(!var->type || !Check_Token(LexerIds::UNKNOWN))
        {
            __Cursor = start;
            return nullptr;
        }
        var->name = Current_Token().lex;
        Advance_Token();

        if(Match_Token(LexerIds::LEFT_PAREN))
        {
            while(!Check_Token(LexerIds::RIGHT_PAREN))
            {
                auto value = Transform_Expression();
                if(!value)
                {
                    __Cursor = start;
                    return nullptr;
                }
                var->type->value_args.push_back(Node_Cast<nodes::Expr>(std::move(value)));
                if(!Match_Token(LexerIds::COMMA)) break;
            }
            if(!Match_Token(LexerIds::RIGHT_PAREN))
            {
                __Cursor = start;
                return nullptr;
            }
        }

        if(Match_Token(LexerIds::OP_ASSIGN))
        {
            var->init = Node_Cast<nodes::Expr>(Transform_Expression());
            if(!var->init)
            {
                __Cursor = start;
                return nullptr;
            }
        }

        if(!Match_Token(LexerIds::SEMICOLON))
        {
            __Cursor = start;
            return nullptr;
        }
        return var;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_VarMod()
    {
        int start = __Cursor;
        auto mod = std::make_unique<nodes::VarMod>();
        mod->id = vysionc::AstIds::VAR_MOD;
        mod->value = Node_Cast<nodes::Expr>(Transform_Expression());
        if(!mod->value || !Match_Token(LexerIds::SEMICOLON))
        {
            __Cursor = start;
            return nullptr;
        }
        return mod;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_FuncDecl()
    {
        int start = __Cursor;
        auto func = std::make_unique<nodes::FuncDecl>();
        func->id = vysionc::AstIds::FUNC_DECL;

        auto mods = Node_Cast<nodes::FunctionModifiers>(Transform_FunctionModifiers());
        if(mods)
        {
            func->is_static = mods->is_static;
            func->is_inline = mods->is_inline;
            func->is_virtual = mods->is_virtual;
            func->is_override = mods->is_override;
            func->is_final = mods->is_final;
            func->is_async = mods->is_async;
            func->is_sync = mods->is_sync;
            func->is_yield = mods->is_yield;
        }

        func->return_type = Node_Cast<nodes::Type>(Transform_Type());
        if(!func->return_type || (!Check_Token(LexerIds::UNKNOWN) && !Check_Token(LexerIds::MAIN)))
        {
            __Cursor = start;
            return nullptr;
        }
        func->name = Current_Token().lex;
        Advance_Token();

        auto args = Node_Cast<nodes::FunctionArgs>(Transform_FunctionArgs());
        if(!args)
        {
            __Cursor = start;
            return nullptr;
        }
        func->params = std::move(args->params);

        auto body = Node_Cast<nodes::FunctionBody>(Transform_FunctionBody());
        if(!body)
        {
            __Cursor = start;
            return nullptr;
        }
        func->body = std::move(body->body);
        return func;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_ClassDecl()
    {
        int start = __Cursor;

        // [ACCESS] class Name ...: the modifier before the class decides whether it can be the Entry Point.
        bool is_public = false;
        if(Check_Token(LexerIds::PUBLIC) || Check_Token(LexerIds::PRIVATE) || Check_Token(LexerIds::PROTECTED))
        {
            is_public = Check_Token(LexerIds::PUBLIC);
            Advance_Token();
        }

        std::unique_ptr<nodes::ClassDecl> cls;
        if(Check_Token(LexerIds::STRUCT))
        {
            auto strct = std::make_unique<nodes::StructDecl>();
            strct->id = vysionc::AstIds::STRUCT_DECL;
            strct->is_struct = true;
            cls = std::move(strct);
        }
        else
        {
            cls = std::make_unique<nodes::ClassDecl>();
            cls->id = vysionc::AstIds::CLASS_DECL;
        }

        cls->is_public = is_public;
        auto mods = Node_Cast<nodes::ClassModifiers>(Transform_ClassModifiers());
        if(mods)
        {
            cls->is_sealed = mods->is_sealed;
            cls->is_partial = mods->is_partial;
            cls->is_unique = mods->is_unique;
        }

        if(!Check_Token(LexerIds::CLASS) && !Check_Token(LexerIds::STRUCT))
        {
            __Cursor = start;
            return nullptr;
        }
        Advance_Token();

        // 'main' is a keyword, but it must still parse as a class name so the public-class-named-main rule can report it.
        if(!Check_Token(LexerIds::UNKNOWN) && !Check_Token(LexerIds::MAIN))
        {
            __Cursor = start;
            return nullptr;
        }
        cls->name = Current_Token().lex;
        Advance_Token();

        if(Match_Token(LexerIds::COLON))
        {
            do
            {
                auto base = Read_Namespace_Access();
                if(!base)
                {
                    __Cursor = start;
                    return nullptr;
                }
                cls->bases.push_back(std::move(base));
            } while(Match_Token(LexerIds::COMMA));
        }

        cls->body = Node_Cast<nodes::ClassBody>(Transform_ClassBody());
        if(!cls->body)
        {
            __Cursor = start;
            return nullptr;
        }
        Match_Token(LexerIds::SEMICOLON);
        return cls;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_StructDecl()
    {
        if(!Check_Token(LexerIds::STRUCT))
        {
            return nullptr;
        }
        return Transform_ClassDecl();
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_InterfaceDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::INTERFACE))
        {
            return nullptr;
        }

        auto decl = std::make_unique<nodes::InterfaceDecl>();
        decl->id = vysionc::AstIds::INTERFACE_DECL;
        if(!Check_Token(LexerIds::UNKNOWN))
        {
            __Cursor = start;
            return nullptr;
        }
        decl->name = Current_Token().lex;
        Advance_Token();

        if(Match_Token(LexerIds::COLON))
        {
            do
            {
                auto base = Read_Namespace_Access();
                if(!base)
                {
                    __Cursor = start;
                    return nullptr;
                }
                decl->bases.push_back(std::move(base));
            } while(Match_Token(LexerIds::COMMA));
        }

        decl->body = Transform_InterfaceBody();
        if(!decl->body)
        {
            __Cursor = start;
            return nullptr;
        }
        Match_Token(LexerIds::SEMICOLON);
        return decl;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_EnumDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::ENUM) || !Check_Token(LexerIds::UNKNOWN))
        {
            __Cursor = start;
            return nullptr;
        }

        auto decl = std::make_unique<nodes::EnumDecl>();
        decl->id = vysionc::AstIds::ENUM_DECL;
        decl->name = Current_Token().lex;
        Advance_Token();

        if(Match_Token(LexerIds::COLON))
        {
            decl->base_type = Node_Cast<nodes::Type>(Transform_Type());
            if(!decl->base_type)
            {
                __Cursor = start;
                return nullptr;
            }
        }

        if(!Match_Token(LexerIds::LEFT_BRACE))
        {
            __Cursor = start;
            return nullptr;
        }

        while(Has_Token() && !Check_Token(LexerIds::RIGHT_BRACE))
        {
            if(!Check_Token(LexerIds::UNKNOWN))
            {
                __Cursor = start;
                return nullptr;
            }
            decl->names.push_back(Current_Token().lex);
            Advance_Token();

            if(Match_Token(LexerIds::OP_ASSIGN))
            {
                decl->values.push_back(Node_Cast<nodes::Expr>(Transform_Expression()));
                if(!decl->values.back())
                {
                    __Cursor = start;
                    return nullptr;
                }
            }
            else
            {
                decl->values.push_back(nullptr);
            }

            if(!Match_Token(LexerIds::COMMA))
            {
                break;
            }
        }

        if(!Match_Token(LexerIds::RIGHT_BRACE))
        {
            __Cursor = start;
            return nullptr;
        }
        Match_Token(LexerIds::SEMICOLON);
        return decl;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_UnionDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::UNION) || !Check_Token(LexerIds::UNKNOWN))
        {
            __Cursor = start;
            return nullptr;
        }

        auto decl = std::make_unique<nodes::UnionDecl>();
        decl->id = vysionc::AstIds::UNION_DECL;
        decl->name = Current_Token().lex;
        Advance_Token();

        if(!Match_Token(LexerIds::LEFT_BRACE))
        {
            __Cursor = start;
            return nullptr;
        }

        while(Has_Token() && !Check_Token(LexerIds::RIGHT_BRACE))
        {
            auto type = Node_Cast<nodes::Type>(Transform_Type());
            if(!type)
            {
                __Cursor = start;
                return nullptr;
            }
            decl->types.push_back(std::move(type));

            if(!Match_Token(LexerIds::COMMA))
            {
                break;
            }
        }

        if(!Match_Token(LexerIds::RIGHT_BRACE))
        {
            __Cursor = start;
            return nullptr;
        }
        Match_Token(LexerIds::SEMICOLON);
        return decl;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_NamespaceDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::NAMESPACE))
        {
            return nullptr;
        }

        auto decl = std::make_unique<nodes::NamespaceDecl>();
        decl->id = vysionc::AstIds::NAMESPACE_DECL;
        decl->name = Read_Namespace_Access();
        if(!decl->name)
        {
            __Cursor = start;
            return nullptr;
        }

        if(Match_Token(LexerIds::SEMICOLON))
        {
            decl->is_file_level = true;
            return decl;
        }

        if(!Match_Token(LexerIds::LEFT_BRACE))
        {
            __Cursor = start;
            return nullptr;
        }

        while(Has_Token() && !Check_Token(LexerIds::RIGHT_BRACE))
        {
            auto declaration = Transform_Node();
            if(!declaration)
            {
                __Cursor = start;
                return nullptr;
            }
            decl->declarations.push_back(std::move(declaration));
        }

        if(!Match_Token(LexerIds::RIGHT_BRACE))
        {
            __Cursor = start;
            return nullptr;
        }
        return decl;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_TypedefDecl()
    {
        int start = __Cursor;
        auto decl = std::make_unique<nodes::TypedefDecl>();
        decl->id = vysionc::AstIds::TYPEDEF_DECL;
        if(Match_Token(LexerIds::UNIQUE))
        {
            decl->is_unique = true;
        }

        if(!Match_Token(LexerIds::TYPEDEF) || !Check_Token(LexerIds::UNKNOWN))
        {
            __Cursor = start;
            return nullptr;
        }
        decl->alias = Current_Token().lex;
        Advance_Token();

        if(Match_Token(LexerIds::COMMA))
        {
            if(!Match_Token(LexerIds::FORMAT) || !Match_Token(LexerIds::OP_ASSIGN) ||
               !Check_Token(LexerIds::UNKNOWN) || Current_Token().lex != "fr")
            {
                __Cursor = start;
                return nullptr;
            }
            decl->is_format = true;
            Advance_Token();
            if(!Match_Token(LexerIds::OP_ELLIPSIS) || !Match_Token(LexerIds::LEFT_BRACE))
            {
                __Cursor = start;
                return nullptr;
            }
            while(Has_Token() && !Check_Token(LexerIds::RIGHT_BRACE))
            {
                if(!Check_Token(LexerIds::STRING_LITERAL))
                {
                    __Cursor = start;
                    return nullptr;
                }
                nodes::TypedefDecl::Rule rule;
                rule.specifier = Current_Token().lex;
                Advance_Token();
                if(!Match_Token(LexerIds::OP_ARROW))
                {
                    __Cursor = start;
                    return nullptr;
                }
                rule.type = Node_Cast<nodes::Type>(Transform_Type());
                if(!rule.type)
                {
                    __Cursor = start;
                    return nullptr;
                }
                decl->format_rules.push_back(std::move(rule));
                if(!Match_Token(LexerIds::SEMICOLON))
                {
                    __Cursor = start;
                    return nullptr;
                }
            }
            if(decl->format_rules.empty() || !Match_Token(LexerIds::RIGHT_BRACE) ||
               !Match_Token(LexerIds::SEMICOLON))
            {
                __Cursor = start;
                return nullptr;
            }
            return decl;
        }

        if(!Match_Token(LexerIds::OP_ASSIGN))
        {
            __Cursor = start;
            return nullptr;
        }

        decl->target = Node_Cast<nodes::Type>(Transform_Type());
        if(!decl->target || !Match_Token(LexerIds::SEMICOLON))
        {
            __Cursor = start;
            return nullptr;
        }
        return decl;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_TemplateDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::TEMPLATE) || !Match_Token(LexerIds::OP_LESS))
        {
            __Cursor = start;
            return nullptr;
        }

        auto decl = std::make_unique<nodes::TemplateDecl>();
        decl->id = vysionc::AstIds::TEMPLATE_DECL;
        while(true)
        {
            std::unique_ptr<nodes::item> param;
            if(Check_Token(LexerIds::UNKNOWN) &&
               (ParserStatement::Is(__tokens, __Cursor + 1, LexerIds::COMMA) ||
                ParserStatement::Is(__tokens, __Cursor + 1, LexerIds::OP_GREATER) ||
                ParserStatement::Is(__tokens, __Cursor + 1, LexerIds::OP_ASSIGN)))
            {
                param = std::make_unique<nodes::item>();
                param->id = vysionc::AstIds::PARAMETER;
                param->name = Current_Token().lex;
                param->is_template_type_parameter = true;
                Advance_Token();
                if(Match_Token(LexerIds::OP_ASSIGN))
                {
                    param->default_type = Node_Cast<nodes::Type>(Transform_Type());
                    if(!param->default_type)
                    {
                        __Cursor = start;
                        return nullptr;
                    }
                }
            }
            else
            {
                param = Node_Cast<nodes::item>(Transform_Parameter());
                if(param)
                {
                    param->is_template_value_parameter = true;
                    if(Match_Token(LexerIds::OP_ASSIGN))
                    {
                        param->default_value = Node_Cast<nodes::Expr>(Transform_Expression());
                        if(!param->default_value)
                        {
                            __Cursor = start;
                            return nullptr;
                        }
                    }
                }
            }
            if(!param)
            {
                __Cursor = start;
                return nullptr;
            }
            decl->params.push_back(std::move(param));

            if(!Match_Token(LexerIds::COMMA))
            {
                break;
            }
        }

        if(!Match_Token(LexerIds::OP_GREATER))
        {
            __Cursor = start;
            return nullptr;
        }

        decl->decl = Transform_Node();
        if(!decl->decl)
        {
            __Cursor = start;
            return nullptr;
        }
        return decl;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_ImportDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::IMPORT))
        {
            return nullptr;
        }

        auto decl = std::make_unique<nodes::ImportDecl>();
        decl->id = vysionc::AstIds::IMPORT_DECL;
        decl->path = Read_Namespace_Access();
        if(!decl->path || !Match_Token(LexerIds::SEMICOLON))
        {
            __Cursor = start;
            return nullptr;
        }
        return decl;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_RequireDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::REQUIRE))
        {
            return nullptr;
        }

        auto decl = std::make_unique<nodes::RequireDecl>();
        decl->id = vysionc::AstIds::REQUIRE_DECL;
        decl->path = Node_Cast<nodes::Expr>(Transform_Expression());
        if(!decl->path || !Match_Token(LexerIds::SEMICOLON))
        {
            __Cursor = start;
            return nullptr;
        }
        return decl;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_ModuleDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::MODULE))
        {
            return nullptr;
        }

        auto decl = std::make_unique<nodes::ModuleDecl>();
        decl->id = vysionc::AstIds::MODULE_DECL;
        decl->name = Read_Namespace_Access();
        if(!decl->name)
        {
            __Cursor = start;
            return nullptr;
        }

        if(Match_Token(LexerIds::OP_MUL))
        {
            decl->exports_all = true;
        }

        if(!Match_Token(LexerIds::SEMICOLON))
        {
            __Cursor = start;
            return nullptr;
        }
        return decl;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_AccessModifier()
    {
        if(!Check_Token(LexerIds::PUBLIC) && !Check_Token(LexerIds::PRIVATE) && !Check_Token(LexerIds::PROTECTED))
        {
            return nullptr;
        }

        auto mod = std::make_unique<nodes::AccessModifier>();
        mod->id = vysionc::AstIds::ACCESS_MODIFIER;
        mod->access = Current_Token().id;
        Advance_Token();
        return mod;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_TypeModifiers()
    {
        auto mods = std::make_unique<nodes::TypeModifiers>();
        mods->id = vysionc::AstIds::TYPE_MODIFIERS;
        bool found = false;
        while(true)
        {
            LexerIds id = Current_Token().id;
            if(id == LexerIds::CONST)
            {
                mods->is_const = true;
            }
            else if(id == LexerIds::VOLATILE)
            {
                mods->is_volatile = true;
            }
            else if(id == LexerIds::MUT)
            {
                mods->is_mut = true;
            }
            else
            {
                break;
            }
            Advance_Token();
            found = true;
        }
        return found ? std::unique_ptr<nodes::node>(std::move(mods)) : nullptr;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_FunctionModifiers()
    {
        auto mods = std::make_unique<nodes::FunctionModifiers>();
        mods->id = vysionc::AstIds::FUNCTION_MODIFIERS;
        bool found = false;
        while(true)
        {
            LexerIds id = Current_Token().id;
            if(id == LexerIds::STATIC)
            {
                mods->is_static = true;
            }
            else if(id == LexerIds::INLINE)
            {
                mods->is_inline = true;
            }
            else if(id == LexerIds::VIRTUAL)
            {
                mods->is_virtual = true;
            }
            else if(id == LexerIds::OVERRIDE)
            {
                mods->is_override = true;
            }
            else if(id == LexerIds::FINAL)
            {
                mods->is_final = true;
            }
            else if(id == LexerIds::ASYNC)
            {
                mods->is_async = true;
            }
            else if(id == LexerIds::SYNC)
            {
                mods->is_sync = true;
            }
            else if(id == LexerIds::YIELD)
            {
                mods->is_yield = true;
            }
            else
            {
                break;
            }
            Advance_Token();
            found = true;
        }
        return found ? std::unique_ptr<nodes::node>(std::move(mods)) : nullptr;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_VariableModifiers()
    {
        auto mods = std::make_unique<nodes::VariableModifiers>();
        mods->id = vysionc::AstIds::VARIABLE_MODIFIERS;
        bool found = false;
        while(true)
        {
            LexerIds id = Current_Token().id;
            if(id == LexerIds::STATIC)
            {
                mods->is_static = true;
            }
            else if(id == LexerIds::VOLATILE)
            {
                mods->is_volatile = true;
            }
            else if(id == LexerIds::CONST)
            {
                mods->is_const = true;
            }
            else
            {
                break;
            }
            Advance_Token();
            found = true;
        }
        return found ? std::unique_ptr<nodes::node>(std::move(mods)) : nullptr;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_ClassModifiers()
    {
        auto mods = std::make_unique<nodes::ClassModifiers>();
        mods->id = vysionc::AstIds::CLASS_MODIFIERS;
        bool found = false;
        while(true)
        {
            LexerIds id = Current_Token().id;
            if(id == LexerIds::SEALED)
            {
                mods->is_sealed = true;
            }
            else if(id == LexerIds::PARTIAL)
            {
                mods->is_partial = true;
            }
            else if(id == LexerIds::UNIQUE)
            {
                mods->is_unique = true;
            }
            else
            {
                break;
            }
            Advance_Token();
            found = true;
        }
        return found ? std::unique_ptr<nodes::node>(std::move(mods)) : nullptr;
    }

    nodes::AccessModifier::AccessModifier() {}
    nodes::AccessModifier::~AccessModifier() {}
    nodes::TypeModifiers::TypeModifiers() {}
    nodes::TypeModifiers::~TypeModifiers() {}
    nodes::FunctionModifiers::FunctionModifiers() {}
    nodes::FunctionModifiers::~FunctionModifiers() {}
    nodes::VariableModifiers::VariableModifiers() {}
    nodes::VariableModifiers::~VariableModifiers() {}
    nodes::ClassModifiers::ClassModifiers() {}
    nodes::ClassModifiers::~ClassModifiers() {}
    nodes::VarDecl::VarDecl() {}
    nodes::VarDecl::~VarDecl() {}
    nodes::VarMod::VarMod() {}
    nodes::VarMod::~VarMod() {}
    nodes::FuncDecl::FuncDecl() {}
    nodes::FuncDecl::~FuncDecl() {}
    nodes::ClassDecl::ClassDecl() {}
    nodes::ClassDecl::~ClassDecl() {}
    nodes::StructDecl::StructDecl() {}
    nodes::StructDecl::~StructDecl() {}
    nodes::InterfaceDecl::InterfaceDecl() {}
    nodes::InterfaceDecl::~InterfaceDecl() {}
    nodes::EnumDecl::EnumDecl() {}
    nodes::EnumDecl::~EnumDecl() {}
    nodes::UnionDecl::UnionDecl() {}
    nodes::UnionDecl::~UnionDecl() {}
    nodes::NamespaceDecl::NamespaceDecl() {}
    nodes::NamespaceDecl::~NamespaceDecl() {}
    nodes::TypedefDecl::TypedefDecl() {}
    nodes::TypedefDecl::~TypedefDecl() {}
    nodes::TemplateDecl::TemplateDecl() {}
    nodes::TemplateDecl::~TemplateDecl() {}
    nodes::ImportDecl::ImportDecl() {}
    nodes::ImportDecl::~ImportDecl() {}
    nodes::RequireDecl::RequireDecl() {}
    nodes::RequireDecl::~RequireDecl() {}
    nodes::ModuleDecl::ModuleDecl() {}
    nodes::ModuleDecl::~ModuleDecl() {}
}
