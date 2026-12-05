#ifndef LEX_PARSER_TYPES_HPP
#define LEX_PARSER_TYPES_HPP

#include <parser/expressions.hpp>

namespace vysionc
{
    struct ParserTypes
    {
        static bool IsPrimitive(const Tokens& T, int index);
        static bool IsPointerOp(const Tokens& T, int index);
        static bool IsReferenceOp(const Tokens& T, int index);
        static bool ParseTypeArgs(ParserDecls& parser, const Tokens& T, int cursor, int& endptr);
    };
}

#endif