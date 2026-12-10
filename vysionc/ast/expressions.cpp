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
    nodes::RequireExpr::RequireExpr() {}
    nodes::RequireExpr::~RequireExpr() {}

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
        else if(Check_Token(LexerIds::PROMISE))
        {
            type->base = LexerIds::PROMISE;
            Advance_Token();
            if(!Check_Token(LexerIds::OP_LESS) || !Read_Type_Args(type->args) || type->args.size() != 1)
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
            if(Check_Token(LexerIds::LEFT_PAREN))
            {
                Advance_Token();
                while(!Check_Token(LexerIds::RIGHT_PAREN))
                {
                    auto value = Transform_Expression();
                    if(!value) return nullptr;
                    type->value_args.push_back(Node_Cast<nodes::Expr>(std::move(value)));
                    if(!Match_Token(LexerIds::COMMA)) break;
                }
                if(!Match_Token(LexerIds::RIGHT_PAREN)) return nullptr;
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

        if(!type->value_args.empty()) end = __Cursor - 1;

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

    std::unique_ptr<nodes::node> Ast_func::Transform_Expression()
    {
        return Transform_AssignmentExpr();
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_ValueExpr()
    {
        if(!Check_Token(LexerIds::UNKNOWN) && !Check_Token(LexerIds::YIELD))
        {
            return nullptr;
        }

        if(Check_Token(LexerIds::YIELD))
        {
            auto value = std::make_unique<nodes::ValueExpr>();
            value->id = vysionc::AstIds::VALUE_EXPR;
            value->value = Current_Token().lex;
            Advance_Token();
            return value;
        }

        auto access = Read_Namespace_Access();
        if(!access)
        {
            return nullptr;
        }

        auto value = std::make_unique<nodes::ValueExpr>();
        value->id = vysionc::AstIds::VALUE_EXPR;
        for(size_t i = 0; i < access->Names.size(); i++)
        {
            if(i > 0)
            {
                value->value += "::";
            }
            value->value += access->Names[i];
        }
        return value;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_AssignmentExpr()
    {
        int start = __Cursor;
        auto target = Transform_BinaryExpr();
        if(!target)
        {
            __Cursor = start;
            return nullptr;
        }

        if(!ParserExpressions::IsAssignOp(__tokens, __Cursor))
        {
            return target;
        }

        auto assign = std::make_unique<nodes::AssignmentExpr>();
        assign->id = vysionc::AstIds::ASSIGNMENT_EXPR;
        assign->op = Current_Token().id;
        Advance_Token();
        assign->target = Node_Cast<nodes::Expr>(std::move(target));

        auto value = Transform_AssignmentExpr();
        if(!value)
        {
            return nullptr;
        }
        assign->value = Node_Cast<nodes::Expr>(std::move(value));
        return assign;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_BinaryExpr()
    {
        auto first = Transform_UnaryExpr();
        if(!first)
        {
            return nullptr;
        }

        if(!ParserExpressions::IsBinaryOp(__tokens, __Cursor))
        {
            return first;
        }

        auto binary = std::make_unique<nodes::Binary>();
        binary->id = vysionc::AstIds::BINARY_EXPR;
        binary->operands.push_back(Node_Cast<nodes::Expr>(std::move(first)));

        while(ParserExpressions::IsBinaryOp(__tokens, __Cursor))
        {
            binary->ops.push_back(Current_Token().id);
            Advance_Token();

            auto operand = Transform_UnaryExpr();
            if(!operand)
            {
                return nullptr;
            }
            binary->operands.push_back(Node_Cast<nodes::Expr>(std::move(operand)));
        }
        return binary;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_UnaryExpr()
    {
        if(!ParserExpressions::IsUnaryOp(__tokens, __Cursor))
        {
            return Transform_PostfixExpr();
        }

        auto unary = std::make_unique<nodes::UnaryExpr>();
        unary->id = vysionc::AstIds::UNARY_EXPR;
        unary->op = Current_Token().id;
        Advance_Token();

        auto operand = Transform_UnaryExpr();
        if(!operand)
        {
            return nullptr;
        }
        unary->operand = Node_Cast<nodes::Expr>(std::move(operand));
        return unary;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_PostfixExpr()
    {
        auto primary = Transform_PrimaryExpr();
        if(!primary)
        {
            return nullptr;
        }

        // name.pull<T>() is only valid right after a plain identifier.
        if(ParserExpressions::IsMemberAccess(__tokens, __Cursor) && ParserStatement::Is(__tokens, __Cursor + 1, LexerIds::PULL))
        {
            return Transform_PullExpr(std::move(primary));
        }

        auto postfix = std::make_unique<nodes::PostfixExpr>();
        postfix->id = vysionc::AstIds::POSTFIX_EXPR;
        postfix->primary = Node_Cast<nodes::Expr>(std::move(primary));

        while(true)
        {
            std::unique_ptr<nodes::node> part;
            if(Check_Token(LexerIds::LEFT_PAREN))
            {
                part = Transform_CallExpr();
            }
            else if(Check_Token(LexerIds::LEFT_BRACKET))
            {
                part = Transform_IndexExpr();
            }
            else if(ParserExpressions::IsMemberAccess(__tokens, __Cursor))
            {
                part = Transform_MemberExpr();
            }
            else
            {
                break;
            }

            if(!part)
            {
                return nullptr;
            }
            postfix->parts.push_back(Node_Cast<nodes::Expr>(std::move(part)));
        }

        if(Check_Token(LexerIds::OP_INCREMENT) || Check_Token(LexerIds::OP_DECREMENT))
        {
            auto unary = std::make_unique<nodes::UnaryExpr>();
            unary->id = vysionc::AstIds::UNARY_EXPR;
            unary->op = Current_Token().id;
            Advance_Token();
            unary->operand = std::move(postfix);
            return unary;
        }

        if(postfix->parts.empty())
        {
            return std::move(postfix->primary);
        }
        return postfix;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_PrimaryExpr()
    {
        int start = __Cursor;
        auto primary = std::make_unique<nodes::PrimaryExpr>();
        primary->id = vysionc::AstIds::PRIMARY_EXPR;

        if(Check_Token(LexerIds::LEFT_PAREN))
        {
            primary->value = Transform_LambdaExpr();
            if(!primary->value)
            {
                __Cursor = start;
                primary->value = Transform_TupleExpr();
            }
            if(!primary->value)
            {
                __Cursor = start;
                Advance_Token();
                primary->value = Transform_Expression();
                if(!primary->value || !Match_Token(LexerIds::RIGHT_PAREN))
                {
                    __Cursor = start;
                    return nullptr;
                }
            }
            return primary;
        }

        primary->value = Transform_Literal();
        if(!primary->value)
        {
            primary->value = Transform_CastExpr();
        }
        if(!primary->value)
        {
            primary->value = Transform_TypeidExpr();
        }
        if(!primary->value)
        {
            primary->value = Transform_UnionidExpr();
        }
        if(!primary->value)
        {
            primary->value = Transform_SizeofExpr();
        }
        if(!primary->value)
        {
            primary->value = Transform_PromiseExpr();
        }
        if(!primary->value)
        {
            int require_start = __Cursor;
            if(Match_Token(LexerIds::REQUIRE))
            {
                auto required = std::make_unique<nodes::RequireExpr>();
                required->id = vysionc::AstIds::REQUIRE_EXPR;
                required->path = Node_Cast<nodes::Expr>(Transform_Expression());
                if(required->path)
                    primary->value = std::move(required);
                else
                    __Cursor = require_start;
            }
        }
        if(!primary->value)
        {
            primary->value = Transform_AwaitExpr();
        }
        if(!primary->value)
        {
            primary->value = Transform_NewExpr();
        }
        if(!primary->value && Check_Token(LexerIds::THIS))
        {
            auto self = std::make_unique<nodes::ValueExpr>();
            self->id = vysionc::AstIds::VALUE_EXPR;
            self->value = Current_Token().lex;
            Advance_Token();
            primary->value = std::move(self);
        }
        if(!primary->value)
        {
            primary->value = Transform_ValueExpr();
        }
        if(!primary->value)
        {
            __Cursor = start;
            return nullptr;
        }
        return primary;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_CallExpr()
    {
        if(!Match_Token(LexerIds::LEFT_PAREN))
        {
            return nullptr;
        }

        auto call = std::make_unique<nodes::CallExpr>();
        call->id = vysionc::AstIds::CALL_EXPR;
        while(Has_Token() && !Check_Token(LexerIds::RIGHT_PAREN))
        {
            auto arg = Transform_Expression();
            if(!arg)
            {
                return nullptr;
            }
            call->args.push_back(Node_Cast<nodes::Expr>(std::move(arg)));

            if(!Match_Token(LexerIds::COMMA))
            {
                break;
            }
        }

        if(!Match_Token(LexerIds::RIGHT_PAREN))
        {
            return nullptr;
        }
        return call;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_MemberExpr()
    {
        if(!ParserExpressions::IsMemberAccess(__tokens, __Cursor))
        {
            return nullptr;
        }

        Advance_Token();
        if(!Check_Token(LexerIds::UNKNOWN) && !Check_Token(LexerIds::BACK) &&
           !Check_Token(LexerIds::UPDATE))
        {
            return nullptr;
        }

        auto member = std::make_unique<nodes::MemberExpr>();
        member->id = vysionc::AstIds::MEMBER_EXPR;
        member->name = Current_Token().lex;
        Advance_Token();
        return member;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_IndexExpr()
    {
        if(!Match_Token(LexerIds::LEFT_BRACKET))
        {
            return nullptr;
        }

        auto index = std::make_unique<nodes::IndexExpr>();
        index->id = vysionc::AstIds::INDEX_EXPR;
        auto value = Transform_Expression();
        if(!value || !Match_Token(LexerIds::RIGHT_BRACKET))
        {
            return nullptr;
        }
        index->index = Node_Cast<nodes::Expr>(std::move(value));
        return index;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_NewExpr()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::NEW))
        {
            return nullptr;
        }

        auto expr = std::make_unique<nodes::NewExpr>();
        expr->id = vysionc::AstIds::NEW_EXPR;
        expr->type = Node_Cast<nodes::Type>(Transform_Type());
        if(!expr->type)
        {
            __Cursor = start;
            return nullptr;
        }

        // Grammar: new [const] TYPE [ [auto] | [EXPR] ] ( [EXPR, ...] )
        //          new [const] TYPE [ [auto] | [EXPR] ] LITERAL
        // The array part comes first, as in parser/expressions.cpp.
        if(Match_Token(LexerIds::LEFT_BRACKET))
        {
            expr->is_array = true;
            if(Match_Token(LexerIds::AUTO))
            {
                expr->is_auto_size = true;
            }
            else
            {
                expr->size = Node_Cast<nodes::Expr>(Transform_Expression());
                if(!expr->size)
                {
                    return nullptr;
                }
            }

            if(!Match_Token(LexerIds::RIGHT_BRACKET))
            {
                return nullptr;
            }

            // Literal initializer: new char[auto]"Hello World"
            auto literal = Transform_Literal();
            if(literal)
            {
                expr->init = Node_Cast<nodes::Expr>(std::move(literal));
                return expr;
            }
        }

        if(Match_Token(LexerIds::LEFT_PAREN))
        {
            while(Has_Token() && !Check_Token(LexerIds::RIGHT_PAREN))
            {
                auto arg = Transform_Expression();
                if(!arg)
                {
                    return nullptr;
                }
                expr->args.push_back(Node_Cast<nodes::Expr>(std::move(arg)));

                if(!Match_Token(LexerIds::COMMA))
                {
                    break;
                }
            }

            if(!Match_Token(LexerIds::RIGHT_PAREN))
            {
                return nullptr;
            }
        }
        return expr;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_TupleExpr()
    {
        if(!Match_Token(LexerIds::LEFT_PAREN))
        {
            return nullptr;
        }

        auto tuple = std::make_unique<nodes::TupleExpr>();
        tuple->id = vysionc::AstIds::TUPLE_EXPR;
        while(true)
        {
            auto item = Transform_Expression();
            if(!item)
            {
                return nullptr;
            }
            tuple->items.push_back(Node_Cast<nodes::Expr>(std::move(item)));

            if(!Match_Token(LexerIds::COMMA))
            {
                break;
            }
        }

        if(tuple->items.size() < 2 || !Match_Token(LexerIds::RIGHT_PAREN))
        {
            return nullptr;
        }
        return tuple;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_TupleDecl()
    {
        if(!Match_Token(LexerIds::LEFT_PAREN))
        {
            return nullptr;
        }

        auto decl = std::make_unique<nodes::tuple>();
        decl->id = vysionc::AstIds::TUPLE_DECL;
        auto params = Transform_ParameterList();
        if(!params || !Match_Token(LexerIds::RIGHT_PAREN))
        {
            return nullptr;
        }

        auto list = Node_Cast<nodes::ParameterList>(std::move(params));
        for(auto& param : list->params)
        {
            decl->t.push_back(std::move(param));
        }
        return decl;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_LambdaExpr()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::LEFT_PAREN))
        {
            return nullptr;
        }

        auto params = Transform_ParameterList();
        if(!params || !Match_Token(LexerIds::RIGHT_PAREN) || !Match_Token(LexerIds::OP_ARROW))
        {
            __Cursor = start;
            return nullptr;
        }

        auto lambda = std::make_unique<nodes::LambdaExpr>();
        lambda->id = vysionc::AstIds::LAMBDA_EXPR;
        auto list = Node_Cast<nodes::ParameterList>(std::move(params));
        for(auto& param : list->params)
        {
            lambda->params.push_back(std::move(param));
        }

        if(Check_Token(LexerIds::LEFT_BRACE))
        {
            lambda->body = Node_Cast<nodes::Block>(Transform_Block());
            if(!lambda->body)
            {
                return nullptr;
            }
        }
        else
        {
            lambda->expr = Node_Cast<nodes::Expr>(Transform_Expression());
            if(!lambda->expr)
            {
                return nullptr;
            }
        }
        return lambda;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_ArrayType()
    {
        int start = __Cursor;
        auto type = Node_Cast<nodes::Type>(Transform_Type());
        if(!type || type->arrays == 0)
        {
            __Cursor = start;
            return nullptr;
        }
        type->id = vysionc::AstIds::ARRAY_TYPE;
        return type;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_PointerType()
    {
        int start = __Cursor;
        auto type = Node_Cast<nodes::Type>(Transform_Type());
        if(!type || type->pointers == 0)
        {
            __Cursor = start;
            return nullptr;
        }
        type->id = vysionc::AstIds::POINTER_TYPE;
        return type;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_ReferenceType()
    {
        int start = __Cursor;
        auto type = Node_Cast<nodes::Type>(Transform_Type());
        if(!type || type->references == 0)
        {
            __Cursor = start;
            return nullptr;
        }
        type->id = vysionc::AstIds::REFERENCE_TYPE;
        return type;
    }

    nodes::AssignmentExpr::AssignmentExpr() {}
    nodes::AssignmentExpr::~AssignmentExpr() {}
    nodes::Binary::Binary() {}
    nodes::Binary::~Binary() {}
    nodes::CallExpr::CallExpr() {}
    nodes::CallExpr::~CallExpr() {}
    nodes::IndexExpr::IndexExpr() {}
    nodes::IndexExpr::~IndexExpr() {}
    nodes::LambdaExpr::LambdaExpr() {}
    nodes::LambdaExpr::~LambdaExpr() {}
    nodes::MemberExpr::MemberExpr() {}
    nodes::MemberExpr::~MemberExpr() {}
    nodes::NewExpr::NewExpr() {}
    nodes::NewExpr::~NewExpr() {}
    nodes::PostfixExpr::PostfixExpr() {}
    nodes::PostfixExpr::~PostfixExpr() {}
    nodes::PrimaryExpr::PrimaryExpr() {}
    nodes::PrimaryExpr::~PrimaryExpr() {}
    nodes::TupleExpr::TupleExpr() {}
    nodes::TupleExpr::~TupleExpr() {}
    nodes::UnaryExpr::UnaryExpr() {}
    nodes::UnaryExpr::~UnaryExpr() {}
    nodes::tuple::tuple() {}
    nodes::tuple::~tuple() {}
}

namespace vysionc
{
    // name.pull<T>()
    std::unique_ptr<nodes::node> Ast_func::Transform_PullExpr(std::unique_ptr<nodes::node> primary)
    {
        int start = __Cursor;
        // The receiver must be a bare identifier: a PrimaryExpr holding a plain ValueExpr (not a literal).
        auto* holder = dynamic_cast<nodes::PrimaryExpr*>(primary.get());
        if(!holder || !holder->value || typeid(*holder->value) != typeid(nodes::ValueExpr))
        {
            return nullptr;
        }
        std::string target = static_cast<nodes::ValueExpr&>(*holder->value).value;

        if(!Match_Token(LexerIds::OP_MEMBER_ACCESS) && !Match_Token(LexerIds::DOT))
        {
            __Cursor = start;
            return nullptr;
        }
        if(!Match_Token(LexerIds::PULL))
        {
            __Cursor = start;
            return nullptr;
        }

        std::vector<std::unique_ptr<nodes::Type>> type_args;
        if(!Read_Type_Args(type_args) || type_args.size() != 1 || !type_args.front())
        {
            __Cursor = start;
            return nullptr;
        }
        if(!Match_Token(LexerIds::LEFT_PAREN) || !Match_Token(LexerIds::RIGHT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }

        auto pull = std::make_unique<nodes::PullExpr>();
        pull->id = vysionc::AstIds::PULL_EXPR;
        pull->target = target;
        pull->type = std::move(type_args.front());
        return pull;
    }

    nodes::PullExpr::PullExpr() {}
    nodes::PullExpr::~PullExpr() {}
}
