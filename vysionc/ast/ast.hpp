#ifndef AST_HPP
#define AST_HPP

#include <ast/ast_funcs.hpp>

namespace vysionc
{
    struct Ast : Ast_func
    {
    public:
        Ast(Tokens& t);
        Ast();

        std::unique_ptr<nodes::node> program();
    };
}

#endif
