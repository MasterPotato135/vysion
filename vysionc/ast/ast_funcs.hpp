
#ifndef AST_FUNCS_HPP
#define AST_FUNCS_HPP

#include <memory>
#include <parser/decls.hpp>
#include <ast/nodes.hpp>
#include <ast/ids.hpp>
namespace vysionc
{
    template<typename T>
    std::unique_ptr<T> Node_Cast(std::unique_ptr<nodes::node> n)
    {
        return std::unique_ptr<T>(static_cast<T*>(n.release()));
    }

    struct Ast_func
    {

    protected:
        int __Cursor = 0;
        
        // Utilities
        Tokens __tokens;
        ParserDecls __parser;
        void Register_Tokens(const Tokens& t);
        bool Has_Token() const;
        bool Match_Token(LexerIds id);
        bool Check_Token(LexerIds id) const;
        bool Advance_Token();
        Token Previous_Token() const;
        Token Current_Token() const;
        Token Peek_Token(int offset = 1) const;
        void Synchronize();
        void Reset_Cursor();
        std::unique_ptr<nodes::namespace_access> Read_Namespace_Access();
        bool Read_Type_Args(std::vector<std::unique_ptr<nodes::Type>>& args);

        // Node utilities
        vysionc::AstIds Get_Node_Id() const;
        bool Is_Declaration() const;
        bool Is_Statement() const;
        bool Is_Expression() const;
        bool Is_Type() const;
        bool Is_Literal() const;
        bool Is_Modifier() const;

    public:

        // Root
        std::unique_ptr<nodes::node> Transform_Node();
        std::unique_ptr<nodes::node> Transform_Namespace_Access();

        // Declarations
        std::unique_ptr<nodes::node> Transform_Vardecl();
        std::unique_ptr<nodes::node> Transform_VarMod();
        std::unique_ptr<nodes::node> Transform_FuncDecl();
        std::unique_ptr<nodes::node> Transform_ClassDecl();
        std::unique_ptr<nodes::node> Transform_StructDecl();
        std::unique_ptr<nodes::node> Transform_InterfaceDecl();
        std::unique_ptr<nodes::node> Transform_EnumDecl();
        std::unique_ptr<nodes::node> Transform_UnionDecl();
        std::unique_ptr<nodes::node> Transform_NamespaceDecl();
        std::unique_ptr<nodes::node> Transform_TypedefDecl();
        std::unique_ptr<nodes::node> Transform_TemplateDecl();
        std::unique_ptr<nodes::node> Transform_ImportDecl();
        std::unique_ptr<nodes::node> Transform_RequireDecl();
        std::unique_ptr<nodes::node> Transform_ModuleDecl();

        // Class bodies and members
        std::unique_ptr<nodes::node> Transform_ClassBody();
        std::unique_ptr<nodes::node> Transform_InterfaceBody();
        std::unique_ptr<nodes::node> Transform_ClassMember();
        std::unique_ptr<nodes::node> Transform_ConstructorDecl();
        std::unique_ptr<nodes::node> Transform_DestructorDecl();
        std::unique_ptr<nodes::node> Transform_PropertyDecl();
        std::unique_ptr<nodes::node> Transform_FieldDecl();
        std::unique_ptr<nodes::node> Transform_StaticClassDecl();
        std::unique_ptr<nodes::node> Transform_FriendDecl();
        std::unique_ptr<nodes::node> Transform_InheritanceDecl();

        // Functions
        std::unique_ptr<nodes::node> Transform_FunctionBody();
        std::unique_ptr<nodes::node> Transform_FunctionArgs();
        std::unique_ptr<nodes::node> Transform_OptionalArgs();
        std::unique_ptr<nodes::node> Transform_VargsDecl();
        std::unique_ptr<nodes::node> Transform_VargsTypedDecl();
        std::unique_ptr<nodes::node> Transform_FunctionOverload();
        std::unique_ptr<nodes::node> Transform_ConversionDecl();

        // Statements
        std::unique_ptr<nodes::node> Transform_Statement();
        std::unique_ptr<nodes::node> Transform_LetTupleStatement();
        std::unique_ptr<nodes::node> Transform_Block();
        std::unique_ptr<nodes::node> Transform_IfStatement();
        std::unique_ptr<nodes::node> Transform_IfConstStatement();
        std::unique_ptr<nodes::node> Transform_ForStatement();
        std::unique_ptr<nodes::node> Transform_WhileStatement();
        std::unique_ptr<nodes::node> Transform_MatchStatement();
        std::unique_ptr<nodes::node> Transform_MatchCase();
        std::unique_ptr<nodes::node> Transform_ReturnStatement();
        std::unique_ptr<nodes::node> Transform_YieldStatement();
        std::unique_ptr<nodes::node> Transform_YieldWhenStatement();
        std::unique_ptr<nodes::node> Transform_BreakStatement();
        std::unique_ptr<nodes::node> Transform_ContinueStatement();
        std::unique_ptr<nodes::node> Transform_SyncStatement();

        // Compile-time constructs
        std::unique_ptr<nodes::node> Transform_IfInlineDecl();
        std::unique_ptr<nodes::node> Transform_EndInlineDecl();

        // Expressions
        std::unique_ptr<nodes::node> Transform_Expression();
        std::unique_ptr<nodes::node> Transform_ValueExpr();
        std::unique_ptr<nodes::node> Transform_AssignmentExpr();
        std::unique_ptr<nodes::node> Transform_BinaryExpr();
        std::unique_ptr<nodes::node> Transform_UnaryExpr();
        std::unique_ptr<nodes::node> Transform_PostfixExpr();
        std::unique_ptr<nodes::node> Transform_PullExpr(std::unique_ptr<nodes::node> primary);
        std::unique_ptr<nodes::node> Transform_PrimaryExpr();
        std::unique_ptr<nodes::node> Transform_CallExpr();
        std::unique_ptr<nodes::node> Transform_MemberExpr();
        std::unique_ptr<nodes::node> Transform_IndexExpr();
        std::unique_ptr<nodes::node> Transform_NewExpr();
        std::unique_ptr<nodes::node> Transform_TupleExpr();
        std::unique_ptr<nodes::node> Transform_TupleDecl();
        std::unique_ptr<nodes::node> Transform_LambdaExpr();

        // Types
        std::unique_ptr<nodes::node> Transform_Type();
        std::unique_ptr<nodes::node> Transform_PrimitiveType();
        std::unique_ptr<nodes::node> Transform_CustomType();
        std::unique_ptr<nodes::node> Transform_ArrayType();
        std::unique_ptr<nodes::node> Transform_TupleType();
        std::unique_ptr<nodes::node> Transform_TemplateType();
        std::unique_ptr<nodes::node> Transform_PointerType();
        std::unique_ptr<nodes::node> Transform_ReferenceType();
        std::unique_ptr<nodes::node> Transform_ConstType();
        std::unique_ptr<nodes::node> Transform_RootType();
        std::unique_ptr<nodes::node> Transform_AutoType();

        // Literals
        std::unique_ptr<nodes::node> Transform_Literal();
        std::unique_ptr<nodes::node> Transform_IntegerLiteral();
        std::unique_ptr<nodes::node> Transform_FloatLiteral();
        std::unique_ptr<nodes::node> Transform_CharacterLiteral();
        std::unique_ptr<nodes::node> Transform_StringLiteral();
        std::unique_ptr<nodes::node> Transform_BooleanLiteral();
        std::unique_ptr<nodes::node> Transform_NullLiteral();
        std::unique_ptr<nodes::node> Transform_FormatLiteral();

        // Modifiers
        std::unique_ptr<nodes::node> Transform_AccessModifier();
        std::unique_ptr<nodes::node> Transform_TypeModifiers();
        std::unique_ptr<nodes::node> Transform_FunctionModifiers();
        std::unique_ptr<nodes::node> Transform_VariableModifiers();
        std::unique_ptr<nodes::node> Transform_ClassModifiers();

        // Special constructs
        std::unique_ptr<nodes::node> Transform_CastExpr();
        std::unique_ptr<nodes::node> Transform_TypeidExpr();
        std::unique_ptr<nodes::node> Transform_UnionidExpr();
        std::unique_ptr<nodes::node> Transform_SizeofExpr();
        std::unique_ptr<nodes::node> Transform_PromiseExpr();
        std::unique_ptr<nodes::node> Transform_AwaitExpr();
        std::unique_ptr<nodes::node> Transform_AsyncDecl();
        std::unique_ptr<nodes::node> Transform_AsyncVarDecl();
        std::unique_ptr<nodes::node> Transform_VolatileDecl();
        std::unique_ptr<nodes::node> Transform_UniqueDecl();
        std::unique_ptr<nodes::node> Transform_PartialDecl();
        std::unique_ptr<nodes::node> Transform_SealedDecl();
        std::unique_ptr<nodes::node> Transform_VirtualDecl();
        std::unique_ptr<nodes::node> Transform_OverrideDecl();
        std::unique_ptr<nodes::node> Transform_FinalDecl();

        // Operators
        std::unique_ptr<nodes::node> Transform_OperatorDecl();
        std::unique_ptr<nodes::node> Transform_OperatorOverload();
        std::unique_ptr<nodes::node> Transform_AssignmentOperator();
        std::unique_ptr<nodes::node> Transform_BinaryOperator();
        std::unique_ptr<nodes::node> Transform_UnaryOperator();

        // Parameters and arguments
        std::unique_ptr<nodes::node> Transform_Parameter();
        std::unique_ptr<nodes::node> Transform_ParameterList();
        std::unique_ptr<nodes::node> Transform_Argument();
        std::unique_ptr<nodes::node> Transform_ArgumentList();
    };
}

#endif
