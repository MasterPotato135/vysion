#ifndef BYTEGEN_FUNCTIONS_HPP
#define BYTEGEN_FUNCTIONS_HPP

#include <ast/nodes.hpp>
#include <bytegen/allocator.hpp>
#include <bytegen/context.hpp>
#include <bytegen/symbol.hpp>
#include <optional>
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

            // vargs parameter of the function: frame slots for the pack pointer, the read cursor and the index.
            struct VargsSlots
            {
                std::string name;
                TypeInfo element_type;
                bool typed = false;
                uint32_t pack = 0;
                uint32_t cursor = 0;
                uint32_t index = 0;
            };
            void Set_Vargs(const VargsSlots& slots);
            const VargsSlots* Vargs() const;

            // Class that declares the function. Names are looked up first in its members.
            const Symbol* Owner() const;
            void Set_Owner(const Symbol* owner);

        private:
            Context& __Context;
            std::string __Name;
            LabelId __Exit_Label;
            TypeLayout __Return_Layout;
            bool __Is_Async = false;
            std::optional<VargsSlots> __Vargs;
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
        class ExpressionGen;

        // Label of the implicit constructor of a class: runs its field initializers.
        LabelId Implicit_Constructor_Label(Context& ctx, const Symbol& klass);

        class FunctionGen
        {
        public:
            explicit FunctionGen(Context& context);

            bool Emit_Constructor(const Symbol& constructor, const Symbol& klass, const nodes::ConstructorDecl& declaration);
        bool Emit_Implicit_Constructor(const Symbol& klass);
        bool Emit(const Symbol& symbol, const nodes::FuncDecl& function);

        private:
            // A method of a class (owner set, not static) receives 'this' as hidden argument 0.
            bool Emit_Parameters(FunctionState& fn, const std::vector<std::unique_ptr<nodes::item>>& params,
                             bool is_async, bool is_yield, const std::string& name, const Symbol* receiver_owner);
        bool Emit_Instance_Routine(LabelId entry, const std::string& mangled, const Symbol& klass,
                                   const std::vector<std::unique_ptr<nodes::item>>& params, const nodes::Block* body);
        bool Emit_Field_Initializers(FunctionState& fn, ExpressionGen& expressions, const Symbol& klass);

            Context& __Context;
        };
    }
}

#endif
