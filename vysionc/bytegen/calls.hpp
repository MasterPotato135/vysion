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
        // Chamadas de função de usuário e de syscall.
        //
        // Convenção: argumentos são empilhados em ordem e o callee os lê com arg.
        // O retorno chega em main. Nenhum registrador é preservado pelo callee,
        // então os temporários vivos são empilhados antes da chamada e restaurados depois.
        class CallGen
        {
        public:
            CallGen(FunctionState& fn, ExpressionGen& expr);

            std::optional<Value> Call_Function(const Symbol& target,
                                               const std::vector<const nodes::Expr*>& args,
                                               const nodes::node& origin);

            // Argumentos (até 4) vão para os registradores da convenção de syscall.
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
