
#include <ast/ast_funcs.hpp>
#include <parser/parserTypes.hpp>
#include <parser/special.hpp>

namespace vysionc
{
    std::unique_ptr<nodes::node> Ast_func::Transform_CastExpr()
    {
        int start = __Cursor;
        if(!Check_Token(LexerIds::CAST) && !Check_Token(LexerIds::ROOT_CAST) && !Check_Token(LexerIds::LOSS_CAST) &&
           !Check_Token(LexerIds::REINTERPRET))
        {
            return nullptr;
        }

        auto cast = std::make_unique<nodes::CastExpr>();
        cast->id = vysionc::AstIds::CAST_EXPR;
        cast->kind = Current_Token().id;
        Advance_Token();

        // cast<TYPE>(EXPR): o tipo vem entre '<' e '>', como em tuple<...>.
        std::vector<std::unique_ptr<nodes::Type>> type_args;
        if(!Read_Type_Args(type_args) || type_args.size() != 1)
        {
            __Cursor = start;
            return nullptr;
        }
        cast->target = std::move(type_args.front());
        if(!cast->target || !Match_Token(LexerIds::LEFT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }

        cast->operand = Node_Cast<nodes::Expr>(Transform_Expression());
        if(!cast->operand || !Match_Token(LexerIds::RIGHT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }
        return cast;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_TypeidExpr()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::TYPEID) || !Match_Token(LexerIds::LEFT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }

        auto typeid_expr = std::make_unique<nodes::TypeidExpr>();
        typeid_expr->id = vysionc::AstIds::TYPEID_EXPR;

        int inner = __Cursor;
        typeid_expr->type = Node_Cast<nodes::Type>(Transform_Type());
        if(!typeid_expr->type || !Check_Token(LexerIds::RIGHT_PAREN))
        {
            __Cursor = inner;
            typeid_expr->type.reset();
            typeid_expr->expr = Node_Cast<nodes::Expr>(Transform_Expression());
            if(!typeid_expr->expr)
            {
                __Cursor = start;
                return nullptr;
            }
        }

        if(!Match_Token(LexerIds::RIGHT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }
        return typeid_expr;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_UnionidExpr()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::UNIONID) || !Match_Token(LexerIds::LEFT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }

        auto unionid = std::make_unique<nodes::UnionidExpr>();
        unionid->id = vysionc::AstIds::UNIONID_EXPR;
        unionid->operand = Node_Cast<nodes::Expr>(Transform_Expression());
        if(!unionid->operand || !Match_Token(LexerIds::RIGHT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }
        return unionid;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_SizeofExpr()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::SIZEOF) || !Match_Token(LexerIds::LEFT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }

        auto sizeof_expr = std::make_unique<nodes::SizeofExpr>();
        sizeof_expr->id = vysionc::AstIds::SIZEOF_EXPR;

        // Um nome simples (ex.: c) pode ser tipo ou variável: as duas leituras são guardadas
        // e o checker escolhe a que resolve.
        int inner = __Cursor;
        auto type = Node_Cast<nodes::Type>(Transform_Type());
        const bool type_ok = type && Check_Token(LexerIds::RIGHT_PAREN);
        const int after_type = __Cursor;

        __Cursor = inner;
        auto expr = Node_Cast<nodes::Expr>(Transform_Expression());
        const bool expr_ok = expr && Check_Token(LexerIds::RIGHT_PAREN);
        const int after_expr = __Cursor;

        if(!type_ok && !expr_ok)
        {
            __Cursor = start;
            return nullptr;
        }

        if(type_ok)
        {
            sizeof_expr->type = std::move(type);
        }
        if(expr_ok)
        {
            sizeof_expr->expr = std::move(expr);
        }
        __Cursor = type_ok ? after_type : after_expr;

        if(!Match_Token(LexerIds::RIGHT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }
        return sizeof_expr;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_PromiseExpr()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::PROMISE) || !Match_Token(LexerIds::OP_LESS))
        {
            __Cursor = start;
            return nullptr;
        }

        auto promise = std::make_unique<nodes::PromiseExpr>();
        promise->id = vysionc::AstIds::PROMISE_EXPR;
        promise->type = Node_Cast<nodes::Type>(Transform_Type());
        if(!promise->type || !Match_Token(LexerIds::OP_GREATER))
        {
            __Cursor = start;
            return nullptr;
        }
        return promise;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_AwaitExpr()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::AWAIT))
        {
            return nullptr;
        }

        auto await = std::make_unique<nodes::AwaitExpr>();
        await->id = vysionc::AstIds::AWAIT_EXPR;
        await->operand = Node_Cast<nodes::Expr>(Transform_UnaryExpr());
        if(!await->operand)
        {
            __Cursor = start;
            return nullptr;
        }
        return await;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_AsyncDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::ASYNC))
        {
            return nullptr;
        }

        auto async = std::make_unique<nodes::AsyncDecl>();
        async->id = vysionc::AstIds::ASYNC_DECL;
        async->func = Node_Cast<nodes::FuncDecl>(Transform_FuncDecl());
        if(!async->func)
        {
            __Cursor = start;
            return nullptr;
        }
        async->func->is_async = true;
        return async;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_AsyncVarDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::ASYNC))
        {
            return nullptr;
        }

        auto async = std::make_unique<nodes::AsyncVarDecl>();
        async->id = vysionc::AstIds::ASYNC_VAR_DECL;
        async->field = Node_Cast<nodes::FieldDecl>(Transform_FieldDecl());
        if(!async->field)
        {
            __Cursor = start;
            return nullptr;
        }
        return async;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_VolatileDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::VOLATILE))
        {
            return nullptr;
        }

        auto volatile_decl = std::make_unique<nodes::VolatileDecl>();
        volatile_decl->id = vysionc::AstIds::VOLATILE_DECL;
        volatile_decl->var = Node_Cast<nodes::VarDecl>(Transform_Vardecl());
        if(volatile_decl->var)
        {
            volatile_decl->var->is_volatile = true;
        }
        if(!volatile_decl->var)
        {
            __Cursor = start;
            return nullptr;
        }
        volatile_decl->var->is_volatile = true;
        return volatile_decl;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_UniqueDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::UNIQUE))
        {
            return nullptr;
        }

        auto unique = std::make_unique<nodes::UniqueDecl>();
        unique->id = vysionc::AstIds::UNIQUE_DECL;
        unique->typedef_decl = Node_Cast<nodes::TypedefDecl>(Transform_TypedefDecl());
        if(!unique->typedef_decl)
        {
            __Cursor = start;
            return nullptr;
        }
        unique->typedef_decl->is_unique = true;
        return unique;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_PartialDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::PARTIAL))
        {
            return nullptr;
        }

        auto partial = std::make_unique<nodes::PartialDecl>();
        partial->id = vysionc::AstIds::PARTIAL_DECL;
        partial->cls = Node_Cast<nodes::ClassDecl>(Transform_ClassDecl());
        if(!partial->cls)
        {
            __Cursor = start;
            return nullptr;
        }
        partial->cls->is_partial = true;
        return partial;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_SealedDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::SEALED))
        {
            return nullptr;
        }

        auto sealed = std::make_unique<nodes::SealedDecl>();
        sealed->id = vysionc::AstIds::SEALED_DECL;
        sealed->cls = Node_Cast<nodes::ClassDecl>(Transform_ClassDecl());
        if(!sealed->cls)
        {
            __Cursor = start;
            return nullptr;
        }
        sealed->cls->is_sealed = true;
        return sealed;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_VirtualDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::VIRTUAL))
        {
            return nullptr;
        }

        auto virtual_decl = std::make_unique<nodes::VirtualDecl>();
        virtual_decl->id = vysionc::AstIds::VIRTUAL_DECL;
        auto func = Node_Cast<nodes::FuncDecl>(Transform_FuncDecl());
        if(!func)
        {
            __Cursor = start;
            return nullptr;
        }
        func->is_virtual = true;
        virtual_decl->member = std::move(func);
        return virtual_decl;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_OverrideDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::OVERRIDE))
        {
            return nullptr;
        }

        auto override_decl = std::make_unique<nodes::OverrideDecl>();
        override_decl->id = vysionc::AstIds::OVERRIDE_DECL;
        auto func = Node_Cast<nodes::FuncDecl>(Transform_FuncDecl());
        if(!func)
        {
            __Cursor = start;
            return nullptr;
        }
        func->is_override = true;
        override_decl->member = std::move(func);
        return override_decl;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_FinalDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::FINAL))
        {
            return nullptr;
        }

        auto final_decl = std::make_unique<nodes::FinalDecl>();
        final_decl->id = vysionc::AstIds::FINAL_DECL;
        auto func = Node_Cast<nodes::FuncDecl>(Transform_FuncDecl());
        if(!func)
        {
            __Cursor = start;
            return nullptr;
        }
        func->is_final = true;
        final_decl->member = std::move(func);
        return final_decl;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_OperatorDecl()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::OVERLOAD))
        {
            return nullptr;
        }

        auto op = Node_Cast<nodes::OperatorOverload>(Transform_OperatorOverload());
        auto args = Node_Cast<nodes::FunctionArgs>(Transform_FunctionArgs());
        auto body = Node_Cast<nodes::FunctionBody>(Transform_FunctionBody());
        if(!op || !args || !body)
        {
            __Cursor = start;
            return nullptr;
        }

        auto decl = std::make_unique<nodes::OperatorDecl>();
        decl->id = vysionc::AstIds::OPERATOR_DECL;
        decl->op = op->op;
        decl->params = std::move(args->params);
        decl->body = std::move(body->body);
        return decl;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_OperatorOverload()
    {
        if(!ParserSpecial::IsOverloadableOp(__tokens, __Cursor))
        {
            return nullptr;
        }

        auto op = std::make_unique<nodes::OperatorOverload>();
        op->id = vysionc::AstIds::OPERATOR_OVERLOAD;
        op->op = Current_Token().id;
        Advance_Token();
        return op;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_AssignmentOperator()
    {
        if(!ParserExpressions::IsAssignOp(__tokens, __Cursor))
        {
            return nullptr;
        }

        auto op = std::make_unique<nodes::AssignmentOperator>();
        op->id = vysionc::AstIds::ASSIGNMENT_OPERATOR;
        op->op = Current_Token().id;
        Advance_Token();
        return op;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_BinaryOperator()
    {
        if(!ParserExpressions::IsBinaryOp(__tokens, __Cursor))
        {
            return nullptr;
        }

        auto op = std::make_unique<nodes::BinaryOperator>();
        op->id = vysionc::AstIds::BINARY_OPERATOR;
        op->op = Current_Token().id;
        Advance_Token();
        return op;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_UnaryOperator()
    {
        if(!ParserExpressions::IsUnaryOp(__tokens, __Cursor))
        {
            return nullptr;
        }

        auto op = std::make_unique<nodes::UnaryOperator>();
        op->id = vysionc::AstIds::UNARY_OPERATOR;
        op->op = Current_Token().id;
        Advance_Token();
        return op;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_Parameter()
    {
        int start = __Cursor;
        auto param = std::make_unique<nodes::Parameter>();
        param->id = vysionc::AstIds::PARAMETER;
        if(Match_Token(LexerIds::MUT))
        {
            param->is_mut = true;
        }

        param->t = Node_Cast<nodes::Type>(Transform_Type());
        if(!param->t || !Check_Token(LexerIds::UNKNOWN))
        {
            __Cursor = start;
            return nullptr;
        }
        param->name = Current_Token().lex;
        Advance_Token();
        return param;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_ParameterList()
    {
        auto list = std::make_unique<nodes::ParameterList>();
        list->id = vysionc::AstIds::PARAMETER_LIST;
        if(Check_Token(LexerIds::RIGHT_PAREN))
        {
            return list;
        }

        while(true)
        {
            auto param = Node_Cast<nodes::Parameter>(Transform_Parameter());
            if(!param)
            {
                return nullptr;
            }
            list->params.push_back(std::move(param));

            if(!Match_Token(LexerIds::COMMA))
            {
                break;
            }
        }
        return list;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_Argument()
    {
        auto arg = std::make_unique<nodes::Argument>();
        arg->id = vysionc::AstIds::ARGUMENT;
        arg->value = Node_Cast<nodes::Expr>(Transform_Expression());
        if(!arg->value)
        {
            return nullptr;
        }
        return arg;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_ArgumentList()
    {
        auto list = std::make_unique<nodes::ArgumentList>();
        list->id = vysionc::AstIds::ARGUMENT_LIST;
        if(Check_Token(LexerIds::RIGHT_PAREN))
        {
            return list;
        }

        while(true)
        {
            auto arg = Node_Cast<nodes::Argument>(Transform_Argument());
            if(!arg)
            {
                return nullptr;
            }
            list->args.push_back(std::move(arg));

            if(!Match_Token(LexerIds::COMMA))
            {
                break;
            }
        }
        return list;
    }

    nodes::AssignmentOperator::AssignmentOperator() {}
    nodes::AssignmentOperator::~AssignmentOperator() {}
    nodes::BinaryOperator::BinaryOperator() {}
    nodes::BinaryOperator::~BinaryOperator() {}
    nodes::UnaryOperator::UnaryOperator() {}
    nodes::UnaryOperator::~UnaryOperator() {}
    nodes::OperatorOverload::OperatorOverload() {}
    nodes::OperatorOverload::~OperatorOverload() {}
    nodes::OperatorDecl::OperatorDecl() {}
    nodes::OperatorDecl::~OperatorDecl() {}
    nodes::Argument::Argument() {}
    nodes::Argument::~Argument() {}
    nodes::ArgumentList::ArgumentList() {}
    nodes::ArgumentList::~ArgumentList() {}
    nodes::Parameter::Parameter() {}
    nodes::Parameter::~Parameter() {}
    nodes::ParameterList::ParameterList() {}
    nodes::ParameterList::~ParameterList() {}
    nodes::item::item() {}
    nodes::AsyncDecl::AsyncDecl() {}
    nodes::AsyncDecl::~AsyncDecl() {}
    nodes::AsyncVarDecl::AsyncVarDecl() {}
    nodes::AsyncVarDecl::~AsyncVarDecl() {}
    nodes::AwaitExpr::AwaitExpr() {}
    nodes::AwaitExpr::~AwaitExpr() {}
    nodes::CastExpr::CastExpr() {}
    nodes::CastExpr::~CastExpr() {}
    nodes::PromiseExpr::PromiseExpr() {}
    nodes::PromiseExpr::~PromiseExpr() {}
    nodes::SizeofExpr::SizeofExpr() {}
    nodes::SizeofExpr::~SizeofExpr() {}
    nodes::TypeidExpr::TypeidExpr() {}
    nodes::TypeidExpr::~TypeidExpr() {}
    nodes::UnionidExpr::UnionidExpr() {}
    nodes::UnionidExpr::~UnionidExpr() {}
    nodes::UniqueDecl::UniqueDecl() {}
    nodes::UniqueDecl::~UniqueDecl() {}
    nodes::PartialDecl::PartialDecl() {}
    nodes::PartialDecl::~PartialDecl() {}
    nodes::SealedDecl::SealedDecl() {}
    nodes::SealedDecl::~SealedDecl() {}
    nodes::VirtualDecl::VirtualDecl() {}
    nodes::VirtualDecl::~VirtualDecl() {}
    nodes::OverrideDecl::OverrideDecl() {}
    nodes::OverrideDecl::~OverrideDecl() {}
    nodes::FinalDecl::FinalDecl() {}
    nodes::FinalDecl::~FinalDecl() {}
    nodes::VolatileDecl::VolatileDecl() {}
    nodes::VolatileDecl::~VolatileDecl() {}
    nodes::item::~item() {}
}
