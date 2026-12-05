   // Expressions

   /*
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
*/

#include <ast/ast_funcs.hpp>
#include <parser/parserTypes.hpp>

namespace vysionc
{
    nodes::Expr::Expr() {}
    nodes::Expr::~Expr() {}

    nodes::ValueExpr::ValueExpr() {}
    nodes::ValueExpr::~ValueExpr() {}

    nodes::IntegerLiteral::IntegerLiteral() {}
    nodes::IntegerLiteral::~IntegerLiteral() {}
    nodes::FloatLiteral::FloatLiteral() {}
    nodes::FloatLiteral::~FloatLiteral() {}
    nodes::CharacterLiteral::CharacterLiteral() {}
    nodes::CharacterLiteral::~CharacterLiteral() {}
    nodes::StringLiteral::StringLiteral() {}
    nodes::StringLiteral::~StringLiteral() {}
    nodes::BooleanLiteral::BooleanLiteral() {}
    nodes::BooleanLiteral::~BooleanLiteral() {}
    nodes::NullLiteral::NullLiteral() {}
    nodes::NullLiteral::~NullLiteral() {}
    nodes::FormatLiteral::FormatLiteral() {}
    nodes::FormatLiteral::~FormatLiteral() {}

    nodes::PrimitiveType::PrimitiveType() {}
    nodes::PrimitiveType::~PrimitiveType() {}
    nodes::CustomType::CustomType() {}
    nodes::CustomType::~CustomType() {}
    nodes::TupleType::TupleType() {}
    nodes::TupleType::~TupleType() {}
    nodes::TemplateType::TemplateType() {}
    nodes::TemplateType::~TemplateType() {}
    nodes::AutoType::AutoType() {}
    nodes::AutoType::~AutoType() {}

    std::unique_ptr<nodes::node> Ast_func::Transform_Type()
    {
        int end = -1;
        if(!__parser.Type(__tokens, __Cursor, end))
        {
            return nullptr;
        }

        auto type = std::make_unique<nodes::Type>();
        type->id = vysionc::AstIds::TYPE;

        if(Match_Token(LexerIds::CONST))
        {
            type->is_const = true;
        }
        if(Match_Token(LexerIds::ROOT))
        {
            type->is_root = true;
        }

        if(ParserTypes::IsPrimitive(__tokens, __Cursor) || Check_Token(LexerIds::AUTO))
        {
            type->base = Current_Token().id;
            Advance_Token();
        }
        else if(Check_Token(LexerIds::TUPLE))
        {
            type->base = LexerIds::TUPLE;
            Advance_Token();
            if(Check_Token(LexerIds::OP_LESS) && !Read_Type_Args(type->args))
            {
                return nullptr;
            }
        }
        else
        {
            type->name = Read_Namespace_Access();
            if(!type->name)
            {
                return nullptr;
            }
            if(Check_Token(LexerIds::OP_LESS) && !Read_Type_Args(type->args))
            {
                return nullptr;
            }
        }

        while(true)
        {
            if(Match_Token(LexerIds::OP_MUL) || Match_Token(LexerIds::OP_POINTER))
            {
                type->pointers++;
            }
            else if(Match_Token(LexerIds::OP_REFERENCE) || Match_Token(LexerIds::OP_BITWISE_AND))
            {
                type->references++;
            }
            else if(Check_Token(LexerIds::LEFT_BRACKET) && ParserStatement::Is(__tokens, __Cursor + 1, LexerIds::RIGHT_BRACKET))
            {
                Advance_Token();
                Advance_Token();
                type->arrays++;
            }
            else
            {
                break;
            }
        }

        __Cursor = end + 1;
        return type;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_PrimitiveType()
    {
        if(!ParserTypes::IsPrimitive(__tokens, __Cursor))
        {
            return nullptr;
        }

        auto type = std::make_unique<nodes::PrimitiveType>();
        type->id = vysionc::AstIds::PRIMITIVE_TYPE;
        type->base = Current_Token().id;
        Advance_Token();
        return type;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_CustomType()
    {
        if(!Check_Token(LexerIds::UNKNOWN))
        {
            return nullptr;
        }

        auto type = std::make_unique<nodes::CustomType>();
        type->id = vysionc::AstIds::CUSTOM_TYPE;
        type->name = Read_Namespace_Access();
        if(!type->name)
        {
            return nullptr;
        }
        return type;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_TupleType()
    {
        if(!Check_Token(LexerIds::TUPLE))
        {
            return nullptr;
        }

        auto type = std::make_unique<nodes::TupleType>();
        type->id = vysionc::AstIds::TUPLE_TYPE;
        type->base = LexerIds::TUPLE;
        Advance_Token();
        if(Check_Token(LexerIds::OP_LESS) && !Read_Type_Args(type->items))
        {
            return nullptr;
        }
        return type;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_TemplateType()
    {
        if(!Check_Token(LexerIds::UNKNOWN))
        {
            return nullptr;
        }

        auto type = std::make_unique<nodes::TemplateType>();
        type->id = vysionc::AstIds::TEMPLATE_TYPE;
        type->name = Read_Namespace_Access();
        if(!type->name || !Read_Type_Args(type->args))
        {
            return nullptr;
        }
        return type;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_ConstType()
    {
        if(!Match_Token(LexerIds::CONST))
        {
            return nullptr;
        }

        auto type = Transform_Type();
        if(type)
        {
            static_cast<nodes::Type*>(type.get())->is_const = true;
        }
        return type;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_RootType()
    {
        if(!Match_Token(LexerIds::ROOT))
        {
            return nullptr;
        }

        auto type = Transform_Type();
        if(type)
        {
            static_cast<nodes::Type*>(type.get())->is_root = true;
        }
        return type;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_AutoType()
    {
        if(!Check_Token(LexerIds::AUTO))
        {
            return nullptr;
        }

        auto type = std::make_unique<nodes::AutoType>();
        type->id = vysionc::AstIds::AUTO_TYPE;
        type->base = LexerIds::AUTO;
        Advance_Token();
        return type;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_IntegerLiteral()
    {
        if(!Check_Token(LexerIds::INTEGER_LITERAL))
        {
            return nullptr;
        }

        auto literal = std::make_unique<nodes::IntegerLiteral>();
        literal->id = vysionc::AstIds::INTEGER_LITERAL;
        literal->value = Current_Token().lex;
        Advance_Token();
        return literal;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_FloatLiteral()
    {
        if(!Check_Token(LexerIds::FLOAT_LITERAL))
        {
            return nullptr;
        }

        auto literal = std::make_unique<nodes::FloatLiteral>();
        literal->id = vysionc::AstIds::FLOAT_LITERAL;
        literal->value = Current_Token().lex;
        Advance_Token();
        return literal;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_CharacterLiteral()
    {
        if(!Check_Token(LexerIds::CHARACTER_LITERAL))
        {
            return nullptr;
        }

        auto literal = std::make_unique<nodes::CharacterLiteral>();
        literal->id = vysionc::AstIds::CHARACTER_LITERAL;
        literal->value = Current_Token().lex;
        Advance_Token();
        return literal;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_StringLiteral()
    {
        if(!Check_Token(LexerIds::STRING_LITERAL))
        {
            return nullptr;
        }

        auto literal = std::make_unique<nodes::StringLiteral>();
        literal->id = vysionc::AstIds::STRING_LITERAL;
        literal->value = Current_Token().lex;
        Advance_Token();
        return literal;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_BooleanLiteral()
    {
        if(!Check_Token(LexerIds::BOOLEAN_LITERAL) && !Check_Token(LexerIds::TRUE) && !Check_Token(LexerIds::FALSE))
        {
            return nullptr;
        }

        auto literal = std::make_unique<nodes::BooleanLiteral>();
        literal->id = vysionc::AstIds::BOOLEAN_LITERAL;
        literal->value = Current_Token().lex;
        Advance_Token();
        return literal;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_NullLiteral()
    {
        if(!Check_Token(LexerIds::NULL_LITERAL) && !Check_Token(LexerIds::NULLPTR_T))
        {
            return nullptr;
        }

        auto literal = std::make_unique<nodes::NullLiteral>();
        literal->id = vysionc::AstIds::NULL_LITERAL;
        literal->value = Current_Token().lex;
        Advance_Token();
        return literal;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_FormatLiteral()
    {
        if(!Check_Token(LexerIds::FORMAT_STRING))
        {
            return nullptr;
        }

        auto literal = std::make_unique<nodes::FormatLiteral>();
        literal->id = vysionc::AstIds::FORMAT_LITERAL;
        literal->value = Current_Token().lex;
        Advance_Token();
        return literal;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_Literal()
    {
        auto literal = Transform_IntegerLiteral();
        if(!literal)
        {
            literal = Transform_FloatLiteral();
        }
        if(!literal)
        {
            literal = Transform_CharacterLiteral();
        }
        if(!literal)
        {
            literal = Transform_StringLiteral();
        }
        if(!literal)
        {
            literal = Transform_BooleanLiteral();
        }
        if(!literal)
        {
            literal = Transform_NullLiteral();
        }
        if(!literal)
        {
            literal = Transform_FormatLiteral();
        }
        return literal;
    }
}
