#ifndef BYTEGEN_CALLS_HPP
#define BYTEGEN_CALLS_HPP

#include <ast/nodes.hpp>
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

            std::optional<Value> Call_Function(const Symbol& target,
                                               const std::vector<const nodes::Expr*>& args,
                                               const nodes::node& origin);

            // Arguments (up to 4) go to the syscall convention registers.
            std::optional<Value> Call_Syscall(opcodes op, const std::vector<const nodes::Expr*>& args,
                                              const TypeLayout& result, const TypeInfo& result_type);

        private:
            std::optional<std::vector<Value>> Evaluate_Arguments(const std::vector<const nodes::Expr*>& args,
                                                                 const std::vector<TypeLayout>& expected);
            std::vector<Reg> Save_Temporaries(const std::vector<Value>& arguments);
            std::optional<Value> Collect_Result(const TypeLayout& result, const TypeInfo& result_type,
                                                const std::vector<Reg>& saved);

            FunctionState& __Fn;
            ExpressionGen& __Expr;
        };
    }
}

#endif
