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
#include <string>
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

        // Quando true (padrão), a ausência de `public static void main()` é erro de compilação.
        // Módulos e bibliotecas (sem executável) desligam a exigência.
        void Set_Require_Entry_Point(bool required);

        // Retorna true quando esta análise não produziu nenhum erro.
        // `source_name` é o caminho do arquivo .vy analisado: o nome da classe precisa ser igual ao
        // nome do arquivo. Cada chamada analisa exatamente um arquivo.
        bool Analyze(const std::vector<std::unique_ptr<nodes::node>>& program, const std::string& source_name = "",
                     bool project_mode = false);

        const Diagnostics& Get_Diagnostics() const;

        // Symbols and classes resolved by the last Analyze() call; required by ByteGen.
        Resolver& Get_Resolver();
        const Resolver& Get_Resolver() const;

    protected:
        bool __Require_Entry = true;
        Diagnostics __Diagnostics;
        Resolver __Resolver;
        Validator __Validator;
        Checker __Checker;
    };
}

#endif
