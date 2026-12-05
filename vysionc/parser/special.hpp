#ifndef LEX_SPECIAL_HPP
#define LEX_SPECIAL_HPP

#include <parser/parserTypes.hpp>

namespace vysionc
{
    struct ParserSpecial
    {
        using ItemFn = bool (ParserDecls::*)(const Tokens& T, int cursor, int& endptr);

        static bool IsOverloadableOp(const Tokens& T, int index);
        static bool ParseTypeOrExprArg(ParserDecls& parser, const Tokens& T, int cursor, int& endptr);
        static bool ParseKeywordMember(ParserDecls& parser, const Tokens& T, int cursor, LexerIds keyword, int& endptr);
        static bool ParseSeparatedList(ParserDecls& parser, const Tokens& T, int cursor, ItemFn item, int& endptr);
    };
}

#endif