#ifndef BYTEGEN_EXPRESSIONS_HPP
#define BYTEGEN_EXPRESSIONS_HPP

#include <ast/nodes.hpp>
#include <bytegen/functions.hpp>
#include <bytegen/layout.hpp>
#include <bytegen/registers.hpp>
#include <cstdint>
#include <optional>
#include <sema/type_checker.hpp>
#include <vector>

namespace vysionc
{
    namespace bytegen
    {
        class CallGen;

        // Result of an expression: the register holding the value and its type.
        // owned marks a temporary that must be returned with ExpressionGen::Release.
        // Invariant: the register size equals layout.size.
        struct Value
        {
            Reg reg = Reg::None;
            TypeInfo type;
            TypeLayout layout;
            bool owned = false;
            bool owns_managed_reference = false;
            std::vector<Value> items;
        };

        // Evaluates an integer, char or bool literal used in initializer constants.
        bool Constant_Integer(const nodes::Expr& expr, int64_t& out);

        // Generates code for expressions. Each one leaves its value in a register.
        //
        // In this version, && and || evaluate both sides (no short-circuit).
        // One instance field with its byte offset inside the object.
struct InstanceField
{
    const nodes::FieldDecl* field = nullptr;
    uint32_t offset = 0;
    TypeLayout layout;
};

// Computes the field offsets and the total (8-byte aligned) size of a class instance.
bool Instance_Layout(Context& ctx, const Symbol& klass, std::vector<InstanceField>& fields, uint32_t& size);

class ExpressionGen
        {
        public:
            explicit ExpressionGen(FunctionState& fn);

            void Attach(CallGen& calls);

            std::optional<Value> Generate(const nodes::Expr& expr);
            std::optional<Value> Generate_Node(const nodes::node& node);
            std::optional<Value> Await_Value(Value promise);

            // Union values are managed blocks: [tag (8)][payload (8)], tag = Context::Type_Id of the member.
            std::optional<Value> Box_Union(Value value, const TypeInfo& union_type);
            std::optional<Value> Union_Member(Value union_value, const TypeInfo& member);
            std::optional<Value> Union_Id(Value union_value);
            std::optional<Value> Typeid_Of(const TypeInfo& type);

            std::optional<Value> Immediate(int64_t value, const TypeInfo& type);
            // new Class() for a non-static class: the instance is allocated on the heap.
            std::optional<Value> New_Object(const nodes::NewExpr& expr);
            std::optional<Value> Acquire_Value(const TypeInfo& type, const TypeLayout& layout);

            // Converts to another size (trunc/sext/zext). CONSUMES the received value:
            // the original register is returned to the pool if the conversion produced a new one.
            std::optional<Value> Convert(Value value, const TypeLayout& target);

            void Release(Value& value);

            std::optional<Value> Load_Variable(const std::string& name, const nodes::node& origin);
            std::optional<Value> Address_Variable(const std::string& name);

            // Stores to a local or global variable. The value is converted in place to the variable's type.
            bool Store_Variable(const std::string& name, Value& value, const nodes::node& origin);

            // True when the expression names a single variable (the target of a mut argument).
            bool Simple_Variable(const nodes::Expr& expr, std::string& name);

        private:
            std::optional<Value> Literal(const nodes::ValueExpr& literal);
            std::optional<Value> Binary(const nodes::Binary& expr);
            std::optional<Value> Unary(const nodes::UnaryExpr& expr);
            std::optional<Value> Assignment(const nodes::AssignmentExpr& expr);
            std::optional<Value> Postfix(const nodes::PostfixExpr& expr);
            std::optional<Value> Cast(const nodes::CastExpr& expr);
            std::optional<Value> Await(const nodes::AwaitExpr& expr);
            std::optional<Value> Union_Field(Value union_value, int32_t offset, const TypeInfo& type);
            std::optional<Value> Apply(LexerIds op, Value left, Value right, const nodes::node& origin);
            std::optional<Value> Normalize_Boolean(Value value);
            std::optional<Value> Logical_Not(Value operand);
            std::optional<Value> String_Literal(const std::string& text);
            const SymbolInfo* Find_Global(const std::string& name, const Symbol** symbol) const;

            FunctionState& __Fn;
            CallGen* __Calls = nullptr;
        };
    }
}

#endif
