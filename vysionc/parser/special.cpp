#include <parser/special.hpp>

namespace vysionc
{
    bool ParserSpecial::IsOverloadableOp(const Tokens& T, int index)
    {
        bool binary = ParserExpressions::IsBinaryOp(T, index) &&
                      !ParserStatement::Is(T, index, LexerIds::OP_NULL_CHECK) &&
                      !ParserStatement::Is(T, index, LexerIds::OP_NULL_ASSIGN) &&
                      !ParserStatement::Is(T, index, LexerIds::OP_RANGE);

        return binary || ParserStatement::Is(T, index, LexerIds::OP_ADD_ASSIGN) ||
               ParserStatement::Is(T, index, LexerIds::OP_SUB_ASSIGN) ||
               ParserStatement::Is(T, index, LexerIds::OP_MUL_ASSIGN) ||
               ParserStatement::Is(T, index, LexerIds::OP_DIV_ASSIGN);
    }

    bool ParserSpecial::ParseTypeOrExprArg(ParserDecls& parser, const Tokens& T, int cursor, int& endptr)
    {
        //( TYPE ) | ( EXPR )
        //^
        int type_end = -1;
        if(parser.Type(T, cursor + 1, type_end) && ParserStatement::Is(T, type_end + 1, LexerIds::RIGHT_PAREN))
        {
            endptr = type_end + 1;
            return true;
        }

        return ParserStatement::ParseCondition(parser, T, cursor, endptr);
    }

    bool ParserSpecial::ParseKeywordMember(ParserDecls& parser, const Tokens& T, int cursor, LexerIds keyword, int& endptr)
    {
        //KEYWORD FUNC
        //KEYWORD ~Name()
        //^
        if(!ParserStatement::Is(T, cursor, keyword))
        {
            return false;
        }

        if(parser.FuncDecl(T, cursor + 1, endptr))
        {
            return true;
        }

        return parser.DestructorDecl(T, cursor, endptr);
    }

    bool ParserSpecial::ParseSeparatedList(ParserDecls& parser, const Tokens& T, int cursor, ItemFn item, int& endptr)
    {
        //ITEM, ITEM, ITEM
        //^
        int pos = cursor;
        int last = -1;
        while(true)
        {
            int item_end = -1;
            if(!(parser.*item)(T, pos, item_end))
            {
                return false;
            }

            last = item_end;
            pos = item_end + 1;
            if(!ParserStatement::Is(T, pos, LexerIds::COMMA))
            {
                break;
            }
            pos++;
        }

        endptr = last;
        return true;
    }
}

namespace vysionc
{
    bool ParserDecls::CastExpr(const Tokens& T, int cursor, int& endptr)
    {
        //cast<TYPE>(EXPR) | root_cast<TYPE>(EXPR) | loss_cast<TYPE>(EXPR)
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::CAST) && !ParserStatement::Is(T, cursor, LexerIds::ROOT_CAST) &&
           !ParserStatement::Is(T, cursor, LexerIds::LOSS_CAST) && !ParserStatement::Is(T, cursor, LexerIds::REINTERPRET))
        {
            return false;
        }

        int args_end = -1;
        if(!ParserTypes::ParseTypeArgs(*this, T, cursor + 1, args_end))
        {
            return false;
        }

        return ParserStatement::ParseCondition(*this, T, args_end + 1, endptr);
    }

    bool ParserDecls::TypeidExpr(const Tokens& T, int cursor, int& endptr)
    {
        //typeid(TYPE) | typeid(EXPR)
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::TYPEID))
        {
            return false;
        }

        return ParserSpecial::ParseTypeOrExprArg(*this, T, cursor + 1, endptr);
    }

    bool ParserDecls::UnionidExpr(const Tokens& T, int cursor, int& endptr)
    {
        //unionid(EXPR)
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::UNIONID))
        {
            return false;
        }

        return ParserStatement::ParseCondition(*this, T, cursor + 1, endptr);
    }

    bool ParserDecls::SizeofExpr(const Tokens& T, int cursor, int& endptr)
    {
        //sizeof(TYPE) | sizeof(EXPR)
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::SIZEOF))
        {
            return false;
        }

        return ParserSpecial::ParseTypeOrExprArg(*this, T, cursor + 1, endptr);
    }

    bool ParserDecls::PromiseExpr(const Tokens& T, int cursor, int& endptr)
    {
        //promise<TYPE>
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::PROMISE))
        {
            return false;
        }

        return ParserTypes::ParseTypeArgs(*this, T, cursor + 1, endptr);
    }

    bool ParserDecls::AwaitExpr(const Tokens& T, int cursor, int& endptr)
    {
        //await POSTFIX
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::AWAIT))
        {
            return false;
        }

        return ParserDecls::PostfixExpr(T, cursor + 1, endptr);
    }

    bool ParserDecls::AsyncDecl(const Tokens& T, int cursor, int& endptr)
    {
        //async FUNC
        //^
        return ParserSpecial::ParseKeywordMember(*this, T, cursor, LexerIds::ASYNC, endptr);
    }

    bool ParserDecls::AsyncVarDecl(const Tokens& T, int cursor, int& endptr)
    {
        //async TYPE NAME [= EXPR] ;
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::ASYNC))
        {
            return false;
        }

        return ParserDecls::FieldDecl(T, cursor + 1, endptr);
    }

    bool ParserDecls::VolatileDecl(const Tokens& T, int cursor, int& endptr)
    {
        //volatile TYPE NAME = EXPR ;
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::VOLATILE))
        {
            return false;
        }

        return ParserDecls::VarDecl(T, cursor + 1, endptr);
    }

    bool ParserDecls::UniqueDecl(const Tokens& T, int cursor, int& endptr)
    {
        //unique typedef NAME = TYPE ;
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::UNIQUE))
        {
            return false;
        }

        return ParserDecls::TypedefDecl(T, cursor, endptr);
    }

    bool ParserDecls::PartialDecl(const Tokens& T, int cursor, int& endptr)
    {
        //partial class NAME { BODY }
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::PARTIAL))
        {
            return false;
        }

        return ParserDecls::ClassDecl(T, cursor, endptr);
    }

    bool ParserDecls::SealedDecl(const Tokens& T, int cursor, int& endptr)
    {
        //sealed class NAME { BODY }
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::SEALED))
        {
            return false;
        }

        return ParserDecls::ClassDecl(T, cursor, endptr);
    }

    bool ParserDecls::VirtualDecl(const Tokens& T, int cursor, int& endptr)
    {
        //virtual FUNC | virtual ~Name()
        //^
        return ParserSpecial::ParseKeywordMember(*this, T, cursor, LexerIds::VIRTUAL, endptr);
    }

    bool ParserDecls::OverrideDecl(const Tokens& T, int cursor, int& endptr)
    {
        //override FUNC | override ~Name()
        //^
        return ParserSpecial::ParseKeywordMember(*this, T, cursor, LexerIds::OVERRIDE, endptr);
    }

    bool ParserDecls::FinalDecl(const Tokens& T, int cursor, int& endptr)
    {
        //final FUNC | final ~Name()
        //^
        return ParserSpecial::ParseKeywordMember(*this, T, cursor, LexerIds::FINAL, endptr);
    }

    bool ParserDecls::OperatorDecl(const Tokens& T, int cursor, int& endptr)
    {
        //[TYPE] overload OP (ARGS) { BLOCK }
        //^
        int pos = cursor;
        if(ParserStatement::Is(T, pos, LexerIds::STATIC))
        {
            pos++;
        }
        int type_end = -1;
        if(!ParserStatement::Is(T, pos, LexerIds::OVERLOAD))
        {
            if(!ParserDecls::ValidTypeFront(T, pos, type_end))
            {
                return false;
            }
            pos = type_end + 1;
        }
        if(!ParserStatement::Is(T, pos, LexerIds::OVERLOAD))
        {
            return false;
        }

        int op_end = -1;
        if(!ParserDecls::OperatorOverload(T, pos + 1, op_end))
        {
            return false;
        }

        int args_end = -1;
        if(!ParserDecls::FunctionArgs(T, op_end + 1, args_end))
        {
            return false;
        }

        return ParserDecls::FunctionBody(T, args_end + 1, endptr);
    }

    bool ParserDecls::OperatorOverload(const Tokens& T, int cursor, int& endptr)
    {
        //OP
        //^
        if(!ParserSpecial::IsOverloadableOp(T, cursor))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::AssignmentOperator(const Tokens& T, int cursor, int& endptr)
    {
        //= | += | -= | *= | /=
        //^
        if(!ParserExpressions::IsAssignOp(T, cursor))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::BinaryOperator(const Tokens& T, int cursor, int& endptr)
    {
        //OP
        //^
        if(!ParserExpressions::IsBinaryOp(T, cursor))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::UnaryOperator(const Tokens& T, int cursor, int& endptr)
    {
        //OP
        //^
        if(!ParserExpressions::IsUnaryOp(T, cursor))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::Parameter(const Tokens& T, int cursor, int& endptr)
    {
        //[mut] TYPE NAME
        //^
        int pos = cursor;
        if(ParserStatement::Is(T, pos, LexerIds::MUT))
        {
            pos++;
        }

        return ParserStatement::ParseTypedName(*this, T, pos, endptr);
    }

    bool ParserDecls::ParameterList(const Tokens& T, int cursor, int& endptr)
    {
        //PARAM, PARAM, PARAM
        //^
        return ParserSpecial::ParseSeparatedList(*this, T, cursor, &ParserDecls::Parameter, endptr);
    }

    bool ParserDecls::Argument(const Tokens& T, int cursor, int& endptr)
    {
        //EXPR
        //^
        return ParserDecls::Expression(T, cursor, endptr);
    }

    bool ParserDecls::ArgumentList(const Tokens& T, int cursor, int& endptr)
    {
        //ARG, ARG, ARG
        //^
        return ParserSpecial::ParseSeparatedList(*this, T, cursor, &ParserDecls::Argument, endptr);
    }

    bool ParserDecls::Consume(const Tokens& T, int cursor, int& endptr)
    {
        //TOKEN
        //^
        if(cursor < 0 || cursor >= (int)T.size() || T[cursor].id == LexerIds::END_OF_FILE)
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::Expect(const Tokens& T, int cursor, int& endptr)
    {
        //;
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::SEMICOLON))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::Skip(const Tokens& T, int cursor, int& endptr)
    {
        //( ... )  [ ... ]  { ... }
        //^
        if(cursor < 0 || cursor >= (int)T.size())
        {
            return false;
        }

        LexerIds open = T[cursor].id;
        LexerIds close = LexerIds::UNKNOWN;
        if(open == LexerIds::LEFT_PAREN)
        {
            close = LexerIds::RIGHT_PAREN;
        }
        else if(open == LexerIds::LEFT_BRACKET)
        {
            close = LexerIds::RIGHT_BRACKET;
        }
        else if(open == LexerIds::LEFT_BRACE)
        {
            close = LexerIds::RIGHT_BRACE;
        }
        else
        {
            endptr = cursor;
            return true;
        }

        int depth = 0;
        for(int pos = cursor; pos < (int)T.size(); pos++)
        {
            if(T[pos].id == open)
            {
                depth++;
            }
            else if(T[pos].id == close)
            {
                depth--;
                if(depth == 0)
                {
                    endptr = pos;
                    return true;
                }
            }
        }

        return false;
    }
}