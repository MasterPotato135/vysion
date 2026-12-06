#ifndef LEX_STATEMENT_HPP
#define LEX_STATEMENT_HPP

#include <string>
#include <parser/decls.hpp>

namespace vysionc
{
    struct ParserStatement
    {
        static bool Is(const Tokens& T, int index, LexerIds id);
        static bool IsWord(const Tokens& T, int index, const std::string& word);
        static bool IsAccess(const Tokens& T, int index);
        static bool ParseTypedName(ParserDecls& parser, const Tokens& T, int cursor, int& endptr);

        // TYPE NAME for function declarations: besides identifiers, the name may be the reserved `main`
        // (Entry Point). Variables and fields cannot be called main.
        static bool ParseFunctionHead(ParserDecls& parser, const Tokens& T, int cursor, int& endptr);
        static bool ParseInitializer(ParserDecls& parser, const Tokens& T, int cursor, int& endptr);
        static bool ParseBaseList(ParserDecls& parser, const Tokens& T, int cursor, int& endptr);
        static bool ParseCondition(ParserDecls& parser, const Tokens& T, int cursor, int& endptr);
        static bool ParseIfChain(ParserDecls& parser, const Tokens& T, int cursor, int& endptr);
        static bool ParseExprStatement(ParserDecls& parser, const Tokens& T, int cursor, int& endptr);
        static bool ParseOptionalExprStatement(ParserDecls& parser, const Tokens& T, int cursor, int& endptr);
    };
}

#endif
