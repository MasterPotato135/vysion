#ifndef BYTEGEN_FUNCTIONS_HPP
#define BYTEGEN_FUNCTIONS_HPP

#include <ast/nodes.hpp>
#include <bytegen/allocator.hpp>
#include <bytegen/context.hpp>
#include <bytegen/symbol.hpp>
#include <string>
#include <vector>

namespace vysionc
{
    namespace bytegen
    {
        struct LoopLabels
        {
            LabelId continue_label = kInvalidLabel;
            LabelId break_label = kInvalidLabel;
        };

        // Estado de uma função em geração.
        class FunctionState
        {
        public:
            FunctionState(Context& context, std::string name, LabelId exit_label, TypeLayout return_layout);

            Context& Ctx();
            Emitter& Emit();
            TempRegisters& Temps();
            FrameAllocator& Frame();
            LocalScopes& Locals();
            std::vector<LoopLabels>& Loops();

            LabelId Exit_Label() const;
            const TypeLayout& Return_Layout() const;
            const std::string& Name() const;

            // Classe que declara a função. Nomes são buscados primeiro nos membros dela.
            const Symbol* Owner() const;
            void Set_Owner(const Symbol* owner);

        private:
            Context& __Context;
            std::string __Name;
            LabelId __Exit_Label;
            TypeLayout __Return_Layout;
            const Symbol* __Owner = nullptr;
            TempRegisters __Temps;
            FrameAllocator __Frame;
            LocalScopes __Locals;
            std::vector<LoopLabels> __Loops;
        };

        // Gera uma função completa: prólogo (enter e captura de argumentos),
        // corpo, rótulo de saída, epílogo (leave e ret).
        class FunctionGen
        {
        public:
            explicit FunctionGen(Context& context);

            bool Emit(const Symbol& symbol, const nodes::FuncDecl& function);

        private:
            bool Emit_Parameters(FunctionState& fn, const nodes::FuncDecl& function);

            Context& __Context;
        };
    }
}

#endif
