
/*
======================================
file /vysionc/parser/decls.hpp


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

        bool ValidTypeFront(const Tokens& T, int cursor, int& end);
        bool ValidTypeBack(const Tokens& T, int cursor, int& b);
        void GetNamespaceFront(const Tokens& T, int cursor, int& b, bool& sucess);
        void GetNamespaceBack(const Tokens& T, int cursor, int& end, bool& sucess);
        // Declarations
        bool VarDecl(const Tokens& T, int cursor, int& endptr);
        bool FuncDecl(const Tokens& T, int cursor, int& endptr);
        bool ClassDecl(const Tokens& T, int cursor, int& endptr);

        bool ClassBody(const Tokens& T, int cursor, int& endptr);
        bool InterfaceBody(const Tokens& T, int cursor, int& endptr);

        bool StructDecl(const Tokens& T, int cursor, int& endptr);
        bool InterfaceDecl(const Tokens& T, int cursor, int& endptr);
        bool EnumDecl(const Tokens& T, int cursor, int& endptr);
        bool UnionDecl(const Tokens& T, int cursor, int& endptr);
        bool NamespaceDecl(const Tokens& T, int cursor, int& endptr);
        bool TypedefDecl(const Tokens& T, int cursor, int& endptr);
        bool TemplateDecl(const Tokens& T, int cursor, int& endptr);
        bool ImportDecl(const Tokens& T, int cursor, int& endptr);
        bool RequireDecl(const Tokens& T, int cursor, int& endptr);
        bool ModuleDecl(const Tokens& T, int cursor, int& endptr);

        // Class members
        bool ClassMember(const Tokens& T, int cursor, int& endptr);
        bool ConstructorDecl(const Tokens& T, int cursor, int& endptr);
        bool DestructorDecl(const Tokens& T, int cursor, int& endptr);
        bool PropertyDecl(const Tokens& T, int cursor, int& endptr);
        bool FieldDecl(const Tokens& T, int cursor, int& endptr);
        bool StaticClassDecl(const Tokens& T, int cursor, int& endptr);
        bool FriendDecl(const Tokens& T, int cursor, int& endptr);
        bool InheritanceDecl(const Tokens& T, int cursor, int& endptr);

        // Functions
        bool FunctionBody(const Tokens& T, int cursor, int& endptr);
        bool FunctionArgs(const Tokens& T, int cursor, int& endptr);
        bool OptionalArgs(const Tokens& T, int cursor, int& endptr);
        bool VargsDecl(const Tokens& T, int cursor, int& endptr);
        bool VargsTypedDecl(const Tokens& T, int cursor, int& endptr);
        bool FunctionOverload(const Tokens& T, int cursor, int& endptr);
        bool ConversionDecl(const Tokens& T, int cursor, int& endptr);

        // Statements
        bool Statement(const Tokens& T, int cursor, int& endptr);
        bool Block(const Tokens& T, int cursor, int& endptr);
        bool IfStatement(const Tokens& T, int cursor, int& endptr);
        bool IfConstStatement(const Tokens& T, int cursor, int& endptr);
        bool ForStatement(const Tokens& T, int cursor, int& endptr);
        bool WhileStatement(const Tokens& T, int cursor, int& endptr);
        bool MatchStatement(const Tokens& T, int cursor, int& endptr);
        bool MatchCase(const Tokens& T, int cursor, int& endptr);
        bool ReturnStatement(const Tokens& T, int cursor, int& endptr);
        bool YieldStatement(const Tokens& T, int cursor, int& endptr);
        bool YieldWhenStatement(const Tokens& T, int cursor, int& endptr);
        bool BreakStatement(const Tokens& T, int cursor, int& endptr);
        bool ContinueStatement(const Tokens& T, int cursor, int& endptr);
        bool SyncStatement(const Tokens& T, int cursor, int& endptr);

        // Compile-time constructs
        bool IfInlineDecl(const Tokens& T, int cursor, int& endptr);
        bool EndInlineDecl(const Tokens& T, int cursor, int& endptr);

        // Expressions
        bool Expression(const Tokens& T, int cursor, int& endptr);
        bool ValueExpr(const Tokens& T, int cursor, int& endptr);
        bool AssignmentExpr(const Tokens& T, int cursor, int& endptr);
        bool BinaryExpr(const Tokens& T, int cursor, int& endptr);
        bool UnaryExpr(const Tokens& T, int cursor, int& endptr);
        bool PostfixExpr(const Tokens& T, int cursor, int& endptr);
        bool PrimaryExpr(const Tokens& T, int cursor, int& endptr);
        bool CallExpr(const Tokens& T, int cursor, int& endptr);
        bool MemberExpr(const Tokens& T, int cursor, int& endptr);
        bool IndexExpr(const Tokens& T, int cursor, int& endptr);
        bool NewExpr(const Tokens& T, int cursor, int& endptr);
        bool TupleExpr(const Tokens& T, int cursor, int& endptr);

        bool TupleDecl(const Tokens& T, int cursor, int& endptr);
        bool LambdaExpr(const Tokens& T, int cursor, int& endptr);

        // Types
        bool Type(const Tokens& T, int cursor, int& endptr);
        bool PrimitiveType(const Tokens& T, int cursor, int& endptr);
        bool CustomType(const Tokens& T, int cursor, int& endptr);
        bool ArrayType(const Tokens& T, int cursor, int& endptr);
        bool TupleType(const Tokens& T, int cursor, int& endptr);
        bool TemplateType(const Tokens& T, int cursor, int& endptr);
        bool PointerType(const Tokens& T, int cursor, int& endptr);
        bool ReferenceType(const Tokens& T, int cursor, int& endptr);
        bool ConstType(const Tokens& T, int cursor, int& endptr);
        bool RootType(const Tokens& T, int cursor, int& endptr);
        bool AutoType(const Tokens& T, int cursor, int& endptr);

        // Literals
        bool Literal(const Tokens& T, int cursor, int& endptr);
        bool IntegerLiteral(const Tokens& T, int cursor, int& endptr);
        bool FloatLiteral(const Tokens& T, int cursor, int& endptr);
        bool CharacterLiteral(const Tokens& T, int cursor, int& endptr);
        bool StringLiteral(const Tokens& T, int cursor, int& endptr);
        bool BooleanLiteral(const Tokens& T, int cursor, int& endptr);
        bool NullLiteral(const Tokens& T, int cursor, int& endptr);
        bool FormatLiteral(const Tokens& T, int cursor, int& endptr);

        // Modifiers
        bool AccessModifier(const Tokens& T, int cursor, int& endptr);
        bool TypeModifiers(const Tokens& T, int cursor, int& endptr);
        bool FunctionModifiers(const Tokens& T, int cursor, int& endptr);
        bool VariableModifiers(const Tokens& T, int cursor, int& endptr);
        bool ClassModifiers(const Tokens& T, int cursor, int& endptr);

        // Special constructs
        bool CastExpr(const Tokens& T, int cursor, int& endptr);
        bool TypeidExpr(const Tokens& T, int cursor, int& endptr);
        bool UnionidExpr(const Tokens& T, int cursor, int& endptr);
        bool SizeofExpr(const Tokens& T, int cursor, int& endptr);
        bool PromiseExpr(const Tokens& T, int cursor, int& endptr);
        bool AwaitExpr(const Tokens& T, int cursor, int& endptr);
        bool AsyncDecl(const Tokens& T, int cursor, int& endptr);
        bool AsyncVarDecl(const Tokens& T, int cursor, int& endptr);
        bool VolatileDecl(const Tokens& T, int cursor, int& endptr);
        bool UniqueDecl(const Tokens& T, int cursor, int& endptr);
        bool PartialDecl(const Tokens& T, int cursor, int& endptr);
        bool SealedDecl(const Tokens& T, int cursor, int& endptr);
        bool VirtualDecl(const Tokens& T, int cursor, int& endptr);
        bool OverrideDecl(const Tokens& T, int cursor, int& endptr);
        bool FinalDecl(const Tokens& T, int cursor, int& endptr);

        // Operators
        bool OperatorDecl(const Tokens& T, int cursor, int& endptr);
        bool OperatorOverload(const Tokens& T, int cursor, int& endptr);
        bool AssignmentOperator(const Tokens& T, int cursor, int& endptr);
        bool BinaryOperator(const Tokens& T, int cursor, int& endptr);
        bool UnaryOperator(const Tokens& T, int cursor, int& endptr);

        // Parameters and arguments
        bool Parameter(const Tokens& T, int cursor, int& endptr);
        bool ParameterList(const Tokens& T, int cursor, int& endptr);
        bool Argument(const Tokens& T, int cursor, int& endptr);
        bool ArgumentList(const Tokens& T, int cursor, int& endptr);

        // Helpers
        bool Consume(const Tokens& T, int cursor, int& endptr);
        bool Expect(const Tokens& T, int cursor, int& endptr);
        bool Skip(const Tokens& T, int cursor, int& endptr);
    };
}

#endif
