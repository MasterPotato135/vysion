#ifndef SEMA_SCOPE_HPP
#define SEMA_SCOPE_HPP

#include <sema/symbol.hpp>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace vysionc
{
    enum class ScopeKind
    {
        Global,
        Class,
        Function,
        Block,
        Namespace
    };

    // Escopo léxico. Possui os símbolos declarados diretamente nele e
    // uma referência ao escopo pai (a busca em cadeia fica no Resolver).
    struct Scope
    {
        Scope(ScopeKind kind, Scope* parent);

        // Retorna nullptr quando o símbolo colide com outro já declarado.
        // Funções podem sobrecarregar desde que as assinaturas difiram.
        Symbol* Declare(std::unique_ptr<Symbol> symbol);

        std::vector<Symbol*> Find_Local(const std::string& name) const;

        ScopeKind kind;
        Scope* parent = nullptr;

        // Classe dona deste escopo (somente para ScopeKind::Class).
        Symbol* owner = nullptr;

    protected:
        std::vector<std::unique_ptr<Symbol>> __Symbols;
        std::map<std::string, std::vector<Symbol*>> __Index;
    };
}

#endif
