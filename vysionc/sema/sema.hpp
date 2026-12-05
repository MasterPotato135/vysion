#ifndef SEMA_HPP
#define SEMA_HPP

#include <ast/nodes.hpp>
#include <sema/checker.hpp>
#include <sema/diagnostics.hpp>
#include <sema/resolver.hpp>
#include <sema/scope.hpp>
#include <sema/symbol.hpp>
#include <sema/type_checker.hpp>
#include <sema/validator.hpp>
#include <memory>
#include <vector>

namespace vysionc
{
    // Ponto de entrada da análise semântica.
    //
    // Recebe as declarações de nível superior produzidas pela AST e determina
    // se um programa sintaticamente válido também é semanticamente válido.
    // Os diagnósticos são acumulados em Get_Diagnostics().
    struct Sema
    {
        Sema();
        ~Sema();

        // Localização de uma construção no código-fonte (linha e coluna).
        void Register_Location(const nodes::node* node, SourceLocation location);

        // Retorna true quando esta análise não produziu nenhum erro.
        bool Analyze(const std::vector<std::unique_ptr<nodes::node>>& program);

        const Diagnostics& Get_Diagnostics() const;

    protected:
        Diagnostics __Diagnostics;
        Resolver __Resolver;
        Validator __Validator;
        Checker __Checker;
    };
}

#endif
