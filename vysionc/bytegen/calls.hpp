#ifndef BYTEGEN_CALLS_HPP
#define BYTEGEN_CALLS_HPP

#include <ast/nodes.hpp>
#include <builtins/syscalls.hpp>
#include <bytegen/expressions.hpp>
#include <bytegen/functions.hpp>
#include <gen/opcodes.hpp>
#include <optional>
#include <vector>

namespace vysionc
{
    namespace bytegen
    {
        // User function and syscall calls.
        //
        // Convention: arguments are pushed in order and the callee reads them with arg.
        // The return value arrives in main. The callee preserves no registers,
        // so live temporaries are pushed before the call and restored after it.
        class CallGen
        {
        public:
            CallGen(FunctionState& fn, ExpressionGen& expr);

            // 'receiver' is required for an instance method (owner set, not static) and must be a
            // value already held in a temporary; it is passed as argument 0, before the others.
std::optional<Value> Call_Constructor(LabelId label, const nodes::ConstructorDecl* declaration,
                                           const std::vector<std::unique_ptr<nodes::Expr>>& args, const Value& receiver);
            std::optional<Value> Call_Function(const Symbol& target,
                                               const std::vector<const nodes::Expr*>& args,
                                               const nodes::node& origin,
                                               const Value* receiver = nullptr);
            std::optional<Value> Call_Module_Function(const Value& module, const std::string& symbol_name,
                                                      const nodes::FuncDecl* declaration,
                                                      const std::vector<const nodes::Expr*>& args);

            // Built-in syscall (system.<name>): each argument goes to the register the
            // documentation assigns to it, and the result is read from its result register.
            std::optional<Value> Call_Syscall(const builtins::Syscall& syscall,
                                              const std::vector<const nodes::Expr*>& args);

        private:
            // Call to a function with a vargs parameter: the extra arguments are packed into one heap block.
            std::optional<Value> Call_Varargs(const Symbol& target, const nodes::FuncDecl& declaration,
                                              const std::vector<const nodes::Expr*>& args);
            std::optional<Value> Pack_Varargs(const std::vector<const nodes::Expr*>& extras,
                                              const std::vector<TypeInfo>* expected_types = nullptr);
            std::optional<Value> Call_Async_Function(const Symbol& target, const nodes::FuncDecl& declaration,
                                                 const std::vector<const nodes::Expr*>& args,
                                                 const Value* receiver = nullptr);
            std::optional<Value> Call_Generator_Function(const Symbol& target, const nodes::FuncDecl& declaration,
                                                         const std::vector<const nodes::Expr*>& args,
                                                         const Value* receiver = nullptr);
            // types/boxed_slots are optional: when given, member values passed to union parameters are boxed,
            // and the frame slots that keep the boxes are reported so the caller can release them after the call.
            std::optional<std::vector<Value>> Evaluate_Arguments(const std::vector<const nodes::Expr*>& args,
                                                                 const std::vector<TypeLayout>& expected,
                                                                 const std::vector<TypeInfo>* types = nullptr,
                                                                 std::vector<uint32_t>* boxed_slots = nullptr);
            std::vector<Reg> Save_Temporaries(const std::vector<Value>& arguments);
            // Copies the result from the given column (main for functions, next/main for syscalls).
            std::optional<Value> Collect_Result(const TypeLayout& result, const TypeInfo& result_type,
                                                const std::vector<Reg>& saved, Column column);

            FunctionState& __Fn;
            ExpressionGen& __Expr;
        };
    }
}

#endif
