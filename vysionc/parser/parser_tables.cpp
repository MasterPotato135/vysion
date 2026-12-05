#include <parser/parser_tables.hpp>

namespace vysionc
{
    bool parserTables::isBinary[(int)LexerIds::OP_RANGE - (int)LexerIds::OP_ASSIGN] = {};
    bool parserTables::isLeftUnary[(int)LexerIds::OP_RANGE - (int)LexerIds::OP_ASSIGN] = {};
    bool parserTables::isRightUnary[(int)LexerIds::OP_RANGE - (int)LexerIds::OP_ASSIGN] = {};

    void parserTables::init_tables()
    {
        // Binary operators
        isBinary[(int)LexerIds::OP_ASSIGN - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_ADD - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_SUB - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_MUL - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_DIV - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_MOD - (int)LexerIds::OP_ASSIGN] = true;

        isBinary[(int)LexerIds::OP_ADD_ASSIGN - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_SUB_ASSIGN - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_MUL_ASSIGN - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_DIV_ASSIGN - (int)LexerIds::OP_ASSIGN] = true;

        isBinary[(int)LexerIds::OP_EQUAL - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_NOT_EQUAL - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_LESS - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_GREATER - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_LESS_EQUAL - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_GREATER_EQUAL - (int)LexerIds::OP_ASSIGN] = true;

        isBinary[(int)LexerIds::OP_LOGICAL_AND - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_LOGICAL_OR - (int)LexerIds::OP_ASSIGN] = true;

        isBinary[(int)LexerIds::OP_BITWISE_AND - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_BITWISE_OR - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_BITWISE_XOR - (int)LexerIds::OP_ASSIGN] = true;

        isBinary[(int)LexerIds::OP_SHIFT_LEFT - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_SHIFT_RIGHT - (int)LexerIds::OP_ASSIGN] = true;

        isBinary[(int)LexerIds::OP_NULL_CHECK - (int)LexerIds::OP_ASSIGN] = true;
        isBinary[(int)LexerIds::OP_NULL_ASSIGN - (int)LexerIds::OP_ASSIGN] = true;

        // Left unary operators
        isLeftUnary[(int)LexerIds::OP_LOGICAL_NOT - (int)LexerIds::OP_ASSIGN] = true;
        isLeftUnary[(int)LexerIds::OP_BITWISE_NOT - (int)LexerIds::OP_ASSIGN] = true;
        isLeftUnary[(int)LexerIds::OP_INCREMENT - (int)LexerIds::OP_ASSIGN] = true;
        isLeftUnary[(int)LexerIds::OP_DECREMENT - (int)LexerIds::OP_ASSIGN] = true;

        // Right unary operators
        isRightUnary[(int)LexerIds::OP_INCREMENT - (int)LexerIds::OP_ASSIGN] = true;
        isRightUnary[(int)LexerIds::OP_DECREMENT - (int)LexerIds::OP_ASSIGN] = true;
    }
}