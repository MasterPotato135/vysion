#include <parser/parserTypes.hpp>

namespace vysionc
{
    bool ParserTypes::IsPrimitive(const Tokens& T, int index)
    {
        return ParserStatement::Is(T, index, LexerIds::CHAR) || ParserStatement::Is(T, index, LexerIds::BYTE) ||
               ParserStatement::Is(T, index, LexerIds::SHORT) || ParserStatement::Is(T, index, LexerIds::USHORT) ||
               ParserStatement::Is(T, index, LexerIds::INT) || ParserStatement::Is(T, index, LexerIds::UINT) ||
               ParserStatement::Is(T, index, LexerIds::LONG) || ParserStatement::Is(T, index, LexerIds::ULONG) ||
               ParserStatement::Is(T, index, LexerIds::FLOAT) || ParserStatement::Is(T, index, LexerIds::DOUBLE) ||
               ParserStatement::Is(T, index, LexerIds::BOOLEAN) || ParserStatement::Is(T, index, LexerIds::VOID) ||
               ParserStatement::Is(T, index, LexerIds::FORMAT);
    }

    bool ParserTypes::IsPointerOp(const Tokens& T, int index)
    {
        return ParserStatement::Is(T, index, LexerIds::OP_MUL) || ParserStatement::Is(T, index, LexerIds::OP_POINTER);
    }

    bool ParserTypes::IsReferenceOp(const Tokens& T, int index)
    {
        return ParserStatement::Is(T, index, LexerIds::OP_REFERENCE) || ParserStatement::Is(T, index, LexerIds::OP_BITWISE_AND);
    }

    bool ParserTypes::ParseTypeArgs(ParserDecls& parser, const Tokens& T, int cursor, int& endptr)
    {
        //<TYPE, TYPE, LITERAL>
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::OP_LESS))
        {
            return false;
        }

        int pos = cursor + 1;
        while(true)
        {
            int arg_end = -1;
            if(ParserExpressions::IsLiteral(T, pos))
            {
                arg_end = pos;
            }
            else if(!parser.Type(T, pos, arg_end))
            {
                return false;
            }

            pos = arg_end + 1;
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

        endptr = pos;
        return true;
    }
}

namespace vysionc
{
    bool ParserDecls::Type(const Tokens& T, int cursor, int& endptr)
    {
        //const TYPE | root TYPE | NAME [*] [&] [[]]...
        //^
        if(ParserStatement::Is(T, cursor, LexerIds::CONST))
        {
            return ParserDecls::ConstType(T, cursor, endptr);
        }
        if(ParserStatement::Is(T, cursor, LexerIds::ROOT))
        {
            return ParserDecls::RootType(T, cursor, endptr);
        }

        int base_end = -1;
        bool named_base = false;
        bool base_ok = ParserDecls::PrimitiveType(T, cursor, base_end) ||
                       ParserDecls::AutoType(T, cursor, base_end) ||
                       ParserDecls::TupleType(T, cursor, base_end);
        if(!base_ok)
        {
            base_ok = ParserDecls::TemplateType(T, cursor, base_end);
            named_base = base_ok;
        }
        if(!base_ok)
        {
            base_ok = ParserDecls::CustomType(T, cursor, base_end);
            named_base = base_ok;
        }
        if(!base_ok)
        {
            return false;
        }

        int pos = base_end + 1;
        if(named_base && ParserStatement::Is(T, pos, LexerIds::LEFT_PAREN))
        {
            int value_end = -1;
            if(!ParserExpressions::ParseExprList(*this, T, pos + 1, LexerIds::RIGHT_PAREN, 1, value_end))
                return false;
            pos = value_end + 1;
        }
        while(true)
        {
            int suffix_end = -1;
            if(ParserDecls::PointerType(T, pos, suffix_end) ||
               ParserDecls::ReferenceType(T, pos, suffix_end) ||
               ParserDecls::ArrayType(T, pos, suffix_end))
            {
                pos = suffix_end + 1;
            }
            else
            {
                break;
            }
        }

        endptr = pos - 1;
        return true;
    }

    bool ParserDecls::PrimitiveType(const Tokens& T, int cursor, int& endptr)
    {
        //char | byte | short | ushort | int | uint | long | ulong | float | double | boolean | void
        //^
        if(!ParserTypes::IsPrimitive(T, cursor))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::CustomType(const Tokens& T, int cursor, int& endptr)
    {
        //Name | Namespace::Name
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::UNKNOWN))
        {
            return false;
        }

        bool sucess = false;
        ParserDecls::GetNamespaceFront(T, cursor, endptr, sucess);
        return sucess;
    }

    bool ParserDecls::TemplateType(const Tokens& T, int cursor, int& endptr)
    {
        //Name<TYPE, ...>
        //^
        int name_end = -1;
        if(!ParserDecls::CustomType(T, cursor, name_end))
        {
            return false;
        }

        return ParserTypes::ParseTypeArgs(*this, T, name_end + 1, endptr);
    }

    bool ParserDecls::TupleType(const Tokens& T, int cursor, int& endptr)
    {
        //tuple | tuple<TYPE, ...>
        //^
        // promise<TYPE> always carries its type argument.
        if(ParserStatement::Is(T, cursor, LexerIds::PROMISE))
        {
            if(!ParserStatement::Is(T, cursor + 1, LexerIds::OP_LESS))
            {
                return false;
            }
            return ParserTypes::ParseTypeArgs(*this, T, cursor + 1, endptr);
        }

        if(!ParserStatement::Is(T, cursor, LexerIds::TUPLE))
        {
            return false;
        }

        if(!ParserStatement::Is(T, cursor + 1, LexerIds::OP_LESS))
        {
            endptr = cursor;
            return true;
        }

        return ParserTypes::ParseTypeArgs(*this, T, cursor + 1, endptr);
    }

    bool ParserDecls::PointerType(const Tokens& T, int cursor, int& endptr)
    {
        //TYPE *
        //      ^
        if(!ParserTypes::IsPointerOp(T, cursor))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::ReferenceType(const Tokens& T, int cursor, int& endptr)
    {
        //TYPE &
        //      ^
        if(!ParserTypes::IsReferenceOp(T, cursor))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::ArrayType(const Tokens& T, int cursor, int& endptr)
    {
        //TYPE []
        //      ^
        if(!ParserStatement::Is(T, cursor, LexerIds::LEFT_BRACKET) || !ParserStatement::Is(T, cursor + 1, LexerIds::RIGHT_BRACKET))
        {
            return false;
        }

        endptr = cursor + 1;
        return true;
    }

    bool ParserDecls::ConstType(const Tokens& T, int cursor, int& endptr)
    {
        //const TYPE
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::CONST))
        {
            return false;
        }

        return ParserDecls::Type(T, cursor + 1, endptr);
    }

    bool ParserDecls::RootType(const Tokens& T, int cursor, int& endptr)
    {
        //root Name | root Name<TYPE, ...>
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::ROOT))
        {
            return false;
        }

        return ParserDecls::TemplateType(T, cursor + 1, endptr) || ParserDecls::CustomType(T, cursor + 1, endptr);
    }

    bool ParserDecls::AutoType(const Tokens& T, int cursor, int& endptr)
    {
        //auto
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::AUTO))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }
}
