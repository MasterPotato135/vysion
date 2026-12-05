#include <parser/decls.hpp>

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

// Convencao (frontend, sem AST):
//  cursor -> indice do primeiro token da construcao
//  endptr -> indice do ultimo token reconhecido (inclusivo)
//  retorno false -> nao reconheceu; endptr nao e alterado

namespace vysionc
{
    bool ParserDecls::VarDecl(const Tokens& T, int cursor, int& endptr)
    {
        //[TYPE] [ID] [=] [EXPR] [;]
        //^
        int type_end = -1;
        if(!ParserDecls::ValidTypeFront(T, cursor, type_end))
        {
            return false;
        }

        //[ID]
        //     ^
        bool sucess = false;
        int name_end = -1;
        ParserDecls::GetNamespaceFront(T, type_end + 1, name_end, sucess);
        if(!sucess)
        {
            return false;
        }

        //[=]
        //      ^
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };
        if(!Is(name_end + 1, LexerIds::OP_ASSIGN))
        {
            return false;
        }

        //[EXPR] [;]
        //          ^
        int expr_end = -1;
        if(!ParserDecls::Expression(T, name_end + 2, expr_end))
        {
            return false;
        }
        if(!Is(expr_end + 1, LexerIds::SEMICOLON))
        {
            return false;
        }

        endptr = expr_end + 1;
        return true;
    }

    bool ParserDecls::FuncDecl(const Tokens& T, int cursor, int& endptr)
    {
        //[MODIFIERS] [TYPE] [NAME] ([ARGS]) [BLOCK]
        //static void int& func(int a) { }
        //^
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };

        int pos = cursor;
        while(Is(pos, LexerIds::STATIC) || Is(pos, LexerIds::INLINE) || Is(pos, LexerIds::VIRTUAL) ||
              Is(pos, LexerIds::OVERRIDE) || Is(pos, LexerIds::FINAL) || Is(pos, LexerIds::ASYNC) ||
              Is(pos, LexerIds::SYNC))
        {
            pos++;
        }

        //[TYPE]
        int type_end = -1;
        if(!ParserDecls::ValidTypeFront(T, pos, type_end))
        {
            return false;
        }

        //[NAME]
        bool sucess = false;
        int name_end = -1;
        ParserDecls::GetNamespaceFront(T, type_end + 1, name_end, sucess);
        if(!sucess)
        {
            return false;
        }

        //([ARGS])
        int args_end = -1;
        if(!ParserDecls::TupleDecl(T, name_end + 1, args_end))
        {
            return false;
        }

        //prototipo: void f();
        if(Is(args_end + 1, LexerIds::SEMICOLON))
        {
            endptr = args_end + 1;
            return true;
        }

        //{ BLOCK }
        return ParserDecls::Block(T, args_end + 1, endptr);
    }

    bool ParserDecls::ClassDecl(const Tokens &T, int cursor, int &endptr)
    {
        //[ACCESS] [SEALED|PARTIAL|UNIQUE] class Name [: Base] { BODY }
        //                                 ^
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };

        int pos = cursor;
        if(Is(pos, LexerIds::PUBLIC) || Is(pos, LexerIds::PRIVATE) || Is(pos, LexerIds::PROTECTED))
        {
            pos++;
        }
        while(Is(pos, LexerIds::SEALED) || Is(pos, LexerIds::PARTIAL) || Is(pos, LexerIds::UNIQUE))
        {
            pos++;
        }

        if(!Is(pos, LexerIds::CLASS))
        {
            return false;
        }
        if(!Is(pos + 1, LexerIds::UNKNOWN))
        {
            return false;
        }
        pos += 2;

        //[: Base]
        if(Is(pos, LexerIds::COLON))
        {
            int inheritance_end = -1;
            if(!ParserDecls::InheritanceDecl(T, pos, inheritance_end))
            {
                return false;
            }
            pos = inheritance_end + 1;
        }

        //{ BODY }
        if(!Is(pos, LexerIds::LEFT_BRACE))
        {
            return false;
        }

        int body_end = -1;
        if(!ParserDecls::ClassBody(T, pos + 1, body_end))
        {
            return false;
        }
        if(!Is(body_end, LexerIds::RIGHT_BRACE))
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
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };

        if(!Is(cursor, LexerIds::INTERFACE))
        {
            return false;
        }
        if(!Is(cursor + 1, LexerIds::UNKNOWN))
        {
            return false;
        }

        int pos = cursor + 2;
        if(Is(pos, LexerIds::COLON))
        {
            int inheritance_end = -1;
            if(!ParserDecls::InheritanceDecl(T, pos, inheritance_end))
            {
                return false;
            }
            pos = inheritance_end + 1;
        }

        if(!Is(pos, LexerIds::LEFT_BRACE))
        {
            return false;
        }

        int body_end = -1;
        if(!ParserDecls::InterfaceBody(T, pos + 1, body_end))
        {
            return false;
        }
        if(!Is(body_end, LexerIds::RIGHT_BRACE))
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
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };

        if(!Is(cursor, LexerIds::ENUM))
        {
            return false;
        }
        if(!Is(cursor + 1, LexerIds::UNKNOWN))
        {
            return false;
        }

        int pos = cursor + 2;

        //[: Type]
        if(Is(pos, LexerIds::COLON))
        {
            int base_end = -1;
            if(!ParserDecls::ValidTypeFront(T, pos + 1, base_end))
            {
                return false;
            }
            pos = base_end + 1;
        }

        if(!Is(pos, LexerIds::LEFT_BRACE))
        {
            return false;
        }
        pos++;

        //ITEM [= EXPR] [,] ...
        while(pos < (int)T.size() && !Is(pos, LexerIds::RIGHT_BRACE))
        {
            if(!Is(pos, LexerIds::UNKNOWN))
            {
                return false;
            }
            pos++;

            if(Is(pos, LexerIds::OP_ASSIGN))
            {
                int expr_end = -1;
                if(!ParserDecls::Expression(T, pos + 1, expr_end))
                {
                    return false;
                }
                pos = expr_end + 1;
            }

            if(Is(pos, LexerIds::COMMA))
            {
                pos++;
            }
            else if(!Is(pos, LexerIds::RIGHT_BRACE))
            {
                return false;
            }
        }

        if(!Is(pos, LexerIds::RIGHT_BRACE))
        {
            return false;
        }

        endptr = pos;
        return true;
    }

    bool ParserDecls::UnionDecl(const Tokens& T, int cursor, int& endptr)
    {
        //union Name { int, float };
        //^
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };

        if(!Is(cursor, LexerIds::UNION))
        {
            return false;
        }
        if(!Is(cursor + 1, LexerIds::UNKNOWN))
        {
            return false;
        }
        if(!Is(cursor + 2, LexerIds::LEFT_BRACE))
        {
            return false;
        }

        //TYPE [,] ...
        int pos = cursor + 3;
        bool first = true;
        while(!Is(pos, LexerIds::RIGHT_BRACE))
        {
            if(!first && !Is(pos - 1, LexerIds::COMMA))
            {
                return false;
            }
            int type_end = -1;
            if(!ParserDecls::ValidTypeFront(T, pos, type_end))
            {
                return false;
            }
            pos = type_end + 1;
            if(Is(pos, LexerIds::COMMA))
            {
                pos++;
            }
            first = false;
        }

        if(first)
        {
            return false;
        }

        //[;]
        if(Is(pos + 1, LexerIds::SEMICOLON))
        {
            endptr = pos + 1;
        }
        else
        {
            endptr = pos;
        }
        return true;
    }

    bool ParserDecls::NamespaceDecl(const Tokens& T, int cursor, int& endptr)
    {
        //namespace nome;
        //namespace nome { DECLS }
        //^
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };

        if(!Is(cursor, LexerIds::NAMESPACE))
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

        //namespace nome;
        if(Is(pos, LexerIds::SEMICOLON))
        {
            endptr = pos;
            return true;
        }

        //namespace nome { DECLS }
        if(!Is(pos, LexerIds::LEFT_BRACE))
        {
            return false;
        }
        pos++;

        while(pos < (int)T.size() && !Is(pos, LexerIds::RIGHT_BRACE))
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

        if(!Is(pos, LexerIds::RIGHT_BRACE))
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
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };

        int pos = cursor;
        if(Is(pos, LexerIds::UNIQUE))
        {
            pos++;
        }
        if(!Is(pos, LexerIds::TYPEDEF))
        {
            return false;
        }
        pos++;

        //NAME ou (NAME)
        if(Is(pos, LexerIds::LEFT_PAREN))
        {
            if(!Is(pos + 1, LexerIds::UNKNOWN) || !Is(pos + 2, LexerIds::RIGHT_PAREN))
            {
                return false;
            }
            pos += 3;
        }
        else
        {
            if(!Is(pos, LexerIds::UNKNOWN))
            {
                return false;
            }
            pos++;
        }

        if(!Is(pos, LexerIds::OP_ASSIGN))
        {
            return false;
        }
        pos++;

        //TYPE ou (TYPE)
        if(Is(pos, LexerIds::LEFT_PAREN))
        {
            int type_end = -1;
            if(!ParserDecls::ValidTypeFront(T, pos + 1, type_end))
            {
                return false;
            }
            if(!Is(type_end + 1, LexerIds::RIGHT_PAREN))
            {
                return false;
            }
            pos = type_end + 2;
        }
        else
        {
            int type_end = -1;
            if(!ParserDecls::ValidTypeFront(T, pos, type_end))
            {
                return false;
            }
            pos = type_end + 1;
        }

        if(!Is(pos, LexerIds::SEMICOLON))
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
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };

        if(!Is(cursor, LexerIds::TEMPLATE) || !Is(cursor + 1, LexerIds::OP_LESS))
        {
            return false;
        }

        //PARAMS
        int pos = cursor + 2;
        while(true)
        {
            //[TYPE] NAME  ou  NAME
            int type_end = -1;
            if(ParserDecls::ValidTypeFront(T, pos, type_end) && Is(type_end + 1, LexerIds::UNKNOWN))
            {
                pos = type_end + 2;
            }
            else if(Is(pos, LexerIds::UNKNOWN))
            {
                pos++;
            }
            else
            {
                return false;
            }

            //[= DEFAULT]
            if(Is(pos, LexerIds::OP_ASSIGN))
            {
                if(Is(pos + 1, LexerIds::AUTO))
                {
                    pos += 2;
                }
                else
                {
                    int default_end = -1;
                    if(!ParserDecls::ValidTypeFront(T, pos + 1, default_end))
                    {
                        return false;
                    }
                    pos = default_end + 1;
                }
            }

            if(Is(pos, LexerIds::COMMA))
            {
                pos++;
                continue;
            }
            break;
        }

        if(!Is(pos, LexerIds::OP_GREATER))
        {
            return false;
        }
        pos++;

        //class ou funcao
        return ParserDecls::ClassDecl(T, pos, endptr) || ParserDecls::FuncDecl(T, pos, endptr);
    }

    bool ParserDecls::ModuleDecl(const Tokens& T, int cursor, int& endptr)
    {
        //module vsm *;
        //^
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };

        if(!Is(cursor, LexerIds::MODULE))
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
        if(Is(pos, LexerIds::OP_MUL))
        {
            pos++;
        }
        if(!Is(pos, LexerIds::SEMICOLON))
        {
            return false;
        }

        endptr = pos;
        return true;
    }

    bool ParserDecls::ClassBody(const Tokens& T, int cursor, int& endptr)
    {
        //MEMBER MEMBER ... }
        //                ^
        int pos = cursor;
        while(pos < (int)T.size() && T[pos].id != LexerIds::RIGHT_BRACE)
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
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };

        int pos = cursor;
        while(pos < (int)T.size() && !Is(pos, LexerIds::RIGHT_BRACE))
        {
            if(Is(pos, LexerIds::PUBLIC) || Is(pos, LexerIds::PRIVATE) || Is(pos, LexerIds::PROTECTED))
            {
                pos++;
            }

            //[TYPE] antes do nome, so se vier outro identificador
            int name_start = pos;
            int type_end = -1;
            if(ParserDecls::ValidTypeFront(T, pos, type_end) && Is(type_end + 1, LexerIds::UNKNOWN))
            {
                name_start = type_end + 1;
            }

            bool sucess = false;
            int name_end = -1;
            ParserDecls::GetNamespaceFront(T, name_start, name_end, sucess);
            if(!sucess)
            {
                return false;
            }

            int args_end = -1;
            if(!ParserDecls::TupleDecl(T, name_end + 1, args_end))
            {
                return false;
            }
            if(!Is(args_end + 1, LexerIds::SEMICOLON))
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

    bool ParserDecls::ClassMember(const Tokens& T, int cursor, int& endptr)
    {
        //[ACCESS] MEMBER
        //^
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };

        int pos = cursor;
        if(Is(pos, LexerIds::PUBLIC) || Is(pos, LexerIds::PRIVATE) || Is(pos, LexerIds::PROTECTED))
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
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };

        if(!Is(cursor, LexerIds::UNKNOWN) || !Is(cursor + 1, LexerIds::LEFT_PAREN))
        {
            return false;
        }

        int args_end = -1;
        if(!ParserDecls::TupleDecl(T, cursor + 1, args_end))
        {
            return false;
        }

        int after = args_end + 1;
        if(Is(after, LexerIds::SEMICOLON))
        {
            endptr = after;
            return true;
        }
        if(Is(after, LexerIds::OP_ASSIGN) && Is(after + 1, LexerIds::DEFAULT) && Is(after + 2, LexerIds::SEMICOLON))
        {
            endptr = after + 2;
            return true;
        }

        return ParserDecls::Block(T, after, endptr);
    }

    bool ParserDecls::DestructorDecl(const Tokens& T, int cursor, int& endptr)
    {
        //[virtual|final|override] ~Name() { BLOCK }
        //^
        //[virtual|final|override] ~Name();
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };

        int pos = cursor;
        while(Is(pos, LexerIds::VIRTUAL) || Is(pos, LexerIds::FINAL) || Is(pos, LexerIds::OVERRIDE))
        {
            pos++;
        }

        if(!Is(pos, LexerIds::OP_BITWISE_NOT))
        {
            return false;
        }
        if(!Is(pos + 1, LexerIds::UNKNOWN))
        {
            return false;
        }
        if(!Is(pos + 2, LexerIds::LEFT_PAREN) || !Is(pos + 3, LexerIds::RIGHT_PAREN))
        {
            return false;
        }

        int after = pos + 4;
        if(Is(after, LexerIds::SEMICOLON))
        {
            endptr = after;
            return true;
        }

        return ParserDecls::Block(T, after, endptr);
    }

    bool ParserDecls::PropertyDecl(const Tokens& T, int cursor, int& endptr)
    {
        //TYPE NAME { ... }
        //^
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };

        int type_end = -1;
        if(!ParserDecls::ValidTypeFront(T, cursor, type_end))
        {
            return false;
        }

        bool sucess = false;
        int name_end = -1;
        ParserDecls::GetNamespaceFront(T, type_end + 1, name_end, sucess);
        if(!sucess)
        {
            return false;
        }

        if(!Is(name_end + 1, LexerIds::LEFT_BRACE))
        {
            return false;
        }

        //acha a '}' que fecha o bloco da propriedade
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
        //[TYPE] [NAME] [= EXPR] ;
        //^
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };

        int type_end = -1;
        if(!ParserDecls::ValidTypeFront(T, cursor, type_end))
        {
            return false;
        }

        bool sucess = false;
        int name_end = -1;
        ParserDecls::GetNamespaceFront(T, type_end + 1, name_end, sucess);
        if(!sucess)
        {
            return false;
        }

        int pos = name_end + 1;

        //[= EXPR]
        if(Is(pos, LexerIds::OP_ASSIGN))
        {
            int expr_end = -1;
            if(!ParserDecls::Expression(T, pos + 1, expr_end))
            {
                return false;
            }
            pos = expr_end + 1;
        }

        if(!Is(pos, LexerIds::SEMICOLON))
        {
            return false;
        }

        endptr = pos;
        return true;
    }

    bool ParserDecls::StaticClassDecl(const Tokens& T, int cursor, int& endptr)
    {
        //static class Name { BODY }
        //^
        if(!(cursor < (int)T.size() && T[cursor].id == LexerIds::STATIC))
        {
            return false;
        }

        return ParserDecls::ClassDecl(T, cursor + 1, endptr);
    }

    bool ParserDecls::FriendDecl(const Tokens& T, int cursor, int& endptr)
    {
        //friend class Name;
        //friend void(*func)(mut Nome);
        //^
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };

        if(!Is(cursor, LexerIds::FRIEND))
        {
            return false;
        }

        int pos = cursor + 1;

        //friend class Name;
        if(Is(pos, LexerIds::CLASS))
        {
            if(!Is(pos + 1, LexerIds::UNKNOWN) || !Is(pos + 2, LexerIds::SEMICOLON))
            {
                return false;
            }
            endptr = pos + 2;
            return true;
        }

        //friend TYPE(*NAME)(ARGS);
        int type_end = -1;
        if(!ParserDecls::ValidTypeFront(T, pos, type_end))
        {
            return false;
        }

        pos = type_end + 1;
        if(!Is(pos, LexerIds::LEFT_PAREN) || !Is(pos + 1, LexerIds::OP_MUL) ||
           !Is(pos + 2, LexerIds::UNKNOWN) || !Is(pos + 3, LexerIds::RIGHT_PAREN))
        {
            return false;
        }

        int args_end = -1;
        if(!ParserDecls::TupleDecl(T, pos + 4, args_end))
        {
            return false;
        }
        if(!Is(args_end + 1, LexerIds::SEMICOLON))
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
        auto Is = [&T](int i, LexerIds id) { return i >= 0 && i < (int)T.size() && T[i].id == id; };

        if(!Is(cursor, LexerIds::COLON))
        {
            return false;
        }

        int pos = cursor + 1;
        while(true)
        {
            if(Is(pos, LexerIds::PUBLIC) || Is(pos, LexerIds::PRIVATE) || Is(pos, LexerIds::PROTECTED))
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
            if(Is(pos, LexerIds::COMMA))
            {
                pos++;
                continue;
            }
            break;
        }

        endptr = pos - 1;
        return true;
    }
}