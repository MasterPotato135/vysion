#ifndef SEMA_ENTRY_POINT_HPP
#define SEMA_ENTRY_POINT_HPP

#include <ast/nodes.hpp>
#include <sema/diagnostics.hpp>
#include <memory>
#include <string>
#include <vector>

namespace vysionc
{
    // Regras de estrutura de arquivo e de ponto de entrada (Entry Point).
    //
    // Arquivo: exatamente uma classe por arquivo .vy e o nome da classe é o nome do arquivo.
    // Entry Point: `public static void main()` ou `public static void main(char[][] argv)`,
    // declarado dentro de uma classe de nível superior marcada com `public`. Quando existe um,
    // não pode existir o outro (nem outra classe pública com main).
    struct EntryPoint
    {
        using Program = std::vector<std::unique_ptr<nodes::node>>;

        // Nome do arquivo sem diretório e sem a última extensão ("C:\\src\\Main.vy" -> "Main").
        static std::string Stem_Of(const std::string& path);

        // Uma classe por arquivo e nome da classe igual ao do arquivo.
        // Com source_name vazio, somente a contagem de classes é verificada.
        static void Check_File(const Program& program, const std::string& source_name, Diagnostics& diagnostics,
                               bool project_mode = false);

        // Valida o Entry Point. Quando `required` é false (módulo/biblioteca), a ausência não é erro,
        // mas um main() declarado numa classe pública continua sendo validado.
        static void Check_Entry(const Program& program, bool required, Diagnostics& diagnostics);

        // Classes de nível superior (inclui as declaradas dentro de namespaces).
        static void Collect_Classes(const Program& program, std::vector<const nodes::ClassDecl*>& out);
    };
}

#endif
