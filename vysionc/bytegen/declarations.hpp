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
        // Walks the program: globals go to .data with their initial value,
        // static functions are emitted and Main.main is registered as the entry in .t.
        class DeclarationGen
        {
        public:
            explicit DeclarationGen(Context& context);

            bool Generate(const nodes::Program& program);

        private:
            bool Declare_Global(const nodes::VarDecl& variable, const std::vector<std::string>& scope);
            bool Declare_Static_Fields(const nodes::ClassDecl& cls, std::vector<std::string> scope);
            bool Declare_Static_Field(const nodes::FieldDecl& field, const std::vector<std::string>& scope);
            bool Emit_Class(const nodes::ClassDecl& cls, std::vector<std::string> scope);
            bool Emit_Member(const nodes::FuncDecl& function, const std::vector<std::string>& scope);
            bool Emit_Function(const Symbol& function, const nodes::FuncDecl& declaration);
            void Register_Entry(const Symbol& function);

            Context& __Context;
        };
    }
}

#endif
