#ifndef TOKENIZER_HPP
#define TOKENIZER_HPP
#include <lexer/lexer_tables.hpp>
namespace vysionc 
{
    struct tokenizer: public LexerTables 
    {
    protected:
        Token_out token(const std::string& str, int line, int col);
        std::vector<Token_out> __tokenizer(const std::string& content);
    public:    
        tokenizer();

        std::vector<Token_out> operator ()(const std::string& content);
    
    };  
}
#endif