/*
    NODE,
    NAMESPACE_ACCESS,
*/

#include <ast/ast_funcs.hpp>
#include <parser/parserTypes.hpp>

namespace vysionc
{
    std::unique_ptr<nodes::node> Ast_func::Transform_Namespace_Access()
    {
        auto access = Read_Namespace_Access();
        if(!access)
        {
            return nullptr;
        }
        return access;
    }
}
