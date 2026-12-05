/*
        // Functions
        FUNCTION_BODY,
        FUNCTION_ARGS,
        OPTIONAL_ARGS,
        VARGS_DECL,
        VARGS_TYPED_DECL,
        FUNCTION_OVERLOAD,
        CONVERSION_DECL,

    */

#include <ast/ast_funcs.hpp>
#include <parser/parserTypes.hpp>

namespace vysionc
{
    std::unique_ptr<nodes::node> Ast_func::Transform_FunctionBody()
    {
        if(Match_Token(LexerIds::SEMICOLON))
        {
            auto body = std::make_unique<nodes::FunctionBody>();
            body->id = vysionc::AstIds::FUNCTION_BODY;
            return body;
        }

        if(!Check_Token(LexerIds::LEFT_BRACE))
        {
            return nullptr;
        }

        auto body = std::make_unique<nodes::FunctionBody>();
        body->id = vysionc::AstIds::FUNCTION_BODY;
        body->body = Node_Cast<nodes::Block>(Transform_Block());
        if(!body->body)
        {
            return nullptr;
        }
        return body;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_FunctionArgs()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::LEFT_PAREN))
        {
            return nullptr;
        }

        auto args = std::make_unique<nodes::FunctionArgs>();
        args->id = vysionc::AstIds::FUNCTION_ARGS;
        while(Has_Token() && !Check_Token(LexerIds::RIGHT_PAREN))
        {
            if(Check_Token(LexerIds::OP_ELLIPSIS))
            {
                auto typed = Node_Cast<nodes::VargsTypedDecl>(Transform_VargsTypedDecl());
                if(!typed)
                {
                    auto untyped = Node_Cast<nodes::VargsDecl>(Transform_VargsDecl());
                    if(!untyped)
                    {
                        __Cursor = start;
                        return nullptr;
                    }
                    auto param = std::make_unique<nodes::item>();
                    param->is_varg = true;
                    param->name = untyped->name;
                    args->params.push_back(std::move(param));
                }
                else
                {
                    auto param = std::make_unique<nodes::item>();
                    param->is_varg = true;
                    param->t = std::move(typed->type);
                    param->name = typed->name;
                    args->params.push_back(std::move(param));
                }
                break;
            }

            auto optional = Node_Cast<nodes::OptionalArgs>(Transform_OptionalArgs());
            if(optional)
            {
                for(auto& param : optional->params)
                {
                    args->params.push_back(std::move(param));
                }
            }
            else
            {
                auto param = Node_Cast<nodes::item>(Transform_Parameter());
                if(!param)
                {
                    __Cursor = start;
                    return nullptr;
                }
                args->params.push_back(std::move(param));
            }

            if(!Match_Token(LexerIds::COMMA))
            {
                break;
            }
        }

        if(!Match_Token(LexerIds::RIGHT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }
        return args;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_OptionalArgs()
    {
        int start = __Cursor;
        auto optional = std::make_unique<nodes::OptionalArgs>();
        optional->id = vysionc::AstIds::OPTIONAL_ARGS;

        auto read_item = [this]() -> std::unique_ptr<nodes::item>
        {
            int mark = __Cursor;
            auto param = std::make_unique<nodes::item>();
            if(Match_Token(LexerIds::MUT))
            {
                param->is_mut = true;
            }

            param->t = Node_Cast<nodes::Type>(Transform_Type());
            if(!param->t || !Check_Token(LexerIds::UNKNOWN))
            {
                __Cursor = mark;
                return nullptr;
            }
            param->name = Current_Token().lex;
            Advance_Token();

            if(!Match_Token(LexerIds::OP_ASSIGN))
            {
                __Cursor = mark;
                return nullptr;
            }

            param->default_value = Node_Cast<nodes::Expr>(Transform_Expression());
            if(!param->default_value)
            {
                __Cursor = mark;
                return nullptr;
            }
            return param;
        };

        bool first = true;
        while(true)
        {
            int mark = __Cursor;
            if(!first && !Match_Token(LexerIds::COMMA))
            {
                break;
            }

            auto param = read_item();
            if(!param)
            {
                __Cursor = mark;
                break;
            }
            optional->params.push_back(std::move(param));
            first = false;
        }

        if(optional->params.empty())
        {
            __Cursor = start;
            return nullptr;
        }
        return optional;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_VargsDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::OP_ELLIPSIS) || !Match_Token(LexerIds::AUTO) || !Check_Token(LexerIds::UNKNOWN))
        {
            __Cursor = start;
            return nullptr;
        }

        auto varg = std::make_unique<nodes::VargsDecl>();
        varg->id = vysionc::AstIds::VARGS_DECL;
        varg->name = Current_Token().lex;
        Advance_Token();
        return varg;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_VargsTypedDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::OP_ELLIPSIS))
        {
            return nullptr;
        }

        auto varg = std::make_unique<nodes::VargsTypedDecl>();
        varg->id = vysionc::AstIds::VARGS_TYPED_DECL;
        varg->type = Node_Cast<nodes::Type>(Transform_Type());
        if(!varg->type || !Check_Token(LexerIds::UNKNOWN))
        {
            __Cursor = start;
            return nullptr;
        }
        varg->name = Current_Token().lex;
        Advance_Token();
        return varg;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_FunctionOverload()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::OVERLOAD))
        {
            return nullptr;
        }

        auto op = Node_Cast<nodes::OperatorOverload>(Transform_OperatorOverload());
        auto args = Node_Cast<nodes::FunctionArgs>(Transform_FunctionArgs());
        auto body = Node_Cast<nodes::FunctionBody>(Transform_FunctionBody());
        if(!op || !args || !body || !body->body)
        {
            __Cursor = start;
            return nullptr;
        }

        auto overload = std::make_unique<nodes::FunctionOverload>();
        overload->id = vysionc::AstIds::FUNCTION_OVERLOAD;
        overload->op = op->op;
        overload->params = std::move(args->params);
        overload->body = std::move(body->body);
        return overload;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_ConversionDecl()
    {
        int start = __Cursor;
        auto conversion = std::make_unique<nodes::ConversionDecl>();
        conversion->id = vysionc::AstIds::CONVERSION_DECL;
        if(Match_Token(LexerIds::STATIC))
        {
            conversion->is_static = true;
        }

        conversion->target = Node_Cast<nodes::Type>(Transform_Type());
        if(!conversion->target)
        {
            __Cursor = start;
            return nullptr;
        }

        auto args = Node_Cast<nodes::FunctionArgs>(Transform_FunctionArgs());
        if(!args)
        {
            __Cursor = start;
            return nullptr;
        }
        conversion->params = std::move(args->params);

        auto body = Node_Cast<nodes::FunctionBody>(Transform_FunctionBody());
        if(!body || !body->body)
        {
            __Cursor = start;
            return nullptr;
        }
        conversion->body = std::move(body->body);
        return conversion;
    }

    nodes::FunctionBody::FunctionBody() {}
    nodes::FunctionBody::~FunctionBody() {}
    nodes::FunctionArgs::FunctionArgs() {}
    nodes::FunctionArgs::~FunctionArgs() {}
    nodes::OptionalArgs::OptionalArgs() {}
    nodes::OptionalArgs::~OptionalArgs() {}
    nodes::VargsDecl::VargsDecl() {}
    nodes::VargsDecl::~VargsDecl() {}
    nodes::VargsTypedDecl::VargsTypedDecl() {}
    nodes::VargsTypedDecl::~VargsTypedDecl() {}
    nodes::FunctionOverload::FunctionOverload() {}
    nodes::FunctionOverload::~FunctionOverload() {}
    nodes::ConversionDecl::ConversionDecl() {}
    nodes::ConversionDecl::~ConversionDecl() {}
}
