
/*
======================================
file /vysionc/lexer_tables.hpp


Description:
    Defines the fundamental lexical structures
    used by the Vysion compiler.

    Provides a centralized enumeration of language
    keywords, operators, delimiters, literal types,
    and special tokens.

    Also defines token classification formats
    and the Token structure used to store
    lexemes and their corresponding identifiers.


======================================
*/
#ifndef LEXER_TABLES_HPP
#define LEXER_TABLES_HPP
#include <vector>
#include <string>

namespace vysionc 
{
    enum class LexerIds 
    {
        // Access modifiers
        PUBLIC,
        PRIVATE,
        PROTECTED,
        FRIEND,

        // Class and type declarations
        CLASS,
        STRUCT,
        INTERFACE,
        ENUM,
        UNION,
        TEMPLATE,
        TYPEDEF,
        UNIQUE,
        PARTIAL,
        SEALED,

        // Namespaces and modules
        NAMESPACE,
        IMPORT,
        REQUIRE,
        MODULE,

        // Primitive types
        CHAR,
        BYTE,
        SHORT,
        USHORT,
        INT,
        UINT,
        LONG,
        ULONG,
        FLOAT,
        DOUBLE,
        BOOLEAN,
        VOID,
        AUTO,
        ROOT,
        TUPLE,

        // Type qualifiers and modifiers
        CONST,
        VOLATILE,
        MUT,
        STATIC,
        INLINE,
        VIRTUAL,
        OVERRIDE,
        FINAL,
        ASYNC,
        AWAIT,
        SYNC,

        // Functions and methods
        MAIN,
        RETURN,
        OVERLOAD,
        YIELD,
        PROMISE,

        // Object-oriented features
        NEW,
        THIS,
        TYPEID,

        // Control flow
        IF,
        ELSE,
        ELSEIF,
        FOR,
        WHILE,
        IN,
        MATCH,
        CASE,

        // Compile-time constructs
        IF_CONST,
        IF_INLINE,
        ENDINLINE,
        SIZEOF,

        // Memory and type operations
        NULLPTR_T,
        ROOT_CAST,
        LOSS_CAST,
        REINTERPRET,
        CAST,
        UNIONID,

        // Variadic arguments and formatting
        FORMAT,
        VARGS,
        PULL,
        PUSH,

        // Async and synchronization
        WRITING,
        WRITE,
        UPDATE,
        BACK,

        // Special values
        TRUE,
        FALSE,
        DEFAULT,

        // Built-in identifiers
        EXCEPTION,

        // Operators
        OP_ASSIGN,
        OP_ADD,
        OP_SUB,
        OP_MUL,
        OP_DIV,
        OP_MOD,

        OP_ADD_ASSIGN,
        OP_SUB_ASSIGN,
        OP_MUL_ASSIGN,
        OP_DIV_ASSIGN,

        OP_EQUAL,
        OP_NOT_EQUAL,
        OP_LESS,
        OP_GREATER,
        OP_LESS_EQUAL,
        OP_GREATER_EQUAL,

        OP_LOGICAL_AND,
        OP_LOGICAL_OR,
        OP_LOGICAL_NOT,

        OP_BITWISE_AND,
        OP_BITWISE_OR,
        OP_BITWISE_XOR,
        OP_BITWISE_NOT,

        OP_INCREMENT,
        OP_DECREMENT,

        OP_REFERENCE,
        OP_POINTER,

        OP_NULL_CHECK,
        OP_NULL_ASSIGN,

        OP_SHIFT_LEFT,
        OP_SHIFT_RIGHT,

        OP_SCOPE,
        OP_MEMBER_ACCESS,
        OP_ARROW,
        OP_FAT_ARROW,

        OP_ELLIPSIS,
        OP_RANGE,

        // Delimiters
        LEFT_PAREN,
        RIGHT_PAREN,
        LEFT_BRACE,
        RIGHT_BRACE,
        LEFT_BRACKET,
        RIGHT_BRACKET,

        SEMICOLON,
        COLON,
        COMMA,
        DOT,
        QUESTION_MARK,

        // Literal categories
        INTEGER_LITERAL,
        FLOAT_LITERAL,
        CHARACTER_LITERAL,
        STRING_LITERAL,
        BOOLEAN_LITERAL,
        NULL_LITERAL,

        // Identifier categories
        IDENTIFIER,

        // Comments
        COMMENT_SINGLE_LINE,
        COMMENT_MULTI_LINE,

        // Preprocessor / formatting tokens
        FORMAT_STRING,

        // Special tokens
        END_OF_FILE,
        UNKNOWN
    };
    enum class Format 
    {
        IDENTIFIER,     
        KEYWORD,
        OPERATOR,   
        
        LITERAL,

    };
    struct Token 
    {
        std::string lex;
        LexerIds id;
        Format f;
    };
    struct Token_out: Token 
    {
        int line;
        int col;
    };
    struct LexerTables
    {
        static std::vector<Token> Table;
        LexerTables();
        virtual ~LexerTables();

        bool ItemStarts(const std::string& s);
    };
    
}

#endif
