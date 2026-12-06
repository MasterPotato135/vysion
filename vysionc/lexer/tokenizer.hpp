/*
======================================
file /vysionc/tokenizer.hpp


Description:
    Defines the tokenizer component responsible
    for performing lexical analysis of Vysion
    source code.

    Provides the tokenizer structure, which
    processes source text, identifies lexemes,
    classifies tokens using the lexical tables,
    and stores their corresponding identifiers,
    formats, and source positions.

    Also provides the interface for converting
    source code into a sequence of tokens.


======================================
*/

#ifndef TOKENIZER_HPP
#define TOKENIZER_HPP
#include <lexer/lexer_tables.hpp>
namespace vysionc 
{
    struct tokenizer: public LexerTables 
    {
    protected:
        Token_out token(const std::string& str, int line, int col);
        Token_out Literal_Token(const std::string& str, int line, int col);
        std::vector<Token_out> __tokenizer(const std::string& content);
    public:    
        tokenizer();

        std::vector<Token_out> operator ()(const std::string& content);
    
    };  
}
#endif