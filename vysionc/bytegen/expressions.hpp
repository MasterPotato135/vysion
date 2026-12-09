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
            // Register domain: false = integer register holding the bits; true = IEEE 754 operand of a float op.
            bool ieee = false;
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
    // Class that declares the field. Base-class fields keep their base as owner.
    const Symbol* owner = nullptr;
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
            // name.pull<T>(): next value of the current vargs, checked against its type id.
            std::optional<Value> Pull(const nodes::PullExpr& expr);
            std::optional<Value> Vargs_Index(const std::string& target, const nodes::Expr& index,
                                             bool type_id_only);
            std::optional<Value> Module_Symbol_Name(const std::string& name);
            // Hybrid float policy: moves a value between the integer domain and the IEEE domain (bit-exact).
            std::optional<Value> To_Ieee(Value value);
            std::optional<Value> From_Ieee(Value value);
            // Float arithmetic: operands stay in the IEEE domain; the result is produced there too.
            std::optional<Value> Float_Compare(LexerIds op, Value left, Value right);
            std::optional<Value> Float_Apply(LexerIds op, Value left, Value right, const TypeInfo& result_type);
            std::optional<Value> Float_Literal(const std::string& text);
            // reinterpret<T>(v): same bits, another type. Both sides must have the same width.
            std::optional<Value> Reinterpret(Value value, const TypeInfo& target);

            std::optional<Value> Immediate(int64_t value, const TypeInfo& type);
            // new Class() for a non-static class: the instance is allocated on the heap.
            std::optional<Value> New_Object(const nodes::NewExpr& expr);
            // new scalar(value) initializes the allocated literal value directly.
            std::optional<Value> New_Literal(const nodes::NewExpr& expr);
            std::optional<Value> New_Array(const nodes::NewExpr& expr);
            std::optional<Value> Acquire_Value(const TypeInfo& type, const TypeLayout& layout);

            // Converts to another size (trunc/sext/zext). CONSUMES the received value:
            // the original register is returned to the pool if the conversion produced a new one.
            std::optional<Value> Convert(Value value, const TypeLayout& target);

            void Release(Value& value);

            std::optional<Value> Load_Variable(const std::string& name, const nodes::node& origin);
            // True when the variable is of a class type that declares an operator member for 'op'.
            bool Variable_Operator(const std::string& name, LexerIds op, const Symbol** method);
            std::optional<Value> Address_Variable(const std::string& name);

            // Stores to a local or global variable. The value is converted in place to the variable's type.
            bool Store_Variable(const std::string& name, Value& value, const nodes::node& origin);

            // Instance-field access plan: the root variable name ("this" for implicit fields) and the chain of fields
// from that root down to the accessed field. Filled by Plan_Instance_Field, which emits no code.
struct Field_Path
{
    std::string root;
    std::vector<InstanceField> steps;
};

// Result of resolving a dotted path such as 'obj::field' or 'this::field' against instance fields.
            // Not_Applicable is returned before any code is emitted, so callers can fall back to other rules.
            enum class Member_Lookup
            {
                Not_Applicable,
                Found,
                Failed
            };

            // On Found, 'receiver' holds the object that owns the last field and must be passed to Release.
            Member_Lookup Plan_Instance_Field(const std::vector<std::string>& path, Field_Path& plan);
            Member_Lookup Resolve_Instance_Field(const std::vector<std::string>& path, const nodes::node& origin,
                                                 Value& receiver, InstanceField& field);
            bool Member_Chain(const nodes::Expr& expr, std::vector<std::string>& chain);
            std::optional<Value> Read_Field(const Value& receiver, const InstanceField& field);
            // Stores 'value' into the field and transfers its managed reference to the object.
            bool Write_Field(const Value& receiver, const InstanceField& field, Value& value);
            std::optional<Value> Member_Assignment(const nodes::AssignmentExpr& expr,
                                                   const std::vector<std::string>& path);

            // True when the expression names a single variable (the target of a mut argument).
            bool Simple_Variable(const nodes::Expr& expr, std::string& name);

        private:
            std::optional<Value> Literal(const nodes::ValueExpr& literal);
            std::optional<Value> Binary(const nodes::Binary& expr);
            std::optional<Value> Unary(const nodes::UnaryExpr& expr);
            std::optional<Value> Assignment(const nodes::AssignmentExpr& expr);
            std::optional<Value> Postfix(const nodes::PostfixExpr& expr);
            std::optional<Value> Array_Index(Value array, const nodes::Expr& index);
            std::optional<Value> Array_Assignment(const nodes::AssignmentExpr& expr,
                                                  const nodes::PostfixExpr& target,
                                                  const nodes::IndexExpr& index);
            bool Array_Element_Offset(const Value& array, const nodes::Expr& index, Value& offset);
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
