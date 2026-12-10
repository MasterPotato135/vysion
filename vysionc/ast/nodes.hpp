#ifndef NODES_HPP
#define NODES_HPP

#include <ast/ids.hpp>
#include <lexer/lexer.hpp>
#include <memory>
#include <string>
#include <vector>

namespace vysionc
{
    namespace nodes
    {
        struct Type;
        struct Expr;
        struct Statement;
        struct Block;
        struct item;
        struct FuncDecl;
        struct ClassDecl;
        struct ClassMember;
        struct MatchCase;
        struct VarDecl;
        struct FieldDecl;
        struct TypedefDecl;
        struct ClassBody;
        struct Argument;

        struct node
        {
            node();
            virtual ~node();

            vysionc::AstIds id;

        };

        struct namespace_access : node
        {
            namespace_access();
            ~namespace_access();

            std::vector<std::string> Names;
        };

        struct Type : node
        {
            Type();
            ~Type();

            bool is_const = false;
            bool is_root = false;
            LexerIds base = LexerIds::UNKNOWN;
            std::unique_ptr<namespace_access> name;
            std::vector<std::unique_ptr<Type>> args;
            std::vector<std::unique_ptr<Expr>> value_args;
            int pointers = 0;
            int references = 0;
            int arrays = 0;
        };

        struct item : node
        {
            item();
            ~item();

            std::string name = "";
            std::unique_ptr<Type> t;
            bool is_mut = false;
            bool is_varg = false;
            bool is_template_type_parameter = false;
            bool is_template_value_parameter = false;
            std::unique_ptr<Type> default_type;
            std::unique_ptr<Expr> default_value;
        };

        struct VarDecl : node
        {
            VarDecl();
            ~VarDecl();

            std::string name = "";
            std::unique_ptr<Type> type;
            bool is_volatile = false;
            bool is_yield = false;
            std::unique_ptr<Expr> init;
        };

        struct tuple : node
        {
            tuple();
            ~tuple();

            std::vector<std::unique_ptr<item>> t;
        };

        struct FuncDecl : node
        {
            FuncDecl();
            ~FuncDecl();

            std::string name = "";
            bool is_static = false;
            bool is_inline = false;
            bool is_virtual = false;
            bool is_override = false;
            bool is_final = false;
            bool is_async = false;
            bool is_sync = false;
            bool is_yield = false;
            // Operator implemented by this member (overload OP), or UNKNOWN for ordinary functions.
            LexerIds operator_op = LexerIds::UNKNOWN;
            std::unique_ptr<Type> return_type;
            std::vector<std::unique_ptr<item>> params;
            std::unique_ptr<Block> body;
        };

        struct Expr : node
        {
            Expr();
            ~Expr();


        };

        struct ValueExpr : Expr
        {
            ValueExpr();
            ~ValueExpr();

            std::string value = "";
        };

        struct Binary : Expr
        {
            Binary();
            ~Binary();

            std::vector<LexerIds> ops;
            std::vector<std::unique_ptr<Expr>> operands;
        };

        struct AssignmentExpr : Expr
        {
            AssignmentExpr();
            ~AssignmentExpr();

            LexerIds op = LexerIds::OP_ASSIGN;
            std::unique_ptr<Expr> target;
            std::unique_ptr<Expr> value;
        };

        struct UnaryExpr : Expr
        {
            UnaryExpr();
            ~UnaryExpr();

            LexerIds op = LexerIds::UNKNOWN;
            std::unique_ptr<Expr> operand;
        };

        struct PostfixExpr : Expr
        {
            PostfixExpr();
            ~PostfixExpr();

            std::unique_ptr<Expr> primary;
            std::vector<std::unique_ptr<Expr>> parts;
        };

        struct CallExpr : Expr
        {
            CallExpr();
            ~CallExpr();

            std::vector<std::unique_ptr<Expr>> args;
        };

        struct MemberExpr : Expr
        {
            MemberExpr();
            ~MemberExpr();

            std::string name = "";
        };

        struct IndexExpr : Expr
        {
            IndexExpr();
            ~IndexExpr();

            std::unique_ptr<Expr> index;
        };

        struct NewExpr : Expr
        {
            NewExpr();
            ~NewExpr();

            std::unique_ptr<Type> type;
            std::vector<std::unique_ptr<Expr>> args;

            // new T[...] creates an array of T.
            bool is_array = false;
            // new T[auto] takes its length from the literal initializer.
            bool is_auto_size = false;
            // Array length expression, e.g. the 10 in new char[10]. Null for [auto].
            std::unique_ptr<Expr> size;
            // Optional literal initializer, e.g. the "Hello" in new char[auto]"Hello".
            std::unique_ptr<Expr> init;
        };

        struct TupleExpr : Expr
        {
            TupleExpr();
            ~TupleExpr();

            std::vector<std::unique_ptr<Expr>> items;
        };

        struct LambdaExpr : Expr
        {
            LambdaExpr();
            ~LambdaExpr();

            std::vector<std::unique_ptr<item>> params;
            std::unique_ptr<Block> body;
            std::unique_ptr<Expr> expr;
        };

        struct PrimaryExpr : Expr
        {
            PrimaryExpr();
            ~PrimaryExpr();

            std::unique_ptr<node> value;
        };

        struct CastExpr : Expr
        {
            CastExpr();
            ~CastExpr();

            LexerIds kind = LexerIds::CAST;
            std::unique_ptr<Type> target;
            std::unique_ptr<Expr> operand;
        };

        struct TypeidExpr : Expr
        {
            TypeidExpr();
            ~TypeidExpr();

            std::unique_ptr<Type> type;
            std::unique_ptr<Expr> expr;
        };

        struct UnionidExpr : Expr
        {
            UnionidExpr();
            ~UnionidExpr();

            std::unique_ptr<Expr> operand;
        };

        // name.pull<T>(): reads the next value of a vargs parameter as T.
        struct PullExpr : Expr
        {
            PullExpr();
            ~PullExpr();

            std::string target = "";
            std::unique_ptr<Type> type;
        };

        struct SizeofExpr : Expr
        {
            SizeofExpr();
            ~SizeofExpr();

            std::unique_ptr<Type> type;
            std::unique_ptr<Expr> expr;
        };

        struct PromiseExpr : Expr
        {
            PromiseExpr();
            ~PromiseExpr();

            std::unique_ptr<Type> type;
        };

        struct AwaitExpr : Expr
        {
            AwaitExpr();
            ~AwaitExpr();

            std::unique_ptr<Expr> operand;
        };

        struct Statement : node
        {
            Statement();
            ~Statement();


        };

        struct ExprStatement : Statement
        {
            ExprStatement();
            ~ExprStatement();

            std::unique_ptr<node> value;
        };

        struct LetTupleStatement : Statement
        {
            LetTupleStatement();
            ~LetTupleStatement();

            std::vector<std::string> names;
            mutable std::vector<std::unique_ptr<Type>> types;
            std::unique_ptr<Expr> value;
        };

        struct Block : Statement
        {
            Block();
            ~Block();

            std::vector<std::unique_ptr<Statement>> statements;
        };

        struct IfStatement : Statement
        {
            IfStatement();
            ~IfStatement();

            std::vector<std::unique_ptr<Expr>> conds;
            std::vector<std::unique_ptr<Block>> bodies;
            std::unique_ptr<Block> else_body;
        };

        struct IfConstStatement : IfStatement
        {
            IfConstStatement();
            ~IfConstStatement();

            // Index of the branch chosen at compile time: a condition index, conds.size() for
            // the else body, or npos while unresolved. Written by sema, read by bytegen.
            mutable std::size_t selected_branch = static_cast<std::size_t>(-1);
        };

        struct WhileStatement : Statement
        {
            WhileStatement();
            ~WhileStatement();

            std::unique_ptr<Expr> cond;
            std::unique_ptr<Block> body;
        };

        struct ForStatement : Statement
        {
            ForStatement();
            ~ForStatement();

            std::unique_ptr<Expr> iterated;
            std::unique_ptr<Expr> iterable;
            mutable std::unique_ptr<Type> var_type;
            std::string var_name = "";
            std::unique_ptr<Block> body;
        };

        struct ReturnStatement : Statement
        {
            ReturnStatement();
            ~ReturnStatement();

            std::unique_ptr<Expr> value;
        };

        struct YieldStatement : Statement
        {
            YieldStatement();
            ~YieldStatement();

            std::unique_ptr<Expr> value;
        };

        struct YieldWhenStatement : Statement
        {
            YieldWhenStatement();
            ~YieldWhenStatement();

            std::unique_ptr<Block> body;
        };

        struct BreakStatement : Statement
        {
            BreakStatement();
            ~BreakStatement();


        };

        struct ContinueStatement : Statement
        {
            ContinueStatement();
            ~ContinueStatement();


        };

        struct SyncStatement : Statement
        {
            SyncStatement();
            ~SyncStatement();

            std::unique_ptr<node> inner;
        };

        struct MatchCase : Statement
        {
            MatchCase();
            ~MatchCase();

            std::unique_ptr<Expr> value;
            std::unique_ptr<Block> body;
        };

        struct MatchStatement : Statement
        {
            MatchStatement();
            ~MatchStatement();

            std::unique_ptr<Expr> subject;
            std::vector<std::unique_ptr<MatchCase>> cases;
        };

        struct ClassMember : node
        {
            ClassMember();
            ~ClassMember();

            std::string name = "";
            LexerIds access = LexerIds::PUBLIC;
            // true when the access modifier was written in the source (the Entry Point requires `public`).
            bool has_access = false;
            std::unique_ptr<Expr> expr;
            std::unique_ptr<node> member;
        };

        struct ClassDecl : node
        {
            ClassDecl();
            ~ClassDecl();

            std::string name = "";
            bool is_struct = false;
            bool is_sealed = false;
            bool is_partial = false;
            bool is_unique = false;
            mutable bool is_template_instance = false;
            mutable bool template_used = false;
            // True for classes declared as 'static class': a namespace of static members only.
            bool is_static_class = false;
            // `public` written explicitly before the class: only a public class can hold the Entry Point.
            bool is_public = false;
            std::vector<std::unique_ptr<namespace_access>> bases;
            std::vector<std::unique_ptr<FuncDecl>> funcs;
            std::vector<std::unique_ptr<ClassMember>> members;
            std::vector<std::unique_ptr<ClassDecl>> Class;
            std::unique_ptr<ClassBody> body;
        };

        struct StructDecl : ClassDecl
        {
            StructDecl();
            ~StructDecl();


        };

        struct ClassBody : node
        {
            ClassBody();
            ~ClassBody();

            std::vector<std::unique_ptr<node>> members;
        };

        struct InterfaceDecl : node
        {
            InterfaceDecl();
            ~InterfaceDecl();

            std::string name = "";
            std::vector<std::unique_ptr<namespace_access>> bases;
            std::unique_ptr<node> body;
        };

        struct InterfaceBody : node
        {
            InterfaceBody();
            ~InterfaceBody();

            std::vector<std::unique_ptr<FuncDecl>> signatures;
        };

        struct InheritanceDecl : node
        {
            InheritanceDecl();
            ~InheritanceDecl();

            std::vector<std::unique_ptr<namespace_access>> bases;
            std::vector<LexerIds> visibility;
        };

        struct EnumDecl : node
        {
            EnumDecl();
            ~EnumDecl();

            std::string name = "";
            std::unique_ptr<Type> base_type;
            std::vector<std::string> names;
            std::vector<std::unique_ptr<Expr>> values;
        };

        struct UnionDecl : node
        {
            UnionDecl();
            ~UnionDecl();

            std::string name = "";
            std::vector<std::unique_ptr<Type>> types;
        };

        struct NamespaceDecl : node
        {
            NamespaceDecl();
            ~NamespaceDecl();

            std::unique_ptr<namespace_access> name;
            bool is_file_level = false;
            std::vector<std::unique_ptr<node>> declarations;
        };

        struct TypedefDecl : node
        {
            TypedefDecl();
            ~TypedefDecl();

            bool is_unique = false;
            bool is_format = false;
            std::string alias = "";
            std::unique_ptr<Type> target;
            struct Rule
            {
                std::string specifier;
                std::unique_ptr<Type> type;
            };
            std::vector<Rule> format_rules;
        };

        struct TemplateDecl : node
        {
            TemplateDecl();
            ~TemplateDecl();

            std::vector<std::unique_ptr<item>> params;
            std::unique_ptr<node> decl;
            mutable std::vector<std::unique_ptr<ClassDecl>> instances;
            mutable std::string unsupported_reason;
        };

        struct ModuleDecl : node
        {
            ModuleDecl();
            ~ModuleDecl();

            std::unique_ptr<namespace_access> name;
            bool exports_all = false;
        };

        struct ImportDecl : node
        {
            ImportDecl();
            ~ImportDecl();

            std::unique_ptr<namespace_access> path;
        };

        struct RequireDecl : node
        {
            RequireDecl();
            ~RequireDecl();

            std::unique_ptr<Expr> path;
        };

        struct RequireExpr : Expr
        {
            RequireExpr();
            ~RequireExpr();
            std::unique_ptr<Expr> path;
        };

        struct ConstructorDecl : node
        {
            ConstructorDecl();
            ~ConstructorDecl();

            std::vector<std::unique_ptr<item>> params;
            bool is_default = false;
            std::unique_ptr<Block> body;
        };

        struct DestructorDecl : node
        {
            DestructorDecl();
            ~DestructorDecl();

            bool is_virtual = false;
            bool is_override = false;
            bool is_final = false;
            std::unique_ptr<Block> body;
        };

        struct FieldDecl : node
        {
            FieldDecl();
            ~FieldDecl();

            // True for 'static' fields: one value shared by all instances of the class.
            bool is_static = false;
            // Volatile fields must keep each source-level read and write observable.
            bool is_volatile = false;
            std::string name = "";
            std::unique_ptr<Type> type;
            std::unique_ptr<Expr> init;
        };

        struct PropertyDecl : FieldDecl
        {
            PropertyDecl();

            bool has_getter = true;
            bool has_setter = true;
            bool has_custom_accessors = false;
        };

        struct StaticClassDecl : node
        {
            StaticClassDecl();
            ~StaticClassDecl();

            std::unique_ptr<ClassDecl> cls;
        };

        struct FriendDecl : node
        {
            FriendDecl();
            ~FriendDecl();

            bool is_class = false;
            std::unique_ptr<namespace_access> name;
            std::unique_ptr<Type> return_type;
            std::vector<std::unique_ptr<item>> params;
        };

        struct AccessModifier : node
        {
            AccessModifier();
            ~AccessModifier();

            LexerIds access = LexerIds::PUBLIC;
        };

        struct TypeModifiers : node
        {
            TypeModifiers();
            ~TypeModifiers();

            bool is_const = false;
            bool is_volatile = false;
            bool is_mut = false;
        };
        
        struct FunctionModifiers : node
        {
            FunctionModifiers();
            ~FunctionModifiers();

            bool is_static = false;
            bool is_inline = false;
            bool is_virtual = false;
            bool is_override = false;
            bool is_final = false;
            bool is_async = false;
            bool is_sync = false;
            bool is_yield = false;
        };

        struct VariableModifiers : node
        {
            VariableModifiers();
            ~VariableModifiers();

            bool is_static = false;
            bool is_volatile = false;
            bool is_const = false;
        };

        struct ClassModifiers : node
        {
            ClassModifiers();
            ~ClassModifiers();

            bool is_sealed = false;
            bool is_partial = false;
            bool is_unique = false;
        };

        struct VarMod : node
        {
            //var modification
            VarMod();
            ~VarMod();

            std::unique_ptr<Expr> value;
        };

        struct FunctionBody : node
        {
            FunctionBody();
            ~FunctionBody();

            std::unique_ptr<Block> body;
        };

        struct FunctionArgs : node
        {
            FunctionArgs();
            ~FunctionArgs();

            std::vector<std::unique_ptr<item>> params;
        };

        struct OptionalArgs : node
        {
            OptionalArgs();
            ~OptionalArgs();

            std::vector<std::unique_ptr<item>> params;
        };

        struct VargsDecl : node
        {
            VargsDecl();
            ~VargsDecl();

            std::string name = "";
        };

        struct VargsTypedDecl : node
        {
            VargsTypedDecl();
            ~VargsTypedDecl();

            std::unique_ptr<Type> type;
            std::string name = "";
        };

        struct FunctionOverload : node
        {
            FunctionOverload();
            ~FunctionOverload();

            LexerIds op = LexerIds::UNKNOWN;
            std::vector<std::unique_ptr<item>> params;
            std::unique_ptr<Block> body;
        };

        struct ConversionDecl : node
        {
            ConversionDecl();
            ~ConversionDecl();

            bool is_static = false;
            std::unique_ptr<Type> target;
            std::vector<std::unique_ptr<item>> params;
            std::unique_ptr<Block> body;
        };

        struct IfInlineDecl : node
        {
            IfInlineDecl();
            ~IfInlineDecl();

            std::unique_ptr<Expr> cond;
            std::vector<std::unique_ptr<node>> members;
            mutable bool selected = false;
            mutable bool resolved = false;
        };

        struct EndInlineDecl : node
        {
            EndInlineDecl();
            ~EndInlineDecl();


        };

        struct AsyncDecl : node
        {
            AsyncDecl();
            ~AsyncDecl();

            std::unique_ptr<FuncDecl> func;
        };

        struct AsyncVarDecl : node
        {
            AsyncVarDecl();
            ~AsyncVarDecl();

            std::unique_ptr<FieldDecl> field;
        };

   

        struct VolatileDecl : node
        {
            VolatileDecl();
            ~VolatileDecl();

            std::unique_ptr<VarDecl> var;
        };

        struct UniqueDecl : node
        {
            UniqueDecl();
            ~UniqueDecl();

            std::unique_ptr<TypedefDecl> typedef_decl;
        };

        struct PartialDecl : node
        {
            PartialDecl();
            ~PartialDecl();

            std::unique_ptr<ClassDecl> cls;
        };

        struct SealedDecl : node
        {
            SealedDecl();
            ~SealedDecl();

            std::unique_ptr<ClassDecl> cls;
        };

        struct VirtualDecl : node
        {
            VirtualDecl();
            ~VirtualDecl();

            std::unique_ptr<node> member;
        };

        struct OverrideDecl : node
        {
            OverrideDecl();
            ~OverrideDecl();

            std::unique_ptr<node> member;
        };

        struct FinalDecl : node
        {
            FinalDecl();
            ~FinalDecl();

            std::unique_ptr<node> member;
        };

        struct OperatorDecl : node
        {
            OperatorDecl();
            ~OperatorDecl();

            LexerIds op = LexerIds::UNKNOWN;
            std::vector<std::unique_ptr<item>> params;
            std::unique_ptr<Block> body;
        };

        struct OperatorOverload : node
        {
            OperatorOverload();
            ~OperatorOverload();

            LexerIds op = LexerIds::UNKNOWN;
        };

        struct AssignmentOperator : node
        {
            AssignmentOperator();
            ~AssignmentOperator();

            LexerIds op = LexerIds::UNKNOWN;
        };

        struct BinaryOperator : node
        {
            BinaryOperator();
            ~BinaryOperator();

            LexerIds op = LexerIds::UNKNOWN;
        };

        struct UnaryOperator : node
        {
            UnaryOperator();
            ~UnaryOperator();

            LexerIds op = LexerIds::UNKNOWN;
        };

        struct Parameter : item
        {
            Parameter();
            ~Parameter();


        };

        struct ParameterList : node
        {
            ParameterList();
            ~ParameterList();

            std::vector<std::unique_ptr<Parameter>> params;
        };

        struct Argument : node
        {
            Argument();
            ~Argument();

            std::unique_ptr<Expr> value;
        };

        struct ArgumentList : node
        {
            ArgumentList();
            ~ArgumentList();

            std::vector<std::unique_ptr<Argument>> args;
        };

        struct PrimitiveType : Type
        {
            PrimitiveType();
            ~PrimitiveType();


        };

        struct CustomType : Type
        {
            CustomType();
            ~CustomType();


        };

        struct ArrayType : Type
        {
            ArrayType();
            ~ArrayType();


        };

        struct TupleType : Type
        {
            TupleType();
            ~TupleType();

            std::vector<std::unique_ptr<Type>> items;
        };

        struct TemplateType : Type
        {
            TemplateType();
            ~TemplateType();


        };

        struct PointerType : Type
        {
            PointerType();
            ~PointerType();


        };

        struct ReferenceType : Type
        {
            ReferenceType();
            ~ReferenceType();


        };

        struct ConstType : Type
        {
            ConstType();
            ~ConstType();


        };

        struct RootType : Type
        {
            RootType();
            ~RootType();


        };

        struct AutoType : Type
        {
            AutoType();
            ~AutoType();


        };

        struct IntegerLiteral : ValueExpr
        {
            IntegerLiteral();
            ~IntegerLiteral();


        };

        struct FloatLiteral : ValueExpr
        {
            FloatLiteral();
            ~FloatLiteral();


        };

        struct CharacterLiteral : ValueExpr
        {
            CharacterLiteral();
            ~CharacterLiteral();


        };

        struct StringLiteral : ValueExpr
        {
            StringLiteral();
            ~StringLiteral();


        };

        struct BooleanLiteral : ValueExpr
        {
            BooleanLiteral();
            ~BooleanLiteral();


        };

        struct NullLiteral : ValueExpr
        {
            NullLiteral();
            ~NullLiteral();


        };

        struct FormatLiteral : ValueExpr
        {
            FormatLiteral();
            ~FormatLiteral();


        };

        struct tupleItem : node
        {
            tupleItem();
            ~tupleItem();

            std::unique_ptr<Type> t;
        };

        struct Templates
        {
            Templates();
            ~Templates();

            std::vector<std::unique_ptr<Type>> T;
        };
        struct Program : node
        {
            Program();
            ~Program();

            // Every top-level declaration, in source order (same shape sema receives).
            std::vector<std::unique_ptr<node>> declarations;
        };
    }
}

#endif
