#ifndef PARSER_HPP
#define PARSER_HPP
#include <lexer/lexer.hpp>
namespace vysionc
{
    struct parserTables 
    {
        static bool isBinary[(int)LexerIds::OP_RANGE - (int)LexerIds::OP_ASSIGN];
        static bool isLeftUnary[(int)LexerIds::OP_RANGE - (int)LexerIds::OP_ASSIGN];
        static bool isRightUnary[(int)LexerIds::OP_RANGE - (int)LexerIds::OP_ASSIGN];
        static void init_tables();

    };
}
#endif