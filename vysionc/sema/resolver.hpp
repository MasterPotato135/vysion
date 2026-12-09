#ifndef SEMA_RESOLVER_HPP
#define SEMA_RESOLVER_HPP

#include <sema/diagnostics.hpp>
#include <sema/scope.hpp>
#include <sema/symbol.hpp>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace vysionc
{
    struct Lookup
    {
        std::vector<Symbol*> symbols;
        const Scope* scope = nullptr;   // escopo onde os símbolos foram encontrados
    };

    // Responsável por criar escopos, declarar símbolos e resolver nomes.
    // Declarações de classes e membros são registradas antes da análise
    // dos corpos, o que permite referências antecipadas (forward references).
    struct Resolver
    {
        explicit Resolver(Diagnostics& diagnostics);

        void Reset();

        Scope* Global() const;
        Scope* Current() const;
        void Enter(Scope* scope);
        void Leave();
        Scope* Create_Scope(ScopeKind kind, Scope* parent);

        // Passagem 1: registra classes, variáveis globais e funções de nível superior.
        void Declare_Top_Level(const nodes::node& node);
        void Declare_Namespace(const nodes::NamespaceDecl& decl);
        bool Validate_Typedefs() const;
        const nodes::TypedefDecl* Find_Format(const std::string& alias) const;
        // Escopo onde as declarações de topo entram: o namespace do arquivo/bloco ou o global.
        Scope& Top_Scope();

        // Registra variável local, parâmetro ou variável de laço no escopo atual.
        Symbol* Declare_Local(const std::string& name, vysionc::AstIds kind,
                              const nodes::node& origin, const nodes::Type* type);

        // Busca um nome a partir de um escopo, subindo a cadeia e considerando herança.
        Lookup Find(const std::string& name, const Scope* from) const;

        // Membros de uma classe, incluindo os herdados.
        std::vector<Symbol*> Find_Members(const Symbol& cls, const std::string& name) const;

        // Resolve caminhos do tipo A::B::c.
        std::vector<Symbol*> Resolve_Path(const std::vector<std::string>& names, const Scope* from) const;

        // Resolve um nome de tipo (classe ou struct). Retorna nullptr se não existir.
        Symbol* Find_Type(const std::vector<std::string>& names, const Scope* from) const;

        Symbol* Symbol_Of(const nodes::node* declaration) const;
        const std::vector<Symbol*>& Classes() const;
        const std::vector<Symbol*>& Interfaces() const;

        static const nodes::ClassDecl* As_Class(const nodes::node& node);
        static std::string Join(const std::vector<std::string>& names);

        // Hoje a AST não marca funções como constantes. Quando existir essa
        // informação (proposta: FuncDecl::is_const), basta lê-la aqui.
        static bool Is_Constant_Declaration(const nodes::FuncDecl& function);

    protected:
        Diagnostics& __Diagnostics;
        std::vector<std::unique_ptr<Scope>> __Scopes;
        std::vector<Scope*> __Stack;
        Scope* __Global = nullptr;
        std::unordered_map<const nodes::node*, Symbol*> __By_Declaration;
        std::vector<Symbol*> __Classes;
        std::vector<Symbol*> __Interfaces;
        std::vector<Symbol*> __Typedefs;
        std::vector<const nodes::TypedefDecl*> __Formats;
        Scope* __File_Scope = nullptr;

        Symbol* Declare(Scope& scope, std::unique_ptr<Symbol> symbol, const nodes::node& origin);
        Symbol* Declare_Variable(const nodes::VarDecl& variable, Scope& scope);
        Symbol* Declare_Function(const nodes::FuncDecl& function, Scope& scope,
                                 const Symbol* owner, LexerIds access);
        Symbol* Declare_Union(const nodes::UnionDecl& decl, const nodes::node& origin, Scope& parent, LexerIds access);
        Symbol* Declare_Typedef(const nodes::TypedefDecl& decl, Scope& parent);
        Symbol* Declare_Interface(const nodes::InterfaceDecl& decl, const nodes::node& origin, Scope& parent,
                                  LexerIds access);
        Symbol* Declare_Enum(const nodes::EnumDecl& decl, const nodes::node& origin, Scope& parent,
                             const Symbol* owner, LexerIds access);
        Symbol* Declare_Class(const nodes::ClassDecl& cls, const nodes::node& origin, Scope& parent,
                              bool sealed, const Symbol* owner, LexerIds access);
        bool Evaluate_Inline_Constant(const nodes::node* expression, const Scope& scope, int64_t& value,
                                      int depth = 0) const;
    };
}

#endif
