#ifndef AST_IDS_HPP
#define AST_IDS_HPP
namespace vysionc
{
    namespace vysionc
{
    enum class AstIds
    {
        NODE,
        NAMESPACE_ACCESS,
        // Declarations
        VAR_DECL,
        VAR_MOD,
        FUNC_DECL,
        CLASS_DECL,
        STRUCT_DECL,
        INTERFACE_DECL,
        ENUM_DECL,
        UNION_DECL,
        NAMESPACE_DECL,
        TYPEDEF_DECL,
        TEMPLATE_DECL,
        IMPORT_DECL,
        REQUIRE_DECL,
        REQUIRE_EXPR,
        MODULE_DECL,

        // Class bodies and members
        CLASS_BODY,
        INTERFACE_BODY,
        CLASS_MEMBER,
        CONSTRUCTOR_DECL,
        DESTRUCTOR_DECL,
        PROPERTY_DECL,
        FIELD_DECL,
        STATIC_CLASS_DECL,
        FRIEND_DECL,
        INHERITANCE_DECL,

        // Functions
        FUNCTION_BODY,
        FUNCTION_ARGS,
        OPTIONAL_ARGS,
        VARGS_DECL,
        VARGS_TYPED_DECL,
        FUNCTION_OVERLOAD,
        CONVERSION_DECL,

        // Statements
        STATEMENT,
        BLOCK,
        IF_STATEMENT,
        IF_CONST_STATEMENT,
        FOR_STATEMENT,
        WHILE_STATEMENT,
        MATCH_STATEMENT,
        MATCH_CASE,
        RETURN_STATEMENT,
        YIELD_STATEMENT,
        YIELD_WHEN_STATEMENT,
        BREAK_STATEMENT,
        CONTINUE_STATEMENT,
        SYNC_STATEMENT,
        LET_TUPLE_STATEMENT,

        // Compile-time constructs
        IF_INLINE_DECL,
        END_INLINE_DECL,

        // Expressions
        EXPRESSION,
        VALUE_EXPR,
        ASSIGNMENT_EXPR,
        BINARY_EXPR,
        UNARY_EXPR,
        POSTFIX_EXPR,
        PRIMARY_EXPR,
        CALL_EXPR,
        MEMBER_EXPR,
        INDEX_EXPR,
        NEW_EXPR,
        TUPLE_EXPR,
        TUPLE_DECL,
        LAMBDA_EXPR,

        // Types
        TYPE,
        PRIMITIVE_TYPE,
        CUSTOM_TYPE,
        ARRAY_TYPE,
        TUPLE_TYPE,
        TEMPLATE_TYPE,
        POINTER_TYPE,
        REFERENCE_TYPE,
        CONST_TYPE,
        ROOT_TYPE,
        AUTO_TYPE,

        // Literals
        LITERAL,
        INTEGER_LITERAL,
        FLOAT_LITERAL,
        CHARACTER_LITERAL,
        STRING_LITERAL,
        BOOLEAN_LITERAL,
        NULL_LITERAL,
        FORMAT_LITERAL,

        // Modifiers
        ACCESS_MODIFIER,
        TYPE_MODIFIERS,
        FUNCTION_MODIFIERS,
        VARIABLE_MODIFIERS,
        CLASS_MODIFIERS,

        // Special constructs
        CAST_EXPR,
        TYPEID_EXPR,
        UNIONID_EXPR,
        PULL_EXPR,
        SIZEOF_EXPR,
        PROMISE_EXPR,
        AWAIT_EXPR,
        ASYNC_DECL,
        ASYNC_VAR_DECL,
        VOLATILE_DECL,
        UNIQUE_DECL,
        PARTIAL_DECL,
        SEALED_DECL,
        VIRTUAL_DECL,
        OVERRIDE_DECL,
        FINAL_DECL,

        // Operators
        OPERATOR_DECL,
        OPERATOR_OVERLOAD,
        ASSIGNMENT_OPERATOR,
        BINARY_OPERATOR,
        UNARY_OPERATOR,

        // Parameters and arguments
        PARAMETER,
        PARAMETER_LIST,
        ARGUMENT,
        ARGUMENT_LIST,

        // A named constant of an enum, e.g. Platform.WINDOWS.
        ENUM_MEMBER
        };
    }
}
#endif
