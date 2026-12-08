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
            size_t scope_depth = 0;
        };

        // State of a function being generated.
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
            bool Is_Async() const;
            void Set_Async(bool is_async);
            bool Is_Generator() const;
            void Set_Generator(uint32_t context_offset, const TypeLayout& yield_layout);
            uint32_t Generator_Context_Offset() const;
            const TypeLayout& Generator_Yield_Layout() const;

            // Class that declares the function. Names are looked up first in its members.
            const Symbol* Owner() const;
            void Set_Owner(const Symbol* owner);

        private:
            Context& __Context;
            std::string __Name;
            LabelId __Exit_Label;
            TypeLayout __Return_Layout;
            bool __Is_Async = false;
            bool __Is_Generator = false;
            uint32_t __Generator_Context_Offset = 0;
            TypeLayout __Generator_Yield_Layout;
            const Symbol* __Owner = nullptr;
            TempRegisters __Temps;
            FrameAllocator __Frame;
            LocalScopes __Locals;
            std::vector<LoopLabels> __Loops;
        };

        // Generates a complete function: prologue (enter and argument capture),
        // body, exit label, epilogue (leave and ret).
        class FunctionGen
        {
        public:
            explicit FunctionGen(Context& context);

            bool Emit(const Symbol& symbol, const nodes::FuncDecl& function);

        private:
            // A method of a class (owner set, not static) receives 'this' as hidden argument 0.
            bool Emit_Parameters(FunctionState& fn, const nodes::FuncDecl& function, const Symbol& symbol);

            Context& __Context;
        };
    }
}

#endif
