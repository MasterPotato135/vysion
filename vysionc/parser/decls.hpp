
/*
======================================
file /vysionc/lex_decls.hpp


Description:
    Declares the parser routines responsible
    for recognizing and processing the syntactic
    structures supported by the Vysion language.

    Organizes parsing operations into declarations,
    statements, expressions, types, class members,
    and other language constructs.


======================================
*/

#ifndef LEX_DECLS_HPP
#define LEX_DECLS_HPP

#include <lexer/lexer.hpp>

namespace vysionc
{
    using Tokens = std::vector<Token_out>;

    struct ParserDecls
    {
        // Declarations
        void VarDecl();
        void FuncDecl();
        void ClassDecl();
        void StructDecl();
        void InterfaceDecl();
        void EnumDecl();
        void UnionDecl();
        void NamespaceDecl();
        void TypedefDecl();
        void TemplateDecl();
        void ImportDecl();
        void RequireDecl();
        void ModuleDecl();

        // Class members
        void ClassMember();
        void ConstructorDecl();
        void DestructorDecl();
        void PropertyDecl();
        void FieldDecl();
        void StaticClassDecl();
        void FriendDecl();
        void InheritanceDecl();

        // Functions
        void FunctionBody();
        void FunctionArgs();
        void OptionalArgs();
        void VargsDecl();
        void VargsTypedDecl();
        void FunctionOverload();
        void ConversionDecl();

        // Statements
        void Statement();
        void Block();
        void IfStatement();
        void IfConstStatement();
        void ForStatement();
        void WhileStatement();
        void MatchStatement();
        void MatchCase();
        void ReturnStatement();
        void YieldStatement();
        void BreakStatement();
        void ContinueStatement();
        void SyncStatement();

        // Compile-time constructs
        void IfInlineDecl();
        void EndInlineDecl();

        // Expressions
        void Expression();
        void ValueExpr();
        void AssignmentExpr();
        void BinaryExpr();
        void UnaryExpr();
        void PostfixExpr();
        void PrimaryExpr();
        void CallExpr();
        void MemberExpr();
        void IndexExpr();
        void NewExpr();
        void TupleExpr();
        void LambdaExpr();

        // Types
        void Type();
        void PrimitiveType();
        void CustomType();
        void ArrayType();
        void TupleType();
        void TemplateType();
        void PointerType();
        void ReferenceType();
        void ConstType();
        void RootType();
        void AutoType();

        // Literals
        void Literal();
        void IntegerLiteral();
        void FloatLiteral();
        void CharacterLiteral();
        void StringLiteral();
        void BooleanLiteral();
        void NullLiteral();
        void FormatLiteral();

        // Modifiers
        void AccessModifier();
        void TypeModifiers();
        void FunctionModifiers();
        void VariableModifiers();
        void ClassModifiers();

        // Special constructs
        void CastExpr();
        void TypeidExpr();
        void UnionidExpr();
        void SizeofExpr();
        void PromiseExpr();
        void AwaitExpr();
        void AsyncDecl();
        void AsyncVarDecl();
        void VolatileDecl();
        void UniqueDecl();
        void PartialDecl();
        void SealedDecl();
        void VirtualDecl();
        void OverrideDecl();
        void FinalDecl();

        // Operators
        void OperatorDecl();
        void OperatorOverload();
        void AssignmentOperator();
        void BinaryOperator();
        void UnaryOperator();

        // Parameters and arguments
        void Parameter();
        void ParameterList();
        void Argument();
        void ArgumentList();

        // Helpers
        void Consume();
        void Expect();
        void Skip();
    };
}

#endif
