#include <ast/ast_funcs.hpp>
#include <parser/parserTypes.hpp>

namespace vysionc
{
    std::unique_ptr<nodes::node> Ast_func::Transform_ClassBody()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::LEFT_BRACE))
        {
            return nullptr;
        }

        auto body = std::make_unique<nodes::ClassBody>();
        body->id = vysionc::AstIds::CLASS_BODY;
        while(Has_Token() && !Check_Token(LexerIds::RIGHT_BRACE))
        {
            auto member = Transform_ClassMember();
            if(!member)
            {
                __Cursor = start;
                return nullptr;
            }
            body->members.push_back(std::move(member));
        }

        if(!Match_Token(LexerIds::RIGHT_BRACE))
        {
            __Cursor = start;
            return nullptr;
        }
        return body;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_InterfaceBody()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::LEFT_BRACE))
        {
            return nullptr;
        }

        auto body = std::make_unique<nodes::InterfaceBody>();
        body->id = vysionc::AstIds::INTERFACE_BODY;
        while(Has_Token() && !Check_Token(LexerIds::RIGHT_BRACE))
        {
            auto signature = Node_Cast<nodes::FuncDecl>(Transform_FuncDecl());
            if(!signature)
            {
                __Cursor = start;
                return nullptr;
            }
            body->signatures.push_back(std::move(signature));
        }

        if(!Match_Token(LexerIds::RIGHT_BRACE))
        {
            __Cursor = start;
            return nullptr;
        }
        return body;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_ClassMember()
    {
        int start = __Cursor;
        if(Check_Token(LexerIds::IF_INLINE))
        {
            return Transform_IfInlineDecl();
        }
        auto member = std::make_unique<nodes::ClassMember>();
        member->id = vysionc::AstIds::CLASS_MEMBER;

        // 'static' written before the access modifier applies to the whole member.
        bool leading_static = false;
        if(Check_Token(LexerIds::STATIC) &&
           (ParserStatement::Is(__tokens, __Cursor + 1, LexerIds::PUBLIC) ||
            ParserStatement::Is(__tokens, __Cursor + 1, LexerIds::PRIVATE) ||
            ParserStatement::Is(__tokens, __Cursor + 1, LexerIds::PROTECTED)))
        {
            Advance_Token();
            leading_static = true;
        }

        auto access = Node_Cast<nodes::AccessModifier>(Transform_AccessModifier());
        if(access)
        {
            member->access = access->access;
            member->has_access = true;
        }
        bool leading_volatile = false;
        while(Match_Token(LexerIds::VOLATILE))
        {
            leading_volatile = true;
        }
        int body_start = __Cursor;

        using Rule = std::unique_ptr<nodes::node> (Ast_func::*)();
        static const Rule rules[] = {
            &Ast_func::Transform_ConstructorDecl,
            &Ast_func::Transform_DestructorDecl,
            &Ast_func::Transform_FriendDecl,
            &Ast_func::Transform_InheritanceDecl,
            &Ast_func::Transform_StaticClassDecl,
            &Ast_func::Transform_ClassDecl,
            &Ast_func::Transform_EnumDecl,
            &Ast_func::Transform_PropertyDecl,
            &Ast_func::Transform_FieldDecl,
            &Ast_func::Transform_FunctionOverload,
            &Ast_func::Transform_FuncDecl
        };

        for(auto rule : rules)
        {
            __Cursor = body_start;
            auto inner = (this->*rule)();
            if(inner)
            {
                if(leading_static && (inner->id == vysionc::AstIds::FIELD_DECL ||
                                      inner->id == vysionc::AstIds::PROPERTY_DECL))
                {
                    static_cast<nodes::FieldDecl&>(*inner).is_static = true;
                }
                if(leading_volatile && (inner->id == vysionc::AstIds::FIELD_DECL ||
                                        inner->id == vysionc::AstIds::PROPERTY_DECL))
                {
                    static_cast<nodes::FieldDecl&>(*inner).is_volatile = true;
                }
                else if(leading_static && inner->id == vysionc::AstIds::FUNC_DECL)
                {
                    static_cast<nodes::FuncDecl&>(*inner).is_static = true;
                }
                member->member = std::move(inner);
                return member;
            }
        }

        __Cursor = start;
        return nullptr;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_IfInlineDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::IF_INLINE) || !Match_Token(LexerIds::LEFT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }

        auto declaration = std::make_unique<nodes::IfInlineDecl>();
        declaration->id = vysionc::AstIds::IF_INLINE_DECL;
        declaration->cond = Node_Cast<nodes::Expr>(Transform_Expression());
        if(!declaration->cond || !Match_Token(LexerIds::RIGHT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }

        while(Has_Token() && !Check_Token(LexerIds::ENDINLINE))
        {
            auto member = Transform_ClassMember();
            if(!member)
            {
                __Cursor = start;
                return nullptr;
            }
            declaration->members.push_back(std::move(member));
        }
        if(!Match_Token(LexerIds::ENDINLINE))
        {
            __Cursor = start;
            return nullptr;
        }
        return declaration;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_ConstructorDecl()
    {
        int start = __Cursor;
        if(!Check_Token(LexerIds::UNKNOWN) || !ParserStatement::Is(__tokens, __Cursor + 1, LexerIds::LEFT_PAREN))
        {
            return nullptr;
        }
        Advance_Token();

        auto ctor = std::make_unique<nodes::ConstructorDecl>();
        ctor->id = vysionc::AstIds::CONSTRUCTOR_DECL;
        auto args = Node_Cast<nodes::FunctionArgs>(Transform_FunctionArgs());
        if(!args)
        {
            __Cursor = start;
            return nullptr;
        }
        ctor->params = std::move(args->params);

        if(Match_Token(LexerIds::OP_ASSIGN))
        {
            if(!Match_Token(LexerIds::DEFAULT) || !Match_Token(LexerIds::SEMICOLON))
            {
                __Cursor = start;
                return nullptr;
            }
            ctor->is_default = true;
            return ctor;
        }

        auto body = Node_Cast<nodes::FunctionBody>(Transform_FunctionBody());
        if(!body || !body->body)
        {
            __Cursor = start;
            return nullptr;
        }
        ctor->body = std::move(body->body);
        return ctor;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_DestructorDecl()
    {
        int start = __Cursor;
        auto dtor = std::make_unique<nodes::DestructorDecl>();
        dtor->id = vysionc::AstIds::DESTRUCTOR_DECL;

        while(true)
        {
            if(Match_Token(LexerIds::VIRTUAL))
            {
                dtor->is_virtual = true;
            }
            else if(Match_Token(LexerIds::OVERRIDE))
            {
                dtor->is_override = true;
            }
            else if(Match_Token(LexerIds::FINAL))
            {
                dtor->is_final = true;
            }
            else
            {
                break;
            }
        }

        if(!Match_Token(LexerIds::OP_BITWISE_NOT) || !Check_Token(LexerIds::UNKNOWN))
        {
            __Cursor = start;
            return nullptr;
        }
        Advance_Token();

        if(!Match_Token(LexerIds::LEFT_PAREN) || !Match_Token(LexerIds::RIGHT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }

        auto body = Node_Cast<nodes::FunctionBody>(Transform_FunctionBody());
        if(!body || !body->body)
        {
            __Cursor = start;
            return nullptr;
        }
        dtor->body = std::move(body->body);
        return dtor;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_PropertyDecl()
    {
        int start = __Cursor;
        auto prop = std::make_unique<nodes::PropertyDecl>();
        prop->id = vysionc::AstIds::PROPERTY_DECL;
        prop->type = Node_Cast<nodes::Type>(Transform_Type());
        if(!prop->type || !Check_Token(LexerIds::UNKNOWN))
        {
            __Cursor = start;
            return nullptr;
        }
        prop->name = Current_Token().lex;
        Advance_Token();

        if(!Check_Token(LexerIds::LEFT_BRACE))
        {
            __Cursor = start;
            return nullptr;
        }

        int depth = 0;
        bool explicit_accessors = false;
        bool has_getter = false;
        bool has_setter = false;
        do
        {
            if(Check_Token(LexerIds::LEFT_BRACE))
            {
                if(depth > 0)
                {
                    prop->has_custom_accessors = true;
                }
                depth++;
            }
            else if(Check_Token(LexerIds::RIGHT_BRACE))
            {
                depth--;
            }
            else if(depth == 1 && Check_Token(LexerIds::UNKNOWN) &&
                    (Current_Token().lex == "get" || Current_Token().lex == "set"))
            {
                explicit_accessors = true;
                has_getter = has_getter || Current_Token().lex == "get";
                has_setter = has_setter || Current_Token().lex == "set";
            }
            else if(depth == 1 && !Check_Token(LexerIds::SEMICOLON))
            {
                prop->has_custom_accessors = true;
            }
            if(!Has_Token())
            {
                __Cursor = start;
                return nullptr;
            }
            Advance_Token();
        } while(depth > 0);
        if(explicit_accessors)
        {
            prop->has_getter = has_getter;
            prop->has_setter = has_setter;
        }
        return prop;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_FieldDecl()
    {
        int start = __Cursor;
        auto field = std::make_unique<nodes::FieldDecl>();
        field->id = vysionc::AstIds::FIELD_DECL;
        field->is_static = Match_Token(LexerIds::STATIC);
        field->type = Node_Cast<nodes::Type>(Transform_Type());
        if(!field->type || !Check_Token(LexerIds::UNKNOWN))
        {
            __Cursor = start;
            return nullptr;
        }
        field->name = Current_Token().lex;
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
                field->type->value_args.push_back(Node_Cast<nodes::Expr>(std::move(value)));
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
            field->init = Node_Cast<nodes::Expr>(Transform_Expression());
            if(!field->init)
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
        return field;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_StaticClassDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::STATIC))
        {
            return nullptr;
        }

        auto decl = std::make_unique<nodes::StaticClassDecl>();
        decl->id = vysionc::AstIds::STATIC_CLASS_DECL;
        decl->cls = Node_Cast<nodes::ClassDecl>(Transform_ClassDecl());
        if(decl->cls)
        {
            decl->cls->is_static_class = true;
        }
        if(!decl->cls)
        {
            __Cursor = start;
            return nullptr;
        }
        return decl;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_FriendDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::FRIEND))
        {
            return nullptr;
        }

        auto decl = std::make_unique<nodes::FriendDecl>();
        decl->id = vysionc::AstIds::FRIEND_DECL;
        if(Match_Token(LexerIds::CLASS))
        {
            decl->is_class = true;
            decl->name = Read_Namespace_Access();
            if(!decl->name || !Match_Token(LexerIds::SEMICOLON))
            {
                __Cursor = start;
                return nullptr;
            }
            return decl;
        }

        decl->return_type = Node_Cast<nodes::Type>(Transform_Type());
        if(!decl->return_type || !Match_Token(LexerIds::LEFT_PAREN) || !Match_Token(LexerIds::OP_MUL))
        {
            __Cursor = start;
            return nullptr;
        }

        if(!Check_Token(LexerIds::UNKNOWN))
        {
            __Cursor = start;
            return nullptr;
        }
        decl->name = Read_Namespace_Access();
        if(!decl->name || !Match_Token(LexerIds::RIGHT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }

        auto args = Node_Cast<nodes::FunctionArgs>(Transform_FunctionArgs());
        if(!args || !Match_Token(LexerIds::SEMICOLON))
        {
            __Cursor = start;
            return nullptr;
        }
        decl->params = std::move(args->params);
        return decl;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_InheritanceDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::COLON))
        {
            return nullptr;
        }

        auto decl = std::make_unique<nodes::InheritanceDecl>();
        decl->id = vysionc::AstIds::INHERITANCE_DECL;
        while(true)
        {
            LexerIds visibility = LexerIds::PUBLIC;
            if(ParserStatement::IsAccess(__tokens, __Cursor))
            {
                visibility = Current_Token().id;
                Advance_Token();
            }

            auto base = Read_Namespace_Access();
            if(!base)
            {
                __Cursor = start;
                return nullptr;
            }
            decl->bases.push_back(std::move(base));
            decl->visibility.push_back(visibility);

            if(!Match_Token(LexerIds::COMMA))
            {
                break;
            }
        }
        return decl;
    }

    nodes::ClassBody::ClassBody() {}
    nodes::ClassBody::~ClassBody() {}
    nodes::InterfaceBody::InterfaceBody() {}
    nodes::InterfaceBody::~InterfaceBody() {}
    nodes::ClassMember::ClassMember() {}
    nodes::ClassMember::~ClassMember() {}
    nodes::IfInlineDecl::IfInlineDecl() {}
    nodes::IfInlineDecl::~IfInlineDecl() {}
    nodes::ConstructorDecl::ConstructorDecl() {}
    nodes::ConstructorDecl::~ConstructorDecl() {}
    nodes::DestructorDecl::DestructorDecl() {}
    nodes::DestructorDecl::~DestructorDecl() {}
    nodes::PropertyDecl::PropertyDecl() {}
    nodes::FieldDecl::FieldDecl() {}
    nodes::FieldDecl::~FieldDecl() {}
    nodes::StaticClassDecl::StaticClassDecl() {}
    nodes::StaticClassDecl::~StaticClassDecl() {}
    nodes::FriendDecl::FriendDecl() {}
    nodes::FriendDecl::~FriendDecl() {}
    nodes::InheritanceDecl::InheritanceDecl() {}
    nodes::InheritanceDecl::~InheritanceDecl() {}
}
