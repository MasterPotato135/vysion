#include <parser/expressions.hpp>

namespace vysionc
{
    bool ParserExpressions::IsName(const Tokens& T, int index)
    {
        return ParserStatement::Is(T, index, LexerIds::UNKNOWN) || ParserStatement::Is(T, index, LexerIds::YIELD);
    }

    bool ParserExpressions::IsMemberName(const Tokens& T, int index)
    {
        return IsName(T, index) || ParserStatement::Is(T, index, LexerIds::BACK) ||
               ParserStatement::Is(T, index, LexerIds::UPDATE);
    }

    bool ParserExpressions::IsLiteral(const Tokens& T, int index)
    {
        return ParserStatement::Is(T, index, LexerIds::INTEGER_LITERAL) ||
               ParserStatement::Is(T, index, LexerIds::FLOAT_LITERAL) ||
               ParserStatement::Is(T, index, LexerIds::CHARACTER_LITERAL) ||
               ParserStatement::Is(T, index, LexerIds::STRING_LITERAL) ||
               ParserStatement::Is(T, index, LexerIds::BOOLEAN_LITERAL) ||
               ParserStatement::Is(T, index, LexerIds::NULL_LITERAL) ||
               ParserStatement::Is(T, index, LexerIds::NULLPTR_T) ||
               ParserStatement::Is(T, index, LexerIds::FORMAT_STRING) ||
               ParserStatement::Is(T, index, LexerIds::TRUE) ||
               ParserStatement::Is(T, index, LexerIds::FALSE);
    }

    bool ParserExpressions::IsMemberAccess(const Tokens& T, int index)
    {
        return ParserStatement::Is(T, index, LexerIds::DOT) ||
               ParserStatement::Is(T, index, LexerIds::OP_MEMBER_ACCESS);
    }

    bool ParserExpressions::IsBinaryOp(const Tokens& T, int index)
    {
        return ParserStatement::Is(T, index, LexerIds::OP_ADD) || ParserStatement::Is(T, index, LexerIds::OP_SUB) ||
               ParserStatement::Is(T, index, LexerIds::OP_MUL) || ParserStatement::Is(T, index, LexerIds::OP_DIV) ||
               ParserStatement::Is(T, index, LexerIds::OP_MOD) ||
               ParserStatement::Is(T, index, LexerIds::OP_EQUAL) || ParserStatement::Is(T, index, LexerIds::OP_NOT_EQUAL) ||
               ParserStatement::Is(T, index, LexerIds::OP_LESS) || ParserStatement::Is(T, index, LexerIds::OP_GREATER) ||
               ParserStatement::Is(T, index, LexerIds::OP_LESS_EQUAL) || ParserStatement::Is(T, index, LexerIds::OP_GREATER_EQUAL) ||
               ParserStatement::Is(T, index, LexerIds::OP_LOGICAL_AND) || ParserStatement::Is(T, index, LexerIds::OP_LOGICAL_OR) ||
               ParserStatement::Is(T, index, LexerIds::OP_BITWISE_AND) || ParserStatement::Is(T, index, LexerIds::OP_BITWISE_OR) ||
               ParserStatement::Is(T, index, LexerIds::OP_BITWISE_XOR) ||
               ParserStatement::Is(T, index, LexerIds::OP_SHIFT_LEFT) || ParserStatement::Is(T, index, LexerIds::OP_SHIFT_RIGHT) ||
               ParserStatement::Is(T, index, LexerIds::OP_NULL_CHECK) || ParserStatement::Is(T, index, LexerIds::OP_NULL_ASSIGN) ||
               ParserStatement::Is(T, index, LexerIds::OP_RANGE);
    }

    bool ParserExpressions::IsUnaryOp(const Tokens& T, int index)
    {
        return ParserStatement::Is(T, index, LexerIds::OP_ADD) || ParserStatement::Is(T, index, LexerIds::OP_SUB) ||
               ParserStatement::Is(T, index, LexerIds::OP_MUL) || ParserStatement::Is(T, index, LexerIds::OP_POINTER) ||
               ParserStatement::Is(T, index, LexerIds::OP_REFERENCE) || ParserStatement::Is(T, index, LexerIds::OP_BITWISE_AND) ||
               ParserStatement::Is(T, index, LexerIds::OP_LOGICAL_NOT) || ParserStatement::Is(T, index, LexerIds::OP_BITWISE_NOT) ||
               ParserStatement::Is(T, index, LexerIds::OP_INCREMENT) || ParserStatement::Is(T, index, LexerIds::OP_DECREMENT);
    }

    bool ParserExpressions::IsAssignOp(const Tokens& T, int index)
    {
        if(ParserStatement::Is(T, index, LexerIds::OP_ASSIGN))
        {
            return !ParserStatement::Is(T, index + 1, LexerIds::OP_GREATER);
        }

        return ParserStatement::Is(T, index, LexerIds::OP_ADD_ASSIGN) || ParserStatement::Is(T, index, LexerIds::OP_SUB_ASSIGN) ||
               ParserStatement::Is(T, index, LexerIds::OP_MUL_ASSIGN) || ParserStatement::Is(T, index, LexerIds::OP_DIV_ASSIGN);
    }

    bool ParserExpressions::ParseExprList(ParserDecls& parser, const Tokens& T, int cursor, LexerIds close, int min_items, int& endptr)
    {
        //EXPR, EXPR, ... )
        //^
        int pos = cursor;
        int count = 0;

        while(!ParserStatement::Is(T, pos, close))
        {
            int item_end = -1;
            if(!parser.Expression(T, pos, item_end))
            {
                return false;
            }

            count++;
            pos = item_end + 1;
            if(!ParserStatement::Is(T, pos, LexerIds::COMMA))
            {
                break;
            }
            pos++;
            if(ParserStatement::Is(T, pos, close))
            {
                return false;
            }
        }

        if(count < min_items || !ParserStatement::Is(T, pos, close))
        {
            return false;
        }

        endptr = pos;
        return true;
    }
}

namespace vysionc
{
    bool ParserDecls::Expression(const Tokens& T, int cursor, int& endptr)
    {
        //EXPR
        //^
        return ParserDecls::AssignmentExpr(T, cursor, endptr);
    }

    bool ParserDecls::ValueExpr(const Tokens& T, int cursor, int& endptr)
    {
        //literal | name | this | base
        //^
        if(ParserExpressions::IsLiteral(T, cursor) || ParserExpressions::IsName(T, cursor) ||
           ParserStatement::Is(T, cursor, LexerIds::THIS) || ParserStatement::Is(T, cursor, LexerIds::BASE))
        {
            endptr = cursor;
            return true;
        }

        return false;
    }

    bool ParserDecls::AssignmentExpr(const Tokens& T, int cursor, int& endptr)
    {
        //TARGET = EXPR
        //^
        int target_end = -1;
        if(!ParserDecls::BinaryExpr(T, cursor, target_end))
        {
            return false;
        }

        int op = target_end + 1;
        if(!ParserExpressions::IsAssignOp(T, op))
        {
            endptr = target_end;
            return true;
        }

        return ParserDecls::AssignmentExpr(T, op + 1, endptr);
    }

    bool ParserDecls::BinaryExpr(const Tokens& T, int cursor, int& endptr)
    {
        //UNARY OP UNARY OP ...
        //^
        int pos = -1;
        if(!ParserDecls::UnaryExpr(T, cursor, pos))
        {
            return false;
        }

        int next = pos + 1;
        while(ParserExpressions::IsBinaryOp(T, next))
        {
            int operand_end = -1;
            if(!ParserDecls::UnaryExpr(T, next + 1, operand_end))
            {
                return false;
            }
            next = operand_end + 1;
        }

        endptr = next - 1;
        return true;
    }

    bool ParserDecls::UnaryExpr(const Tokens& T, int cursor, int& endptr)
    {
        //OP UNARY
        //^
        if(ParserExpressions::IsUnaryOp(T, cursor))
        {
            return ParserDecls::UnaryExpr(T, cursor + 1, endptr);
        }

        return ParserDecls::PostfixExpr(T, cursor, endptr);
    }

    bool ParserDecls::PostfixExpr(const Tokens& T, int cursor, int& endptr)
    {
        //PRIMARY [CALL | .MEMBER | [INDEX] | ++ | --]...
        //^
        int primary_end = -1;
        if(!ParserDecls::PrimaryExpr(T, cursor, primary_end))
        {
            return false;
        }

        int next = primary_end + 1;
        while(true)
        {
            int part_end = -1;
            if(ParserStatement::Is(T, next, LexerIds::LEFT_PAREN))
            {
                if(!ParserDecls::CallExpr(T, next, part_end))
                {
                    return false;
                }
            }
            else if(ParserExpressions::IsMemberAccess(T, next))
            {
                if(!ParserDecls::MemberExpr(T, next, part_end))
                {
                    return false;
                }
            }
            else if(ParserStatement::Is(T, next, LexerIds::LEFT_BRACKET))
            {
                if(!ParserDecls::IndexExpr(T, next, part_end))
                {
                    return false;
                }
            }
            else if(ParserStatement::Is(T, next, LexerIds::OP_INCREMENT) || ParserStatement::Is(T, next, LexerIds::OP_DECREMENT))
            {
                part_end = next;
            }
            else
            {
                break;
            }

            next = part_end + 1;
        }

        endptr = next - 1;
        return true;
    }

    bool ParserDecls::PrimaryExpr(const Tokens& T, int cursor, int& endptr)
    {
        //LAMBDA | NEW | ( EXPR [, EXPR ...] ) | VALUE
        //^
        if(ParserDecls::LambdaExpr(T, cursor, endptr))
        {
            return true;
        }
        if(ParserDecls::NewExpr(T, cursor, endptr))
        {
            return true;
        }
        if(ParserStatement::Is(T, cursor, LexerIds::LEFT_PAREN))
        {
            return ParserExpressions::ParseExprList(*this, T, cursor + 1, LexerIds::RIGHT_PAREN, 1, endptr);
        }

        return ParserDecls::ValueExpr(T, cursor, endptr);
    }

    bool ParserDecls::CallExpr(const Tokens& T, int cursor, int& endptr)
    {
        //( [EXPR, ...] )
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::LEFT_PAREN))
        {
            return false;
        }

        return ParserExpressions::ParseExprList(*this, T, cursor + 1, LexerIds::RIGHT_PAREN, 0, endptr);
    }

    bool ParserDecls::MemberExpr(const Tokens& T, int cursor, int& endptr)
    {
        //. NAME
        //^
        if(!ParserExpressions::IsMemberAccess(T, cursor) || !ParserExpressions::IsMemberName(T, cursor + 1))
        {
            return false;
        }

        endptr = cursor + 1;
        return true;
    }

    bool ParserDecls::IndexExpr(const Tokens& T, int cursor, int& endptr)
    {
        //[ EXPR ]
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::LEFT_BRACKET))
        {
            return false;
        }

        int expr_end = -1;
        if(!ParserDecls::Expression(T, cursor + 1, expr_end))
        {
            return false;
        }
        if(!ParserStatement::Is(T, expr_end + 1, LexerIds::RIGHT_BRACKET))
        {
            return false;
        }

        endptr = expr_end + 1;
        return true;
    }

    bool ParserDecls::NewExpr(const Tokens& T, int cursor, int& endptr)
    {
        //new [const] TYPE [ [auto] | [EXPR] ] ( [EXPR, ...] )
        //new [const] TYPE [ [auto] | [EXPR] ] LITERAL
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::NEW))
        {
            return false;
        }

        int pos = cursor + 1;
        if(ParserStatement::Is(T, pos, LexerIds::CONST))
        {
            pos++;
        }

        int type_end = -1;
        if(!ParserDecls::ValidTypeFront(T, pos, type_end))
        {
            return false;
        }

        pos = type_end + 1;
        bool has_array = false;
        if(ParserStatement::Is(T, pos, LexerIds::LEFT_BRACKET))
        {
            has_array = true;
            if(ParserStatement::Is(T, pos + 1, LexerIds::AUTO))
            {
                if(!ParserStatement::Is(T, pos + 2, LexerIds::RIGHT_BRACKET))
                {
                    return false;
                }
                pos += 3;
            }
            else
            {
                int size_end = -1;
                if(!ParserDecls::Expression(T, pos + 1, size_end))
                {
                    return false;
                }
                if(!ParserStatement::Is(T, size_end + 1, LexerIds::RIGHT_BRACKET))
                {
                    return false;
                }
                pos = size_end + 2;
            }
        }

        if(ParserStatement::Is(T, pos, LexerIds::LEFT_PAREN))
        {
            return ParserExpressions::ParseExprList(*this, T, pos + 1, LexerIds::RIGHT_PAREN, 0, endptr);
        }
        if(ParserExpressions::IsLiteral(T, pos))
        {
            endptr = pos;
            return true;
        }
        if(has_array)
        {
            endptr = pos - 1;
            return true;
        }

        return false;
    }

    bool ParserDecls::TupleExpr(const Tokens& T, int cursor, int& endptr)
    {
        //( EXPR, EXPR [, EXPR ...] )
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::LEFT_PAREN))
        {
            return false;
        }

        return ParserExpressions::ParseExprList(*this, T, cursor + 1, LexerIds::RIGHT_PAREN, 2, endptr);
    }

    bool ParserDecls::TupleDecl(const Tokens& T, int cursor, int& endptr)
    {
        //( [TYPE] NAME, [TYPE] NAME ... )
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::LEFT_PAREN))
        {
            return false;
        }

        int pos = cursor + 1;
        while(true)
        {
            int name_end = -1;
            if(!ParserStatement::ParseTypedName(*this, T, pos, name_end))
            {
                if(!ParserExpressions::IsName(T, pos))
                {
                    return false;
                }
                name_end = pos;
            }

            pos = name_end + 1;
            if(!ParserStatement::Is(T, pos, LexerIds::COMMA))
            {
                break;
            }
            pos++;
        }

        if(!ParserStatement::Is(T, pos, LexerIds::RIGHT_PAREN))
        {
            return false;
        }

        endptr = pos;
        return true;
    }

    bool ParserDecls::LambdaExpr(const Tokens& T, int cursor, int& endptr)
    {
        //(ARGS) => BLOCK
        //(ARGS) => EXPR
        //^
        int args_end = -1;
        if(!ParserDecls::FunctionArgs(T, cursor, args_end))
        {
            return false;
        }
        if(!ParserStatement::Is(T, args_end + 1, LexerIds::OP_ASSIGN) || !ParserStatement::Is(T, args_end + 2, LexerIds::OP_GREATER))
        {
            return false;
        }

        int body_start = args_end + 3;
        return ParserDecls::Block(T, body_start, endptr) || ParserDecls::Expression(T, body_start, endptr);
    }
}
