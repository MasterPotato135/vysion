#ifndef BYTEGEN_EXPRESSIONS_HPP
#define BYTEGEN_EXPRESSIONS_HPP

#include <ast/nodes.hpp>
#include <bytegen/functions.hpp>
#include <bytegen/layout.hpp>
#include <bytegen/registers.hpp>
#include <cstdint>
#include <optional>
#include <sema/type_checker.hpp>

namespace vysionc
{
    namespace bytegen
    {
        class CallGen;

        // Resultado de uma expressão: registrador com o valor e seu tipo.
        // owned indica temporário que deve ser devolvido com ExpressionGen::Release.
        // Invariante: o tamanho do registrador é igual a layout.size.
        struct Value
        {
            Reg reg = Reg::None;
            TypeInfo type;
            TypeLayout layout;
            bool owned = false;
        };

        // Avalia um literal inteiro, char ou bool usado em constantes de inicialização.
        bool Constant_Integer(const nodes::Expr& expr, int64_t& out);

        // Gera código para expressões. Cada uma deixa seu valor em um registrador.
        //
        // Nesta versão, && e || avaliam os dois lados (sem curto-circuito).
        class ExpressionGen
        {
        public:
            explicit ExpressionGen(FunctionState& fn);

            void Attach(CallGen& calls);

            std::optional<Value> Generate(const nodes::Expr& expr);
            std::optional<Value> Generate_Node(const nodes::node& node);

            std::optional<Value> Immediate(int64_t value, const TypeInfo& type);
            std::optional<Value> Acquire_Value(const TypeInfo& type, const TypeLayout& layout);

            // Converte para outro tamanho (trunc/sext/zext). CONSOME o valor recebido:
            // o registrador original é devolvido ao pool se a conversão gerou um novo.
            std::optional<Value> Convert(Value value, const TypeLayout& target);

            void Release(Value& value);

            std::optional<Value> Load_Variable(const std::string& name, const nodes::node& origin);

            // Grava em variável local ou global. O valor é convertido in-place para o tipo da variável.
            bool Store_Variable(const std::string& name, Value& value, const nodes::node& origin);

        private:
            std::optional<Value> Literal(const nodes::ValueExpr& literal);
            std::optional<Value> Binary(const nodes::Binary& expr);
            std::optional<Value> Unary(const nodes::UnaryExpr& expr);
            std::optional<Value> Assignment(const nodes::AssignmentExpr& expr);
            std::optional<Value> Postfix(const nodes::PostfixExpr& expr);
            std::optional<Value> Cast(const nodes::CastExpr& expr);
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
