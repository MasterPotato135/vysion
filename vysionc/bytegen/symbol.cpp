#include <bytegen/symbol.hpp>

namespace vysionc
{
    namespace bytegen
    {
        SymbolInfo& SymbolTable::Get_Or_Create(const Symbol* symbol)
        {
            return __Entries[symbol];
        }

        const SymbolInfo* SymbolTable::Find(const Symbol* symbol) const
        {
            auto it = __Entries.find(symbol);
            return it == __Entries.end() ? nullptr : &it->second;
        }

        size_t SymbolTable::Size() const
        {
            return __Entries.size();
        }

        void LocalScopes::Push()
        {
            __Scopes.emplace_back();
        }

        void LocalScopes::Pop()
        {
            if (!__Scopes.empty())
            {
                __Scopes.pop_back();
            }
        }

        LocalVariable& LocalScopes::Declare(const std::string& name, uint32_t frame_offset,
                                            const TypeLayout& layout, const TypeInfo& type)
        {
            if (__Scopes.empty())
            {
                Push();
            }
            std::unique_ptr<LocalVariable> variable(new LocalVariable());
            variable->name = name;
            variable->frame_offset = frame_offset;
            variable->layout = layout;
            variable->type = type;
            __Scopes.back().push_back(std::move(variable));
            return *__Scopes.back().back();
        }

        LocalVariable* LocalScopes::Find(const std::string& name) const
        {
            for (auto scope = __Scopes.rbegin(); scope != __Scopes.rend(); ++scope)
            {
                for (auto variable = scope->rbegin(); variable != scope->rend(); ++variable)
                {
                    if ((*variable)->name == name)
                    {
                        return variable->get();
                    }
                }
            }
            return nullptr;
        }

        LocalVariable* LocalScopes::Find_Generator_Binding() const
        {
            for (auto scope = __Scopes.rbegin(); scope != __Scopes.rend(); ++scope)
            {
                for (auto variable = scope->rbegin(); variable != scope->rend(); ++variable)
                {
                    if ((*variable)->is_generator_binding)
                    {
                        return variable->get();
                    }
                }
            }
            return nullptr;
        }

        std::vector<const LocalVariable*> LocalScopes::In_Destruction_Order(size_t from_depth) const
        {
            std::vector<const LocalVariable*> variables;
            if (from_depth >= __Scopes.size())
            {
                return variables;
            }

            for (size_t scope = __Scopes.size(); scope-- > from_depth;)
            {
                for (auto variable = __Scopes[scope].rbegin(); variable != __Scopes[scope].rend(); ++variable)
                {
                    variables.push_back(variable->get());
                }
            }
            return variables;
        }

        size_t LocalScopes::Depth() const
        {
            return __Scopes.size();
        }
    }
}
