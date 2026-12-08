#include <sema/symbol.hpp>

namespace vysionc
{
    bool Symbol::Is_Namespace() const
    {
        return kind == vysionc::AstIds::NAMESPACE_DECL;
    }

    bool Symbol::Is_Type() const
    {
        return (body != nullptr || kind == vysionc::AstIds::UNION_DECL ||
                kind == vysionc::AstIds::INTERFACE_DECL || kind == vysionc::AstIds::TYPEDEF_DECL) &&
               !Is_Namespace();
    }

    bool Symbol::Is_Function() const
    {
        return kind == vysionc::AstIds::FUNC_DECL;
    }

    bool Symbol::Is_Variable() const
    {
        switch(kind)
        {
            case vysionc::AstIds::VAR_DECL:
            case vysionc::AstIds::FIELD_DECL:
            case vysionc::AstIds::PROPERTY_DECL:
            case vysionc::AstIds::PARAMETER:
                return true;
            default:
                return false;
        }
    }

    const nodes::FuncDecl* Symbol::Function() const
    {
        return Is_Function() ? static_cast<const nodes::FuncDecl*>(declaration) : nullptr;
    }

    const nodes::ClassDecl* Symbol::Class() const
    {
        if(kind == vysionc::AstIds::UNION_DECL || kind == vysionc::AstIds::INTERFACE_DECL ||
           kind == vysionc::AstIds::TYPEDEF_DECL)
        {
            return nullptr;
        }
        return Is_Type() ? static_cast<const nodes::ClassDecl*>(declaration) : nullptr;
    }
}
