/*
======================================
file /vysionc/lexer_tables.cpp


Description:
    Implements the static lexical tables
    used by the Vysion compiler.

    Initializes the keyword and symbol mappings
    required by the lexer to identify and classify
    source code tokens.


======================================
*/

#include <lexer/lexer_tables.hpp>

//main decl
namespace vysionc 
{
    bool LexerTables::ItemStarts(const std::string& s)
    {
        for(const auto& item : Table)
        {
            // Operators may be multi-character (e.g. '=' -> '=='), so a
            // partial operator is a prefix of a table entry.
            if(item.f == Format::OPERATOR)
            {
                if(item.lex.size() >= s.size() && item.lex.compare(0, s.size(), s) == 0)
                    return true;
                continue;
            }

            if(item.f != Format::KEYWORD)
                continue;

            if(s.size() < item.lex.size())
                continue;

            if(s.compare(0, item.lex.size(), item.lex) != 0)
                continue;

            if(s.size() == item.lex.size())
                return true;

            char next = s[item.lex.size()];

            if(!std::isalnum(static_cast<unsigned char>(next)) && next != '_')
                return true;
        }

        return false;
    }
    LexerTables::LexerTables() = default;
    LexerTables::~LexerTables() = default;
    std::vector<Token> LexerTables::Table =
    {
        // Access modifiers
        {"public", LexerIds::PUBLIC, Format::KEYWORD},
        {"private", LexerIds::PRIVATE, Format::KEYWORD},
        {"protected", LexerIds::PROTECTED, Format::KEYWORD},
        {"friend", LexerIds::FRIEND, Format::KEYWORD},

        // Class and type declarations
        {"class", LexerIds::CLASS, Format::KEYWORD},
        {"struct", LexerIds::STRUCT, Format::KEYWORD},
        {"interface", LexerIds::INTERFACE, Format::KEYWORD},
        {"enum", LexerIds::ENUM, Format::KEYWORD},
        {"union", LexerIds::UNION, Format::KEYWORD},
        {"template", LexerIds::TEMPLATE, Format::KEYWORD},
        {"typedef", LexerIds::TYPEDEF, Format::KEYWORD},
        {"unique", LexerIds::UNIQUE, Format::KEYWORD},
        {"partial", LexerIds::PARTIAL, Format::KEYWORD},
        {"sealed", LexerIds::SEALED, Format::KEYWORD},

        // Namespaces and modules
        {"namespace", LexerIds::NAMESPACE, Format::KEYWORD},
        {"import", LexerIds::IMPORT, Format::KEYWORD},
        {"require", LexerIds::REQUIRE, Format::KEYWORD},
        {"module", LexerIds::MODULE, Format::KEYWORD},

        // Primitive types
        {"char", LexerIds::CHAR, Format::KEYWORD},
        {"byte", LexerIds::BYTE, Format::KEYWORD},
        {"short", LexerIds::SHORT, Format::KEYWORD},
        {"ushort", LexerIds::USHORT, Format::KEYWORD},
        {"int", LexerIds::INT, Format::KEYWORD},
        {"uint", LexerIds::UINT, Format::KEYWORD},
        {"long", LexerIds::LONG, Format::KEYWORD},
        {"ulong", LexerIds::ULONG, Format::KEYWORD},
        {"float", LexerIds::FLOAT, Format::KEYWORD},
        {"double", LexerIds::DOUBLE, Format::KEYWORD},
        {"boolean", LexerIds::BOOLEAN, Format::KEYWORD},
        {"void", LexerIds::VOID, Format::KEYWORD},
        {"auto", LexerIds::AUTO, Format::KEYWORD},
        {"root", LexerIds::ROOT, Format::KEYWORD},
        {"tuple", LexerIds::TUPLE, Format::KEYWORD},

        // Type qualifiers and modifiers
        {"const", LexerIds::CONST, Format::KEYWORD},
        {"volatile", LexerIds::VOLATILE, Format::KEYWORD},
        {"mut", LexerIds::MUT, Format::KEYWORD},
        {"static", LexerIds::STATIC, Format::KEYWORD},
        {"inline", LexerIds::INLINE, Format::KEYWORD},
        {"virtual", LexerIds::VIRTUAL, Format::KEYWORD},
        {"override", LexerIds::OVERRIDE, Format::KEYWORD},
        {"final", LexerIds::FINAL, Format::KEYWORD},
        {"async", LexerIds::ASYNC, Format::KEYWORD},
        {"await", LexerIds::AWAIT, Format::KEYWORD},
        {"sync", LexerIds::SYNC, Format::KEYWORD},

        // Functions and methods
        {"main", LexerIds::MAIN, Format::KEYWORD},
        {"return", LexerIds::RETURN, Format::KEYWORD},
        {"overload", LexerIds::OVERLOAD, Format::KEYWORD},
        {"yield", LexerIds::YIELD, Format::KEYWORD},
        {"promise", LexerIds::PROMISE, Format::KEYWORD},

        // Object-oriented features
        {"new", LexerIds::NEW, Format::KEYWORD},
        {"this", LexerIds::THIS, Format::KEYWORD},
        {"typeid", LexerIds::TYPEID, Format::KEYWORD},

        // Control flow
        {"if", LexerIds::IF, Format::KEYWORD},
        {"else", LexerIds::ELSE, Format::KEYWORD},
        {"elseif", LexerIds::ELSEIF, Format::KEYWORD},
        {"for", LexerIds::FOR, Format::KEYWORD},
        {"while", LexerIds::WHILE, Format::KEYWORD},
        {"in", LexerIds::IN, Format::KEYWORD},
        {"match", LexerIds::MATCH, Format::KEYWORD},
        {"case", LexerIds::CASE, Format::KEYWORD},

        // Compile-time constructs
        {"if const", LexerIds::IF_CONST, Format::KEYWORD},
        {"if inline", LexerIds::IF_INLINE, Format::KEYWORD},
        {"endinline", LexerIds::ENDINLINE, Format::KEYWORD},
        {"sizeof", LexerIds::SIZEOF, Format::KEYWORD},

        // Memory and type operations
        {"nullptr_t", LexerIds::NULLPTR_T, Format::KEYWORD},
        {"root_cast", LexerIds::ROOT_CAST, Format::KEYWORD},
        {"loss_cast", LexerIds::LOSS_CAST, Format::KEYWORD},
        {"reinterpret", LexerIds::REINTERPRET, Format::KEYWORD},
        {"cast", LexerIds::CAST, Format::KEYWORD},
        {"unionid", LexerIds::UNIONID, Format::KEYWORD},

        // Variadic arguments and formatting
        {"format", LexerIds::FORMAT, Format::KEYWORD},
        {"vargs", LexerIds::VARGS, Format::KEYWORD},
        {"pull", LexerIds::PULL, Format::KEYWORD},
        {"push", LexerIds::PUSH, Format::KEYWORD},

        // Async and synchronization
        {"writing", LexerIds::WRITING, Format::KEYWORD},
        {"write", LexerIds::WRITE, Format::KEYWORD},
        {"update", LexerIds::UPDATE, Format::KEYWORD},
        {"back", LexerIds::BACK, Format::KEYWORD},

        // Special values
        // Boolean literals: the Vysion spelling (True/False) and the lowercase spelling used in regras.txt.
        {"True", LexerIds::TRUE, Format::KEYWORD},
        {"False", LexerIds::FALSE, Format::KEYWORD},
        {"true", LexerIds::TRUE, Format::KEYWORD},
        {"false", LexerIds::FALSE, Format::KEYWORD},
        {"Null", LexerIds::NULL_LITERAL, Format::KEYWORD},
        {"default", LexerIds::DEFAULT, Format::KEYWORD},

        // Built-in identifiers
        {"exception", LexerIds::EXCEPTION, Format::KEYWORD},

        // Operators
        {"=", LexerIds::OP_ASSIGN, Format::OPERATOR},
        {"+", LexerIds::OP_ADD, Format::OPERATOR},
        {"-", LexerIds::OP_SUB, Format::OPERATOR},
        {"*", LexerIds::OP_MUL, Format::OPERATOR},
        {"/", LexerIds::OP_DIV, Format::OPERATOR},
        {"%", LexerIds::OP_MOD, Format::OPERATOR},

        {"+=", LexerIds::OP_ADD_ASSIGN, Format::OPERATOR},
        {"-=", LexerIds::OP_SUB_ASSIGN, Format::OPERATOR},
        {"*=", LexerIds::OP_MUL_ASSIGN, Format::OPERATOR},
        {"/=", LexerIds::OP_DIV_ASSIGN, Format::OPERATOR},

        {"==", LexerIds::OP_EQUAL, Format::OPERATOR},
        {"!=", LexerIds::OP_NOT_EQUAL, Format::OPERATOR},
        {"<", LexerIds::OP_LESS, Format::OPERATOR},
        {">", LexerIds::OP_GREATER, Format::OPERATOR},
        {"<=", LexerIds::OP_LESS_EQUAL, Format::OPERATOR},
        {">=", LexerIds::OP_GREATER_EQUAL, Format::OPERATOR},

        {"&&", LexerIds::OP_LOGICAL_AND, Format::OPERATOR},
        {"||", LexerIds::OP_LOGICAL_OR, Format::OPERATOR},
        {"!", LexerIds::OP_LOGICAL_NOT, Format::OPERATOR},

        {"&", LexerIds::OP_BITWISE_AND, Format::OPERATOR},
        {"|", LexerIds::OP_BITWISE_OR, Format::OPERATOR},
        {"^", LexerIds::OP_BITWISE_XOR, Format::OPERATOR},
        {"~", LexerIds::OP_BITWISE_NOT, Format::OPERATOR},

        {"++", LexerIds::OP_INCREMENT, Format::OPERATOR},
        {"--", LexerIds::OP_DECREMENT, Format::OPERATOR},

        {"&", LexerIds::OP_REFERENCE, Format::OPERATOR},
        {"*", LexerIds::OP_POINTER, Format::OPERATOR},

        {"&=", LexerIds::OP_NULL_CHECK, Format::OPERATOR},
        {"&!=", LexerIds::OP_NULL_ASSIGN, Format::OPERATOR},

        {"<<", LexerIds::OP_SHIFT_LEFT, Format::OPERATOR},
        {">>", LexerIds::OP_SHIFT_RIGHT, Format::OPERATOR},

        {"::", LexerIds::OP_SCOPE, Format::OPERATOR},
        {".", LexerIds::OP_MEMBER_ACCESS, Format::OPERATOR},
        {"->", LexerIds::OP_ARROW, Format::OPERATOR},
        {"=>", LexerIds::OP_FAT_ARROW, Format::OPERATOR},

        {"...", LexerIds::OP_ELLIPSIS, Format::OPERATOR},
        {"..", LexerIds::OP_RANGE, Format::OPERATOR},

        // Delimiters
        {"(", LexerIds::LEFT_PAREN, Format::OPERATOR},
        {")", LexerIds::RIGHT_PAREN, Format::OPERATOR},
        {"{", LexerIds::LEFT_BRACE, Format::OPERATOR},
        {"}", LexerIds::RIGHT_BRACE, Format::OPERATOR},
        {"[", LexerIds::LEFT_BRACKET, Format::OPERATOR},
        {"]", LexerIds::RIGHT_BRACKET, Format::OPERATOR},

        {";", LexerIds::SEMICOLON, Format::OPERATOR},
        {":", LexerIds::COLON, Format::OPERATOR},
        {",", LexerIds::COMMA, Format::OPERATOR},
        {".", LexerIds::DOT, Format::OPERATOR},
        {"?", LexerIds::QUESTION_MARK, Format::OPERATOR},

        // Comments
        {"//", LexerIds::COMMENT_SINGLE_LINE, Format::OPERATOR},
        {"/*", LexerIds::COMMENT_MULTI_LINE, Format::OPERATOR}
    };
}