#ifndef BYTEGEN_STATEMENTS_HPP
#define BYTEGEN_STATEMENTS_HPP

#include <ast/nodes.hpp>
#include <bytegen/expressions.hpp>
#include <bytegen/functions.hpp>

namespace vysionc
{
    namespace bytegen
    {
        // Statements: blocks, if/elseif/else, while, for, return, break, continue.
        class StatementGen
        {
        public:
            StatementGen(FunctionState& fn, ExpressionGen& expr);

            bool Emit_Block(const nodes::Block& block);
            bool Emit_Statement(const nodes::node& statement);
            bool Emit_Cleanup(size_t from_depth);

        private:
            bool Emit_If(const nodes::IfStatement& statement);
            bool Emit_If_Const(const nodes::IfConstStatement& statement);
            bool Emit_Match(const nodes::MatchStatement& statement);
            bool Emit_While(const nodes::WhileStatement& statement);
            bool Emit_For(const nodes::ForStatement& statement);
            bool Emit_Array_For(const nodes::ForStatement& statement, Value array, TypeInfo element_type);
            bool Emit_Yield_When(const nodes::YieldWhenStatement& statement);
            bool Emit_Yield(const nodes::YieldStatement& statement);
            bool Emit_Return(const nodes::ReturnStatement& statement);
            bool Emit_Jump(bool is_break, const nodes::node& origin);
            bool Emit_Local(const nodes::VarDecl& variable);
            bool Emit_Let_Tuple(const nodes::LetTupleStatement& statement);
            bool Emit_Expression(const nodes::node& value);
            bool Branch_If_False(const nodes::Expr& condition, LabelId target);

            FunctionState& __Fn;
            ExpressionGen& __Expr;
        };
    }
}

#endif
