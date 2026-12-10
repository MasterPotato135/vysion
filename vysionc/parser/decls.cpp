#include <parser/decls.hpp>
#include <parser/expressions.hpp>
#include <parser/statement.hpp>

/*
        VarDecl
         FuncDecl
         ClassDecl
   
         InterfaceDecl
         EnumDecl
         UnionDecl
         NamespaceDecl
         TypedefDecl
         TemplateDecl
         ModuleDecl

        // Class members
        bool ClassMember
        bool ConstructorDecl
         DestructorDecl
         PropertyDecl
         FieldDecl
         StaticClassDecl
         FriendDecl
         InheritanceDecl

         ClassBody e InterfaceBody
*/

namespace vysionc
{
    bool ParserDecls::VarDecl(const Tokens& T, int cursor, int& endptr)
    {
        //[volatile] [TYPE] [ID] [=] [EXPR] [;]
        //^
        int name_end = -1;
        int declaration_start = ParserStatement::Is(T, cursor, LexerIds::YIELD) ? cursor + 1 : cursor;
        int typed_start = ParserStatement::Is(T, declaration_start, LexerIds::VOLATILE)
                              ? declaration_start + 1
                              : declaration_start;
        if(!ParserStatement::ParseTypedName(*this, T, typed_start, name_end))
        {
            return false;
        }

        int pos = name_end + 1;
        if(ParserStatement::Is(T, pos, LexerIds::LEFT_PAREN))
        {
            int value_end = -1;
            if(!ParserExpressions::ParseExprList(*this, T, pos + 1, LexerIds::RIGHT_PAREN, 1, value_end))
                return false;
            pos = value_end + 1;
        }
        if(ParserStatement::Is(T, pos, LexerIds::OP_ASSIGN))
            return ParserStatement::ParseExprStatement(*this, T, pos + 1, endptr);
        if(!ParserStatement::Is(T, pos, LexerIds::SEMICOLON)) return false;
        endptr = pos;
        return true;
    }

    bool ParserDecls::FuncDecl(const Tokens& T, int cursor, int& endptr)
    {
        //[MODIFIERS] [TYPE] [NAME] ([ARGS]) [BLOCK | ;]
        //^
        int pos = cursor;
        int modifier_end = -1;
        while(ParserDecls::FunctionModifiers(T, pos, modifier_end))
        {
            pos = modifier_end + 1;
        }

        int name_end = -1;
        if(!ParserStatement::ParseFunctionHead(*this, T, pos, name_end))
        {
            return false;
        }

        int args_end = -1;
        if(!ParserDecls::FunctionArgs(T, name_end + 1, args_end))
        {
            return false;
        }

        return ParserDecls::FunctionBody(T, args_end + 1, endptr);
    }

    bool ParserDecls::ClassDecl(const Tokens &T, int cursor, int &endptr)
    {
        //[ACCESS] [SEALED | PARTIAL | UNIQUE] class Name [: Base] { BODY }
        //^
        int pos = cursor;
        if(ParserStatement::IsAccess(T, pos))
        {
            pos++;
        }
        int modifier_end = -1;
        while(ParserDecls::ClassModifiers(T, pos, modifier_end))
        {
            pos = modifier_end + 1;
        }

        bool class_keyword = ParserStatement::Is(T, pos, LexerIds::CLASS) || ParserStatement::Is(T, pos, LexerIds::STRUCT);
        if(!class_keyword || !ParserStatement::Is(T, pos + 1, LexerIds::UNKNOWN))
        {
            return false;
        }

        int base_end = -1;
        if(!ParserStatement::ParseBaseList(*this, T, pos + 2, base_end))
        {
            return false;
        }

        int body_start = base_end + 1;
        if(!ParserStatement::Is(T, body_start, LexerIds::LEFT_BRACE))
        {
            return false;
        }

        int body_end = -1;
        if(!ParserDecls::ClassBody(T, body_start + 1, body_end))
        {
            return false;
        }
        if(!ParserStatement::Is(T, body_end, LexerIds::RIGHT_BRACE))
        {
            return false;
        }

        endptr = body_end;
        return true;
    }

    bool ParserDecls::InterfaceDecl(const Tokens &T, int cursor, int &endptr)
    {
        //interface Name [: Base] { BODY }
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::INTERFACE) || !ParserStatement::Is(T, cursor + 1, LexerIds::UNKNOWN))
        {
            return false;
        }

        int base_end = -1;
        if(!ParserStatement::ParseBaseList(*this, T, cursor + 2, base_end))
        {
            return false;
        }

        int body_start = base_end + 1;
        if(!ParserStatement::Is(T, body_start, LexerIds::LEFT_BRACE))
        {
            return false;
        }

        int body_end = -1;
        if(!ParserDecls::InterfaceBody(T, body_start + 1, body_end))
        {
            return false;
        }
        if(!ParserStatement::Is(T, body_end, LexerIds::RIGHT_BRACE))
        {
            return false;
        }

        endptr = body_end;
        return true;
    }

    bool ParserDecls::EnumDecl(const Tokens& T, int cursor, int& endptr)
    {
        //enum Name [: Type] { A, B = EXPR, C }
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::ENUM) || !ParserStatement::Is(T, cursor + 1, LexerIds::UNKNOWN))
        {
            return false;
        }

        int pos = cursor + 2;
        if(ParserStatement::Is(T, pos, LexerIds::COLON))
        {
            int base_end = -1;
            if(!ParserDecls::ValidTypeFront(T, pos + 1, base_end))
            {
                return false;
            }
            pos = base_end + 1;
        }

        if(!ParserStatement::Is(T, pos, LexerIds::LEFT_BRACE))
        {
            return false;
        }
        pos++;

        while(pos < (int)T.size() && !ParserStatement::Is(T, pos, LexerIds::RIGHT_BRACE))
        {
            if(!ParserStatement::Is(T, pos, LexerIds::UNKNOWN))
            {
                return false;
            }
            pos++;

            int init_end = -1;
            if(!ParserStatement::ParseInitializer(*this, T, pos, init_end))
            {
                return false;
            }
            pos = init_end + 1;

            if(ParserStatement::Is(T, pos, LexerIds::COMMA))
            {
                pos++;
            }
            else if(!ParserStatement::Is(T, pos, LexerIds::RIGHT_BRACE))
            {
                return false;
            }
        }

        if(!ParserStatement::Is(T, pos, LexerIds::RIGHT_BRACE))
        {
            return false;
        }

        endptr = pos;
        return true;
    }

    bool ParserDecls::UnionDecl(const Tokens& T, int cursor, int& endptr)
    {
        //union Name { TYPE, TYPE, ... } [;]
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::UNION) || !ParserStatement::Is(T, cursor + 1, LexerIds::UNKNOWN) ||
           !ParserStatement::Is(T, cursor + 2, LexerIds::LEFT_BRACE))
        {
            return false;
        }

        int pos = cursor + 3;
        bool first = true;
        while(!ParserStatement::Is(T, pos, LexerIds::RIGHT_BRACE))
        {
            if(!first && !ParserStatement::Is(T, pos - 1, LexerIds::COMMA))
            {
                return false;
            }

            int type_end = -1;
            if(!ParserDecls::ValidTypeFront(T, pos, type_end))
            {
                return false;
            }

            pos = type_end + 1;
            if(ParserStatement::Is(T, pos, LexerIds::COMMA))
            {
                pos++;
            }
            first = false;
        }

        if(first)
        {
            return false;
        }

        endptr = ParserStatement::Is(T, pos + 1, LexerIds::SEMICOLON) ? pos + 1 : pos;
        return true;
    }

    bool ParserDecls::NamespaceDecl(const Tokens& T, int cursor, int& endptr)
    {
        //namespace nome;
        //namespace nome { DECLS }
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::NAMESPACE))
        {
            return false;
        }

        bool sucess = false;
        int name_end = -1;
        ParserDecls::GetNamespaceFront(T, cursor + 1, name_end, sucess);
        if(!sucess)
        {
            return false;
        }

        int pos = name_end + 1;
        if(ParserStatement::Is(T, pos, LexerIds::SEMICOLON))
        {
            endptr = pos;
            return true;
        }

        if(!ParserStatement::Is(T, pos, LexerIds::LEFT_BRACE))
        {
            return false;
        }
        pos++;

        while(pos < (int)T.size() && !ParserStatement::Is(T, pos, LexerIds::RIGHT_BRACE))
        {
            int decl_end = -1;
            if(ParserDecls::ClassDecl(T, pos, decl_end) ||
               ParserDecls::InterfaceDecl(T, pos, decl_end) ||
               ParserDecls::EnumDecl(T, pos, decl_end) ||
               ParserDecls::UnionDecl(T, pos, decl_end) ||
               ParserDecls::NamespaceDecl(T, pos, decl_end) ||
               ParserDecls::TypedefDecl(T, pos, decl_end) ||
               ParserDecls::TemplateDecl(T, pos, decl_end) ||
               ParserDecls::ModuleDecl(T, pos, decl_end) ||
               ParserDecls::FuncDecl(T, pos, decl_end) ||
               ParserDecls::VarDecl(T, pos, decl_end))
            {
                pos = decl_end + 1;
            }
            else
            {
                return false;
            }
        }

        if(!ParserStatement::Is(T, pos, LexerIds::RIGHT_BRACE))
        {
            return false;
        }

        endptr = pos;
        return true;
    }

    bool ParserDecls::TypedefDecl(const Tokens& T, int cursor, int& endptr)
    {
        //[unique] typedef (NAME) = (TYPE);
        //^
        int pos = cursor;
        if(ParserStatement::Is(T, pos, LexerIds::UNIQUE))
        {
            pos++;
        }
        if(!ParserStatement::Is(T, pos, LexerIds::TYPEDEF))
        {
            return false;
        }
        pos++;

        if(ParserStatement::Is(T, pos, LexerIds::LEFT_PAREN))
        {
            if(!ParserStatement::Is(T, pos + 1, LexerIds::UNKNOWN) || !ParserStatement::Is(T, pos + 2, LexerIds::RIGHT_PAREN))
            {
                return false;
            }
            pos += 3;
        }
        else
        {
            if(!ParserStatement::Is(T, pos, LexerIds::UNKNOWN))
            {
                return false;
            }
            pos++;
        }

        if(!ParserStatement::Is(T, pos, LexerIds::OP_ASSIGN))
        {
            return false;
        }
        pos++;

        int type_end = -1;
        if(ParserStatement::Is(T, pos, LexerIds::LEFT_PAREN))
        {
            if(!ParserDecls::ValidTypeFront(T, pos + 1, type_end) || !ParserStatement::Is(T, type_end + 1, LexerIds::RIGHT_PAREN))
            {
                return false;
            }
            pos = type_end + 2;
        }
        else
        {
            if(!ParserDecls::ValidTypeFront(T, pos, type_end))
            {
                return false;
            }
            pos = type_end + 1;
        }

        if(!ParserStatement::Is(T, pos, LexerIds::SEMICOLON))
        {
            return false;
        }

        endptr = pos;
        return true;
    }

    bool ParserDecls::TemplateDecl(const Tokens& T, int cursor, int& endptr)
    {
        //template<T, int v = 0> class nome { }
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::TEMPLATE) || !ParserStatement::Is(T, cursor + 1, LexerIds::OP_LESS))
        {
            return false;
        }

        int pos = cursor + 2;
        while(true)
        {
            int name_end = -1;
            const bool is_value_parameter = ParserStatement::ParseTypedName(*this, T, pos, name_end);
            if(is_value_parameter)
            {
                pos = name_end + 1;
            }
            else if(ParserStatement::Is(T, pos, LexerIds::UNKNOWN))
            {
                pos++;
            }
            else
            {
                return false;
            }

            if(ParserStatement::Is(T, pos, LexerIds::OP_ASSIGN))
            {
                if(ParserStatement::Is(T, pos + 1, LexerIds::AUTO))
                {
                    pos += 2;
                }
                else
                {
                    int default_end = -1;
                    if(is_value_parameter)
                    {
                        if(!ParserDecls::Expression(T, pos + 1, default_end)) return false;
                    }
                    else if(!ParserDecls::ValidTypeFront(T, pos + 1, default_end))
                    {
                        return false;
                    }
                    pos = default_end + 1;
                }
            }

            if(!ParserStatement::Is(T, pos, LexerIds::COMMA))
            {
                break;
            }
            pos++;
        }

        if(!ParserStatement::Is(T, pos, LexerIds::OP_GREATER))
        {
            return false;
        }

        return ParserDecls::ClassDecl(T, pos + 1, endptr) || ParserDecls::FuncDecl(T, pos + 1, endptr);
    }

    bool ParserDecls::ModuleDecl(const Tokens& T, int cursor, int& endptr)
    {
        //module vsm [*];
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::MODULE))
        {
            return false;
        }

        bool sucess = false;
        int name_end = -1;
        ParserDecls::GetNamespaceFront(T, cursor + 1, name_end, sucess);
        if(!sucess)
        {
            return false;
        }

        int pos = name_end + 1;
        if(ParserStatement::Is(T, pos, LexerIds::OP_MUL))
        {
            pos++;
        }
        if(!ParserStatement::Is(T, pos, LexerIds::SEMICOLON))
        {
            return false;
        }

        endptr = pos;
        return true;
    }

    bool ParserDecls::ClassMember(const Tokens& T, int cursor, int& endptr)
    {
        //[static] [ACCESS] MEMBER   (static may also follow the access modifier, inside MEMBER)
        //^
        if(ParserDecls::IfInlineDecl(T, cursor, endptr))
        {
            return true;
        }
        int pos = cursor;
        // 'static' before the access modifier: static public int g;
        if(ParserStatement::Is(T, pos, LexerIds::STATIC) && ParserStatement::IsAccess(T, pos + 1))
        {
            pos++;
        }
        if(ParserStatement::IsAccess(T, pos))
        {
            pos++;
        }
        // Field qualifiers are parsed by the AST transformer; skip them here so
        // the declaration shape can still be recognized.
        while(ParserStatement::Is(T, pos, LexerIds::VOLATILE))
        {
            pos++;
        }

        int member_end = -1;
        if(ParserDecls::StaticClassDecl(T, pos, member_end) ||
           ParserDecls::ClassDecl(T, pos, member_end) ||
           ParserDecls::EnumDecl(T, pos, member_end) ||
           ParserDecls::UnionDecl(T, pos, member_end) ||
           ParserDecls::FriendDecl(T, pos, member_end) ||
           ParserDecls::DestructorDecl(T, pos, member_end) ||
           ParserDecls::ConstructorDecl(T, pos, member_end) ||
           ParserDecls::OperatorDecl(T, pos, member_end) ||
           ParserDecls::FuncDecl(T, pos, member_end) ||
           ParserDecls::PropertyDecl(T, pos, member_end) ||
           ParserDecls::FieldDecl(T, pos, member_end))
        {
            endptr = member_end;
            return true;
        }

        return false;
    }

    bool ParserDecls::ConstructorDecl(const Tokens& T, int cursor, int& endptr)
    {
        //Name ([ARGS]) { BLOCK }
        //^
        //Name ([ARGS]);
        //Name ([ARGS]) = default;
        if(!ParserStatement::Is(T, cursor, LexerIds::UNKNOWN))
        {
            return false;
        }

        int args_end = -1;
        if(!ParserDecls::FunctionArgs(T, cursor + 1, args_end))
        {
            return false;
        }

        int after = args_end + 1;
        if(ParserStatement::Is(T, after, LexerIds::OP_ASSIGN) && ParserStatement::Is(T, after + 1, LexerIds::DEFAULT) &&
           ParserStatement::Is(T, after + 2, LexerIds::SEMICOLON))
        {
            endptr = after + 2;
            return true;
        }

        return ParserDecls::FunctionBody(T, after, endptr);
    }

    bool ParserDecls::DestructorDecl(const Tokens& T, int cursor, int& endptr)
    {
        //[virtual | final | override] ~Name() { BLOCK }
        //^
        //[virtual | final | override] ~Name();
        int pos = cursor;
        while(ParserStatement::Is(T, pos, LexerIds::VIRTUAL) || ParserStatement::Is(T, pos, LexerIds::FINAL) ||
              ParserStatement::Is(T, pos, LexerIds::OVERRIDE))
        {
            pos++;
        }

        if(!ParserStatement::Is(T, pos, LexerIds::OP_BITWISE_NOT) || !ParserStatement::Is(T, pos + 1, LexerIds::UNKNOWN) ||
           !ParserStatement::Is(T, pos + 2, LexerIds::LEFT_PAREN) || !ParserStatement::Is(T, pos + 3, LexerIds::RIGHT_PAREN))
        {
            return false;
        }

        return ParserDecls::FunctionBody(T, pos + 4, endptr);
    }

    bool ParserDecls::PropertyDecl(const Tokens& T, int cursor, int& endptr)
    {
        //TYPE NAME { ... }
        //^
        int name_end = -1;
        if(!ParserStatement::ParseTypedName(*this, T, cursor, name_end))
        {
            return false;
        }
        if(!ParserStatement::Is(T, name_end + 1, LexerIds::LEFT_BRACE))
        {
            return false;
        }

        int depth = 0;
        int pos = name_end + 1;
        for(; pos < (int)T.size(); pos++)
        {
            if(T[pos].id == LexerIds::LEFT_BRACE)
            {
                depth++;
            }
            else if(T[pos].id == LexerIds::RIGHT_BRACE)
            {
                depth--;
                if(depth == 0)
                {
                    break;
                }
            }
        }

        if(pos >= (int)T.size())
        {
            return false;
        }

        endptr = pos;
        return true;
    }

    bool ParserDecls::FieldDecl(const Tokens& T, int cursor, int& endptr)
    {
        //[static] [TYPE] [NAME] [= EXPR] ;
        //^
        // 'static' is a field modifier, like the one accepted by FunctionModifiers for functions.
        int pos = cursor;
        if(ParserStatement::Is(T, pos, LexerIds::STATIC))
        {
            pos++;
        }

        int name_end = -1;
        if(!ParserStatement::ParseTypedName(*this, T, pos, name_end))
        {
            return false;
        }

        pos = name_end + 1;
        if(ParserStatement::Is(T, pos, LexerIds::LEFT_PAREN))
        {
            int value_end = -1;
            if(!ParserExpressions::ParseExprList(*this, T, pos + 1, LexerIds::RIGHT_PAREN, 1, value_end))
                return false;
            pos = value_end + 1;
        }

        int init_end = -1;
        if(!ParserStatement::ParseInitializer(*this, T, pos, init_end))
        {
            return false;
        }

        int semicolon = init_end + 1;
        if(!ParserStatement::Is(T, semicolon, LexerIds::SEMICOLON))
        {
            return false;
        }

        endptr = semicolon;
        return true;
    }

    bool ParserDecls::StaticClassDecl(const Tokens& T, int cursor, int& endptr)
    {
        //static class Name { BODY }
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::STATIC))
        {
            return false;
        }

        return ParserDecls::ClassDecl(T, cursor + 1, endptr);
    }

    bool ParserDecls::FriendDecl(const Tokens& T, int cursor, int& endptr)
    {
        //friend class Name;
        //friend TYPE (*NAME) (ARGS);
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::FRIEND))
        {
            return false;
        }

        int pos = cursor + 1;
        if(ParserStatement::Is(T, pos, LexerIds::CLASS))
        {
            if(!ParserStatement::Is(T, pos + 1, LexerIds::UNKNOWN) || !ParserStatement::Is(T, pos + 2, LexerIds::SEMICOLON))
            {
                return false;
            }
            endptr = pos + 2;
            return true;
        }

        int type_end = -1;
        if(!ParserDecls::ValidTypeFront(T, pos, type_end))
        {
            return false;
        }

        pos = type_end + 1;
        if(!ParserStatement::Is(T, pos, LexerIds::LEFT_PAREN) || !ParserStatement::Is(T, pos + 1, LexerIds::OP_MUL) ||
           !ParserStatement::Is(T, pos + 2, LexerIds::UNKNOWN) || !ParserStatement::Is(T, pos + 3, LexerIds::RIGHT_PAREN))
        {
            return false;
        }

        int args_end = -1;
        if(!ParserDecls::FunctionArgs(T, pos + 4, args_end))
        {
            return false;
        }
        if(!ParserStatement::Is(T, args_end + 1, LexerIds::SEMICOLON))
        {
            return false;
        }

        endptr = args_end + 1;
        return true;
    }

    bool ParserDecls::InheritanceDecl(const Tokens& T, int cursor, int& endptr)
    {
        //: Base1, public Base2
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::COLON))
        {
            return false;
        }

        int pos = cursor + 1;
        while(true)
        {
            if(ParserStatement::IsAccess(T, pos))
            {
                pos++;
            }

            bool sucess = false;
            int name_end = -1;
            ParserDecls::GetNamespaceFront(T, pos, name_end, sucess);
            if(!sucess)
            {
                return false;
            }

            pos = name_end + 1;
            if(!ParserStatement::Is(T, pos, LexerIds::COMMA))
            {
                break;
            }
            pos++;
        }

        endptr = pos - 1;
        return true;
    }

    bool ParserDecls::ClassBody(const Tokens& T, int cursor, int& endptr)
    {
        //MEMBER MEMBER ... }
        //                ^
        int pos = cursor;
        while(pos < (int)T.size() && !ParserStatement::Is(T, pos, LexerIds::RIGHT_BRACE))
        {
            int member_end = -1;
            if(!ParserDecls::ClassMember(T, pos, member_end))
            {
                return false;
            }
            pos = member_end + 1;
        }

        if(pos >= (int)T.size())
        {
            return false;
        }

        endptr = pos;
        return true;
    }

    bool ParserDecls::InterfaceBody(const Tokens& T, int cursor, int& endptr)
    {
        //[ACCESS] [TYPE] NAME ([ARGS]);  ...  }
        //                                    ^
        int pos = cursor;
        while(pos < (int)T.size() && !ParserStatement::Is(T, pos, LexerIds::RIGHT_BRACE))
        {
            if(ParserStatement::IsAccess(T, pos))
            {
                pos++;
            }

            int name_end = -1;
            if(!ParserStatement::ParseTypedName(*this, T, pos, name_end))
            {
                if(!ParserStatement::Is(T, pos, LexerIds::UNKNOWN))
                {
                    return false;
                }
                name_end = pos;
            }

            int args_end = -1;
            if(!ParserDecls::FunctionArgs(T, name_end + 1, args_end))
            {
                return false;
            }
            if(!ParserStatement::Is(T, args_end + 1, LexerIds::SEMICOLON))
            {
                return false;
            }

            pos = args_end + 2;
        }

        if(pos >= (int)T.size())
        {
            return false;
        }

        endptr = pos;
        return true;
    }
}
