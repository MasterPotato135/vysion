#ifndef SEMA_CHECKER_HPP
#define SEMA_CHECKER_HPP

#include <sema/diagnostics.hpp>
#include <sema/resolver.hpp>
#include <sema/type_checker.hpp>
#include <sema/validator.hpp>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace vysionc
{
    // Contexto do código que está sendo analisado no escopo global.
    enum class Global_Context
    {
        None,
        Initializer,   // inicialização de variável global
        Statement      // expressão ou instrução isolada no escopo global
    };

    enum class Function_Kind
    {
        Function,
        Lambda,
        Constructor,
        Destructor,
        Initializer    // inicialização de campo
    };

    // Resultado da análise de uma expressão.
    struct Expr_Result
    {
        TypeInfo type;
        std::vector<Symbol*> symbols;   // entidades referenciadas (inclui sobrecargas)
        std::string atomic_method;
        std::string intrinsic_method;   // compiler-provided member, e.g. "__id" on class instances
        std::string module_method;
        bool is_rvalue = false;         // true quando não pode ser alvo de atribuição
    };

    struct Function_Context
    {
        Function_Kind kind = Function_Kind::Function;
        std::string name;
    const Symbol* symbol = nullptr;
        bool is_static = false;
        bool is_async = false;
        bool is_generator = false;
        int yield_loop_depth = 0;
        std::vector<TypeInfo> yield_bindings;
        bool returns_void = false;
        TypeInfo return_type;
        bool has_return = false;
        int loop_depth = 0;
        int match_depth = 0;
    };

    // Percorre a AST, aplica as regras semânticas e registra diagnósticos.
    // Não interrompe a análise ao encontrar um erro.
    struct Checker
    {
        Checker(Resolver& resolver, Validator& validator, Diagnostics& diagnostics);

        void Check_Program(const std::vector<std::unique_ptr<nodes::node>>& program);

    protected:
        Resolver& __Resolver;
        Validator& __Validator;
        Diagnostics& __Diagnostics;
        TypeChecker __Types;

        Global_Context __Global = Global_Context::None;
        std::vector<Function_Context> __Functions;
        std::vector<const Symbol*> __Classes;
        std::unordered_set<const Symbol*> __Resolving_Initializer_Types;
        int __Non_Constant_Calls = 0;

        // Valor de sizeof já calculado na análise (chave: nó SizeofExpr). Usado pela avaliação de constantes.
        std::unordered_map<const nodes::node*, int64_t> __Sizeof_Values;

        bool Is_Variable_Name(const nodes::Type& type);
        bool Size_Of_Type(const TypeInfo& type, int64_t& out, std::unordered_set<const Symbol*>& visiting);
        bool Size_Of_Class(const Symbol& klass, int64_t& out, std::unordered_set<const Symbol*>& visiting);

        void Error(DiagnosticKind kind, const nodes::node* origin, const std::string& element,
                   const std::string& message);

        // Escopo global e declarações
        void Check_Top_Level(const nodes::node& node);
        void Check_Global_Var(const nodes::VarDecl& variable);
        void Check_Union(const nodes::UnionDecl& decl);
        void Check_Interface(const nodes::InterfaceDecl& decl);
        void Check_Global_Statement(const nodes::ExprStatement& statement);
        void Check_Class(const Symbol& cls, const nodes::ClassDecl& decl);
        void Check_Function(const nodes::FuncDecl& function);
        void Check_Callable(const std::vector<std::unique_ptr<nodes::item>>& params, const nodes::Block* body,
                            const nodes::Type* return_type, Function_Context context, const nodes::node& origin);
        void Check_Local_Var(const nodes::VarDecl& variable);
        void Check_Type(const nodes::Type* type, const nodes::node& origin);

        // Instruções
        void Check_Block(const nodes::Block& block, bool own_scope);
        void Check_Statement(const nodes::node& statement);
        void Check_Return(const nodes::ReturnStatement& statement);
        void Check_Jump(const nodes::node& statement, bool is_break);
        void Check_Condition(const nodes::Expr* condition);
        void Check_If_Const(const nodes::IfConstStatement& statement);
        bool Is_Constant_Expression(const nodes::node* expression);
        bool Evaluate_Constant(const nodes::node* expression, int64_t& out, int depth = 0);
        bool Evaluate_Enum_Member(const Symbol& member, int64_t& out, int depth);
        bool Evaluate_Constant_Binary(const nodes::Binary& binary, int64_t& out, int depth);
        void Adjust_Depth(bool is_loop, int delta);

        // Tipos
        void Check_Assignable(const TypeInfo& from, const TypeInfo& to, const nodes::node& origin,
                              const std::string& element);
        // cast<T>(v) recusa conversões com perda; loss_cast<T>(v) as permite (só numéricos).
        void Check_Cast(const TypeInfo& from, const TypeInfo& to, const nodes::node& origin,
                        const nodes::node& operand, LexerIds kind);

        // Expressões
        Expr_Result Analyze_Expression(const nodes::node* expression);
        Expr_Result Analyze_Special(const nodes::node& expression);
        Expr_Result Analyze_Value(const nodes::ValueExpr& value, const nodes::node& origin);
        Expr_Result Analyze_Assignment(const nodes::AssignmentExpr& expression);
        Expr_Result Analyze_Binary(const nodes::Binary& expression);
        // Overloaded operators: the class member implementing 'op' for a class value, or nullptr.
        const Symbol* Find_Operator(const TypeInfo& type, LexerIds op);
        TypeInfo Operator_Parameter(const nodes::FuncDecl& declaration);
        TypeInfo Operator_Result(const nodes::FuncDecl& declaration);
        Expr_Result Analyze_Unary(const nodes::UnaryExpr& expression);
        Expr_Result Analyze_Postfix(const nodes::PostfixExpr& expression);
        Expr_Result Analyze_Call(const nodes::CallExpr& call, const Expr_Result& callee,
                                 const std::vector<Expr_Result>& arguments);
        Expr_Result Analyze_Member(const nodes::MemberExpr& member, const Expr_Result& object);
        Expr_Result Analyze_Member_Path(const std::vector<std::string>& names, const TypeInfo& start,
                                        const nodes::node& origin);
        void Check_Constructor_Call(const Symbol& klass, const nodes::node& origin,
                                    const std::vector<Expr_Result>& arguments);
        Expr_Result Analyze_Lambda(const nodes::LambdaExpr& lambda);

        Function_Context* Current_Function();
        bool In_Static_Context() const;
        bool Inside_Class(const Symbol* owner) const;
        bool Can_Access(const Symbol& member) const;
    };
}

#endif
