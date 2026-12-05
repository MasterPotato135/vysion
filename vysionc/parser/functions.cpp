#include <parser/decls.hpp>
#include <parser/statement.hpp>

/*
        // Functions
        FunctionBody
        FunctionArgs
        OptionalArgs
        VargsDecl
        VargsTypedDecl
        FunctionOverload
        ConversionDecl
*/

namespace vysionc
{
    bool ParserDecls::FunctionBody(const Tokens& T, int cursor, int& endptr)
    {
        //{ BLOCK }  |  ;
        //^
        if(ParserStatement::Is(T, cursor, LexerIds::SEMICOLON))
        {
            endptr = cursor;
            return true;
        }

        return ParserDecls::Block(T, cursor, endptr);
    }

    bool ParserDecls::FunctionArgs(const Tokens& T, int cursor, int& endptr)
    {
        //([MUT] TYPE NAME, TYPE NAME = EXPR, ... TYPE NAME)
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::LEFT_PAREN))
        {
            return false;
        }

        int pos = cursor + 1;
        if(ParserStatement::Is(T, pos, LexerIds::RIGHT_PAREN))
        {
            endptr = pos;
            return true;
        }

        bool optional_seen = false;
        while(true)
        {
            int item_end = -1;
            if(ParserDecls::VargsDecl(T, pos, item_end) || ParserDecls::VargsTypedDecl(T, pos, item_end))
            {
                pos = item_end + 1;
                if(!ParserStatement::Is(T, pos, LexerIds::RIGHT_PAREN))
                {
                    return false;
                }
                endptr = pos;
                return true;
            }

            if(ParserDecls::OptionalArgs(T, pos, item_end))
            {
                optional_seen = true;
                pos = item_end + 1;
            }
            else if(!optional_seen)
            {
                if(ParserStatement::Is(T, pos, LexerIds::MUT))
                {
                    pos++;
                }

                int name_end = -1;
                if(!ParserStatement::ParseTypedName(*this, T, pos, name_end))
                {
                    return false;
                }
                pos = name_end + 1;
            }
            else
            {
                return false;
            }

            if(ParserStatement::Is(T, pos, LexerIds::COMMA))
            {
                pos++;
                continue;
            }
            if(ParserStatement::Is(T, pos, LexerIds::RIGHT_PAREN))
            {
                endptr = pos;
                return true;
            }
            return false;
        }
    }

    bool ParserDecls::OptionalArgs(const Tokens& T, int cursor, int& endptr)
    {
        //[MUT] TYPE NAME = EXPR, [MUT] TYPE NAME = EXPR
        //^
        int pos = cursor;
        int last_end = -1;
        while(true)
        {
            int p = pos;
            if(ParserStatement::Is(T, p, LexerIds::MUT))
            {
                p++;
            }

            int name_end = -1;
            if(!ParserStatement::ParseTypedName(*this, T, p, name_end) ||
               !ParserStatement::Is(T, name_end + 1, LexerIds::OP_ASSIGN))
            {
                break;
            }

            int expr_end = -1;
            if(!ParserStatement::ParseInitializer(*this, T, name_end + 1, expr_end))
            {
                return false;
            }

            last_end = expr_end;
            pos = expr_end + 1;
            if(!ParserStatement::Is(T, pos, LexerIds::COMMA))
            {
                break;
            }
            pos++;
        }

        if(last_end < 0)
        {
            return false;
        }

        endptr = last_end;
        return true;
    }

    bool ParserDecls::VargsDecl(const Tokens& T, int cursor, int& endptr)
    {
        //... auto NAME
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::OP_ELLIPSIS) ||
           !ParserStatement::Is(T, cursor + 1, LexerIds::AUTO) ||
           !ParserStatement::Is(T, cursor + 2, LexerIds::UNKNOWN))
        {
            return false;
        }

        endptr = cursor + 2;
        return true;
    }

    bool ParserDecls::VargsTypedDecl(const Tokens& T, int cursor, int& endptr)
    {
        //... TYPE NAME
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::OP_ELLIPSIS))
        {
            return false;
        }

        return ParserStatement::ParseTypedName(*this, T, cursor + 1, endptr);
    }

    bool ParserDecls::FunctionOverload(const Tokens& T, int cursor, int& endptr)
    {
        //overload OP (ARGS) { BLOCK }
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::OVERLOAD))
        {
            return false;
        }

        int op = cursor + 1;
        bool op_ok = ParserStatement::Is(T, op, LexerIds::OP_ADD) || ParserStatement::Is(T, op, LexerIds::OP_SUB) ||
                     ParserStatement::Is(T, op, LexerIds::OP_MUL) || ParserStatement::Is(T, op, LexerIds::OP_DIV) ||
                     ParserStatement::Is(T, op, LexerIds::OP_MOD) ||
                     ParserStatement::Is(T, op, LexerIds::OP_ADD_ASSIGN) || ParserStatement::Is(T, op, LexerIds::OP_SUB_ASSIGN) ||
                     ParserStatement::Is(T, op, LexerIds::OP_MUL_ASSIGN) || ParserStatement::Is(T, op, LexerIds::OP_DIV_ASSIGN) ||
                     ParserStatement::Is(T, op, LexerIds::OP_EQUAL) || ParserStatement::Is(T, op, LexerIds::OP_NOT_EQUAL) ||
                     ParserStatement::Is(T, op, LexerIds::OP_LESS) || ParserStatement::Is(T, op, LexerIds::OP_GREATER) ||
                     ParserStatement::Is(T, op, LexerIds::OP_LESS_EQUAL) || ParserStatement::Is(T, op, LexerIds::OP_GREATER_EQUAL);
        if(!op_ok)
        {
            return false;
        }

        int args_end = -1;
        if(!ParserDecls::FunctionArgs(T, op + 1, args_end))
        {
            return false;
        }

        return ParserDecls::FunctionBody(T, args_end + 1, endptr);
    }

    bool ParserDecls::ConversionDecl(const Tokens& T, int cursor, int& endptr)
    {
        //[static] TYPE (ARGS) { BLOCK }
        //^
        int pos = cursor;
        if(ParserStatement::Is(T, pos, LexerIds::STATIC))
        {
            pos++;
        }

        int type_end = -1;
        if(!ParserDecls::ValidTypeFront(T, pos, type_end) || !ParserStatement::Is(T, type_end + 1, LexerIds::LEFT_PAREN))
        {
            return false;
        }

        int args_end = -1;
        if(!ParserDecls::FunctionArgs(T, type_end + 1, args_end))
        {
            return false;
        }

        return ParserDecls::FunctionBody(T, args_end + 1, endptr);
    }
}
