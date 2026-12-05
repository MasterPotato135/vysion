#include <sema/scope.hpp>

namespace vysionc
{
    Scope::Scope(ScopeKind kind, Scope* parent) : kind(kind), parent(parent)
    {
    }

    Symbol* Scope::Declare(std::unique_ptr<Symbol> symbol)
    {
        std::vector<Symbol*>& bucket = __Index[symbol->name];

        for(const Symbol* other : bucket)
        {
            bool overload = other->Is_Function() && symbol->Is_Function() &&
                            other->signature != symbol->signature;
            if(!overload)
            {
                return nullptr;
            }
        }

        Symbol* declared = symbol.get();
        bucket.push_back(declared);
        __Symbols.push_back(std::move(symbol));
        return declared;
    }

    std::vector<Symbol*> Scope::Find_Local(const std::string& name) const
    {
        auto found = __Index.find(name);
        if(found == __Index.end())
        {
            return {};
        }
        return found->second;
    }
}
