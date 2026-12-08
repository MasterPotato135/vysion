#ifndef LEX_EXPRESSIONS_HPP
#define LEX_EXPRESSIONS_HPP

#include <parser/statement.hpp>

namespace vysionc
{
    struct ParserExpressions
    {
        static bool IsName(const Tokens& T, int index);
        static bool IsMemberName(const Tokens& T, int index);
        static bool IsLiteral(const Tokens& T, int index);
        static bool IsMemberAccess(const Tokens& T, int index);
        static bool IsBinaryOp(const Tokens& T, int index);
        static bool IsUnaryOp(const Tokens& T, int index);
        static bool IsAssignOp(const Tokens& T, int index);
        static bool ParseExprList(ParserDecls& parser, const Tokens& T, int cursor, LexerIds close, int min_items, int& endptr);
    };
}

#endif