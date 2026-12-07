#ifndef SEMA_VALIDATOR_HPP
#define SEMA_VALIDATOR_HPP

#include <sema/resolver.hpp>
#include <string>
#include <vector>

namespace vysionc
{
    // Regras de declaração: escopo global, herança, modificadores e overrides.
    struct Validator
    {
        Validator(Resolver& resolver, Diagnostics& diagnostics);

        // O escopo global aceita somente classes e variáveis globais.
        // Expressões de nível superior são reportadas pelo Checker, que
        // sabe se a violação já foi detalhada como chamada não constante.
        bool Validate_Global_Scope(const nodes::node& node);

        // Resolve as bases de cada classe e detecta herança inválida ou cíclica.
        void Link_Inheritance(const std::vector<Symbol*>& classes);
        void Link_Interfaces(const std::vector<Symbol*>& interfaces);

        bool __File_Namespace = false;       // o arquivo já declarou `namespace nome;`
        bool __Other_Declarations = false;   // já há declarações antes de um namespace de arquivo
        void Check_Public_In_Namespace(const nodes::node& node);

        // Regras de membros: modificadores, overrides e destrutores.
        void Validate_Class(const Symbol& cls);

    protected:
        Resolver& __Resolver;
        Diagnostics& __Diagnostics;

        void Validate_Method(const nodes::FuncDecl& method, const Symbol& owner);
        std::string Describe_Global_Violation(const nodes::node& node, std::string& element) const;
    };
}

#endif
