#ifndef BYTEGEN_DECLARATIONS_HPP
#define BYTEGEN_DECLARATIONS_HPP

#include <ast/nodes.hpp>
#include <bytegen/context.hpp>
#include <string>
#include <vector>

namespace vysionc
{
    namespace bytegen
    {
        // Percorre o programa: globais vão para .data com seu valor inicial,
        // funções estáticas são emitidas e Main.main é registrado como entrada em .t.
        class DeclarationGen
        {
        public:
            explicit DeclarationGen(Context& context);

            bool Generate(const nodes::Program& program);

        private:
            bool Declare_Global(const nodes::VarDecl& variable, const std::vector<std::string>& scope);
            bool Emit_Class(const nodes::ClassDecl& cls, std::vector<std::string> scope);
            bool Emit_Member(const nodes::FuncDecl& function, const std::vector<std::string>& scope);
            bool Emit_Function(const Symbol& function, const nodes::FuncDecl& declaration);
            void Register_Entry(const Symbol& function);

            Context& __Context;
        };
    }
}

#endif
