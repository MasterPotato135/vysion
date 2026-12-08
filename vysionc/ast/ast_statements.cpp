/*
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
        BREAK_STATEMENT,
        CONTINUE_STATEMENT,
        SYNC_STATEMENT,
*/

#include <ast/ast_funcs.hpp>
#include <parser/parserTypes.hpp>

namespace vysionc
{
    nodes::ExprStatement::ExprStatement() {}
    nodes::ExprStatement::~ExprStatement() {}
    nodes::LetTupleStatement::LetTupleStatement() {}
    nodes::LetTupleStatement::~LetTupleStatement() {}
    nodes::YieldWhenStatement::YieldWhenStatement() {}
    nodes::YieldWhenStatement::~YieldWhenStatement() {}

    std::unique_ptr<nodes::node> Ast_func::Transform_Statement()
    {
        int start = __Cursor;
        if(Check_Token(LexerIds::LEFT_BRACE))
        {
            return Transform_Block();
        }
        if(Check_Token(LexerIds::IF))
        {
            return Transform_IfStatement();
        }
        if(Check_Token(LexerIds::IF_CONST))
        {
            return Transform_IfConstStatement();
        }
        if(Check_Token(LexerIds::FOR))
        {
            return Transform_ForStatement();
        }
        if(Check_Token(LexerIds::WHILE))
        {
            return Transform_WhileStatement();
        }
        if(Check_Token(LexerIds::MATCH))
        {
            return Transform_MatchStatement();
        }
        if(Check_Token(LexerIds::RETURN))
        {
            return Transform_ReturnStatement();
        }
        if(ParserStatement::IsWord(__tokens, __Cursor, "when"))
        {
            return Transform_YieldWhenStatement();
        }
        if(Check_Token(LexerIds::YIELD) &&
           !ParserStatement::Is(__tokens, __Cursor + 1, LexerIds::DOT) &&
           !ParserStatement::Is(__tokens, __Cursor + 1, LexerIds::OP_MEMBER_ACCESS))
        {
            auto variable = Node_Cast<nodes::VarDecl>(Transform_Vardecl());
            if(variable && variable->is_yield)
            {
                auto statement = std::make_unique<nodes::ExprStatement>();
                statement->id = vysionc::AstIds::STATEMENT;
                statement->value = std::move(variable);
                return statement;
            }
            __Cursor = start;
            return Transform_YieldStatement();
        }
        if(Check_Token(LexerIds::SYNC))
        {
            return Transform_SyncStatement();
        }
        if(ParserStatement::IsWord(__tokens, __Cursor, "break"))
        {
            return Transform_BreakStatement();
        }
        if(ParserStatement::IsWord(__tokens, __Cursor, "continue"))
        {
            return Transform_ContinueStatement();
        }
        if(ParserStatement::IsWord(__tokens, __Cursor, "let"))
        {
            return Transform_LetTupleStatement();
        }

        auto statement = std::make_unique<nodes::ExprStatement>();
        statement->id = vysionc::AstIds::STATEMENT;
        statement->value = Transform_Vardecl();
        if(statement->value)
        {
            return statement;
        }

        __Cursor = start;
        statement->value = Transform_Expression();
        if(!statement->value)
        {
            __Cursor = start;
            return nullptr;
        }
        if(!Match_Token(LexerIds::SEMICOLON))
        {
            const bool yield_back = ParserStatement::Is(__tokens, start, LexerIds::YIELD) &&
                                    (ParserStatement::Is(__tokens, start + 1, LexerIds::DOT) ||
                                     ParserStatement::Is(__tokens, start + 1, LexerIds::OP_MEMBER_ACCESS)) &&
                                    ParserStatement::IsWord(__tokens, start + 2, "back") &&
                                    Check_Token(LexerIds::RIGHT_BRACE);
            if(!yield_back)
            {
                __Cursor = start;
                return nullptr;
            }
        }
        return statement;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_LetTupleStatement()
    {
        int start = __Cursor;
        if(!ParserStatement::IsWord(__tokens, __Cursor, "let"))
        {
            return nullptr;
        }
        Advance_Token();
        if(!Match_Token(LexerIds::LEFT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }

        auto statement = std::make_unique<nodes::LetTupleStatement>();
        statement->id = vysionc::AstIds::LET_TUPLE_STATEMENT;
        while(true)
        {
            if(!Check_Token(LexerIds::UNKNOWN))
            {
                __Cursor = start;
                return nullptr;
            }
            statement->names.push_back(Current_Token().lex);
            Advance_Token();
            if(!Match_Token(LexerIds::COMMA))
            {
                break;
            }
        }

        if(statement->names.empty() || !Match_Token(LexerIds::RIGHT_PAREN) ||
           !Match_Token(LexerIds::OP_ASSIGN))
        {
            __Cursor = start;
            return nullptr;
        }
        statement->value = Node_Cast<nodes::Expr>(Transform_Expression());
        if(!statement->value || !Match_Token(LexerIds::SEMICOLON))
        {
            __Cursor = start;
            return nullptr;
        }
        return statement;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_Block()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::LEFT_BRACE))
        {
            return nullptr;
        }

        auto block = std::make_unique<nodes::Block>();
        block->id = vysionc::AstIds::BLOCK;
        while(Has_Token() && !Check_Token(LexerIds::RIGHT_BRACE))
        {
            auto statement = Node_Cast<nodes::Statement>(Transform_Statement());
            if(!statement)
            {
                __Cursor = start;
                return nullptr;
            }
            block->statements.push_back(std::move(statement));
        }

        if(!Match_Token(LexerIds::RIGHT_BRACE))
        {
            __Cursor = start;
            return nullptr;
        }
        return block;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_IfStatement()
    {
        int start = __Cursor;
        if(!Check_Token(LexerIds::IF) && !Check_Token(LexerIds::IF_CONST))
        {
            return nullptr;
        }

        std::unique_ptr<nodes::IfStatement> stmt;
        if(Check_Token(LexerIds::IF_CONST))
        {
            stmt = std::make_unique<nodes::IfConstStatement>();
            stmt->id = vysionc::AstIds::IF_CONST_STATEMENT;
        }
        else
        {
            stmt = std::make_unique<nodes::IfStatement>();
            stmt->id = vysionc::AstIds::IF_STATEMENT;
        }
        Advance_Token();

        while(true)
        {
            if(!Match_Token(LexerIds::LEFT_PAREN))
            {
                __Cursor = start;
                return nullptr;
            }
            auto cond = Node_Cast<nodes::Expr>(Transform_Expression());
            if(!cond || !Match_Token(LexerIds::RIGHT_PAREN))
            {
                __Cursor = start;
                return nullptr;
            }
            auto body = Node_Cast<nodes::Block>(Transform_Block());
            if(!body)
            {
                __Cursor = start;
                return nullptr;
            }
            stmt->conds.push_back(std::move(cond));
            stmt->bodies.push_back(std::move(body));

            if(!Match_Token(LexerIds::ELSEIF))
            {
                break;
            }
        }

        if(Match_Token(LexerIds::ELSE))
        {
            stmt->else_body = Node_Cast<nodes::Block>(Transform_Block());
            if(!stmt->else_body)
            {
                __Cursor = start;
                return nullptr;
            }
        }
        return stmt;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_IfConstStatement()
    {
        if(!Check_Token(LexerIds::IF_CONST))
        {
            return nullptr;
        }
        return Transform_IfStatement();
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_ForStatement()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::FOR) || !Match_Token(LexerIds::LEFT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }

        auto stmt = std::make_unique<nodes::ForStatement>();
        stmt->id = vysionc::AstIds::FOR_STATEMENT;

        int inner = __Cursor;
        stmt->var_type = Node_Cast<nodes::Type>(Transform_Type());
        if(stmt->var_type && Check_Token(LexerIds::UNKNOWN))
        {
            stmt->var_name = Current_Token().lex;
            Advance_Token();
        }
        else
        {
            __Cursor = inner;
            stmt->var_type.reset();
        }

        if(!Match_Token(LexerIds::IN))
        {
            __Cursor = start;
            return nullptr;
        }

        stmt->iterable = Node_Cast<nodes::Expr>(Transform_Expression());
        if(!stmt->iterable || !Match_Token(LexerIds::RIGHT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }

        stmt->body = Node_Cast<nodes::Block>(Transform_Block());
        if(!stmt->body)
        {
            __Cursor = start;
            return nullptr;
        }
        return stmt;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_WhileStatement()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::WHILE) || !Match_Token(LexerIds::LEFT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }

        auto stmt = std::make_unique<nodes::WhileStatement>();
        stmt->id = vysionc::AstIds::WHILE_STATEMENT;
        stmt->cond = Node_Cast<nodes::Expr>(Transform_Expression());
        if(!stmt->cond || !Match_Token(LexerIds::RIGHT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }

        stmt->body = Node_Cast<nodes::Block>(Transform_Block());
        if(!stmt->body)
        {
            __Cursor = start;
            return nullptr;
        }
        return stmt;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_MatchStatement()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::MATCH))
        {
            return nullptr;
        }

        auto stmt = std::make_unique<nodes::MatchStatement>();
        stmt->id = vysionc::AstIds::MATCH_STATEMENT;
        stmt->subject = Node_Cast<nodes::Expr>(Transform_Expression());
        if(!stmt->subject || !Match_Token(LexerIds::LEFT_BRACE))
        {
            __Cursor = start;
            return nullptr;
        }

        while(Has_Token() && Check_Token(LexerIds::CASE))
        {
            auto match_case = Node_Cast<nodes::MatchCase>(Transform_MatchCase());
            if(!match_case)
            {
                __Cursor = start;
                return nullptr;
            }
            stmt->cases.push_back(std::move(match_case));

            // A case body may be followed by an optional ';' (e.g. "case v => {};").
            Match_Token(LexerIds::SEMICOLON);
        }

        if(!Match_Token(LexerIds::RIGHT_BRACE))
        {
            __Cursor = start;
            return nullptr;
        }
        return stmt;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_MatchCase()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::CASE))
        {
            return nullptr;
        }

        auto match_case = std::make_unique<nodes::MatchCase>();
        match_case->id = vysionc::AstIds::MATCH_CASE;
        match_case->value = Node_Cast<nodes::Expr>(Transform_Expression());
        if(!match_case->value || (!Match_Token(LexerIds::OP_FAT_ARROW) && !Match_Token(LexerIds::COLON)))
        {
            __Cursor = start;
            return nullptr;
        }

        match_case->body = Node_Cast<nodes::Block>(Transform_Block());
        if(!match_case->body)
        {
            __Cursor = start;
            return nullptr;
        }
        return match_case;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_ReturnStatement()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::RETURN))
        {
            return nullptr;
        }

        auto stmt = std::make_unique<nodes::ReturnStatement>();
        stmt->id = vysionc::AstIds::RETURN_STATEMENT;
        if(!Check_Token(LexerIds::SEMICOLON))
        {
            stmt->value = Node_Cast<nodes::Expr>(Transform_Expression());
            if(!stmt->value)
            {
                __Cursor = start;
                return nullptr;
            }
        }

        if(!Match_Token(LexerIds::SEMICOLON))
        {
            __Cursor = start;
            return nullptr;
        }
        return stmt;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_YieldStatement()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::YIELD))
        {
            return nullptr;
        }

        auto stmt = std::make_unique<nodes::YieldStatement>();
        stmt->id = vysionc::AstIds::YIELD_STATEMENT;
        stmt->value = Node_Cast<nodes::Expr>(Transform_Expression());
        if(!stmt->value || !Match_Token(LexerIds::SEMICOLON))
        {
            __Cursor = start;
            return nullptr;
        }
        return stmt;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_YieldWhenStatement()
    {
        int start = __Cursor;
        if(!ParserStatement::IsWord(__tokens, __Cursor, "when"))
        {
            return nullptr;
        }
        Advance_Token();
        if(!Match_Token(LexerIds::YIELD) ||
           (!Match_Token(LexerIds::DOT) && !Match_Token(LexerIds::OP_MEMBER_ACCESS)) ||
           !ParserStatement::IsWord(__tokens, __Cursor, "update"))
        {
            __Cursor = start;
            return nullptr;
        }
        Advance_Token();
        if(!Match_Token(LexerIds::LEFT_PAREN) || !Match_Token(LexerIds::RIGHT_PAREN))
        {
            __Cursor = start;
            return nullptr;
        }

        auto statement = std::make_unique<nodes::YieldWhenStatement>();
        statement->id = vysionc::AstIds::YIELD_WHEN_STATEMENT;
        statement->body = Node_Cast<nodes::Block>(Transform_Block());
        if(!statement->body)
        {
            __Cursor = start;
            return nullptr;
        }
        return statement;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_BreakStatement()
    {
        if(!ParserStatement::IsWord(__tokens, __Cursor, "break") || !ParserStatement::Is(__tokens, __Cursor + 1, LexerIds::SEMICOLON))
        {
            return nullptr;
        }

        auto stmt = std::make_unique<nodes::BreakStatement>();
        stmt->id = vysionc::AstIds::BREAK_STATEMENT;
        __Cursor += 2;
        return stmt;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_ContinueStatement()
    {
        if(!ParserStatement::IsWord(__tokens, __Cursor, "continue") || !ParserStatement::Is(__tokens, __Cursor + 1, LexerIds::SEMICOLON))
        {
            return nullptr;
        }

        auto stmt = std::make_unique<nodes::ContinueStatement>();
        stmt->id = vysionc::AstIds::CONTINUE_STATEMENT;
        __Cursor += 2;
        return stmt;
    }

    std::unique_ptr<nodes::node> Ast_func::Transform_SyncStatement()
    {
        int start = __Cursor;
        if(!Match_Token(LexerIds::SYNC))
        {
            return nullptr;
        }

        auto stmt = std::make_unique<nodes::SyncStatement>();
        stmt->id = vysionc::AstIds::SYNC_STATEMENT;
        stmt->inner = Transform_Vardecl();
        if(!stmt->inner)
        {
            __Cursor = start;
            return nullptr;
        }
        return stmt;
    }

    nodes::Statement::Statement() {}
    nodes::Statement::~Statement() {}
    nodes::Block::Block() {}
    nodes::Block::~Block() {}
    nodes::IfStatement::IfStatement() {}
    nodes::IfStatement::~IfStatement() {}
    nodes::IfConstStatement::IfConstStatement() {}
    nodes::IfConstStatement::~IfConstStatement() {}
    nodes::ForStatement::ForStatement() {}
    nodes::ForStatement::~ForStatement() {}
    nodes::WhileStatement::WhileStatement() {}
    nodes::WhileStatement::~WhileStatement() {}
    nodes::MatchStatement::MatchStatement() {}
    nodes::MatchStatement::~MatchStatement() {}
    nodes::MatchCase::MatchCase() {}
    nodes::MatchCase::~MatchCase() {}
    nodes::ReturnStatement::ReturnStatement() {}
    nodes::ReturnStatement::~ReturnStatement() {}
    nodes::YieldStatement::YieldStatement() {}
    nodes::YieldStatement::~YieldStatement() {}
    nodes::BreakStatement::BreakStatement() {}
    nodes::BreakStatement::~BreakStatement() {}
    nodes::ContinueStatement::ContinueStatement() {}
    nodes::ContinueStatement::~ContinueStatement() {}
    nodes::SyncStatement::SyncStatement() {}
    nodes::SyncStatement::~SyncStatement() {}
}
