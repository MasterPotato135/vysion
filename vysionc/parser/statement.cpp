#include <parser/statement.hpp>

namespace vysionc
{
    bool ParserStatement::Is(const Tokens& T, int index, LexerIds id)
    {
        return index >= 0 && index < (int)T.size() && T[index].id == id;
    }

    bool ParserStatement::IsWord(const Tokens& T, int index, const std::string& word)
    {
        return index >= 0 && index < (int)T.size() && T[index].lex == word;
    }

    bool ParserStatement::ParseCondition(ParserDecls& parser, const Tokens& T, int cursor, int& endptr)
    {
        //( EXPR )
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::LEFT_PAREN))
        {
            return false;
        }

        int expr_end = -1;
        if(!parser.Expression(T, cursor + 1, expr_end))
        {
            return false;
        }
        if(!ParserStatement::Is(T, expr_end + 1, LexerIds::RIGHT_PAREN))
        {
            return false;
        }

        endptr = expr_end + 1;
        return true;
    }

    bool ParserStatement::ParseIfChain(ParserDecls& parser, const Tokens& T, int cursor, int& endptr)
    {
        //( EXPR ) BLOCK
        //elseif ( EXPR ) BLOCK
        //else BLOCK ;
        //^
        int end = -1;
        if(!ParserStatement::ParseCondition(parser, T, cursor, end))
        {
            return false;
        }
        if(!parser.Block(T, end + 1, end))
        {
            return false;
        }

        int pos = end + 1;
        while(ParserStatement::Is(T, pos, LexerIds::ELSEIF))
        {
            if(!ParserStatement::ParseCondition(parser, T, pos + 1, end))
            {
                return false;
            }
            if(!parser.Block(T, end + 1, end))
            {
                return false;
            }
            pos = end + 1;
        }

        bool has_else = false;
        if(ParserStatement::Is(T, pos, LexerIds::ELSE))
        {
            if(!parser.Block(T, pos + 1, end))
            {
                return false;
            }
            has_else = true;
        }

        endptr = end;
        if(has_else && ParserStatement::Is(T, end + 1, LexerIds::SEMICOLON))
        {
            endptr = end + 1;
        }
        return true;
    }

    bool ParserStatement::ParseExprStatement(ParserDecls& parser, const Tokens& T, int cursor, int& endptr)
    {
        //EXPR ;
        //^
        int expr_end = -1;
        if(!parser.Expression(T, cursor, expr_end))
        {
            return false;
        }
        if(!ParserStatement::Is(T, expr_end + 1, LexerIds::SEMICOLON))
        {
            bool yield_back = ParserStatement::Is(T, cursor, LexerIds::YIELD) &&
                              (ParserStatement::Is(T, cursor + 1, LexerIds::DOT) ||
                               ParserStatement::Is(T, cursor + 1, LexerIds::OP_MEMBER_ACCESS)) &&
                              ParserStatement::IsWord(T, cursor + 2, "back") &&
                              ParserStatement::Is(T, cursor + 3, LexerIds::LEFT_PAREN) &&
                              ParserStatement::Is(T, cursor + 4, LexerIds::RIGHT_PAREN) &&
                              ParserStatement::Is(T, expr_end + 1, LexerIds::RIGHT_BRACE);
            if(!yield_back)
            {
                return false;
            }
            endptr = expr_end;
            return true;
        }

        endptr = expr_end + 1;
        return true;
    }

    bool ParserStatement::ParseOptionalExprStatement(ParserDecls& parser, const Tokens& T, int cursor, int& endptr)
    {
        //[EXPR] ;
        //^
        if(ParserStatement::Is(T, cursor, LexerIds::SEMICOLON))
        {
            endptr = cursor;
            return true;
        }

        return ParserStatement::ParseExprStatement(parser, T, cursor, endptr);
    }

    bool ParserStatement::IsAccess(const Tokens& T, int index)
    {
        return ParserStatement::Is(T, index, LexerIds::PUBLIC) ||
               ParserStatement::Is(T, index, LexerIds::PRIVATE) ||
               ParserStatement::Is(T, index, LexerIds::PROTECTED);
    }

    bool ParserStatement::ParseTypedName(ParserDecls& parser, const Tokens& T, int cursor, int& endptr)
    {
        //TYPE NAME
        //^
        int type_end = -1;
        if(!parser.ValidTypeFront(T, cursor, type_end))
        {
            return false;
        }

        if(!ParserStatement::Is(T, type_end + 1, LexerIds::UNKNOWN))
        {
            return false;
        }

        endptr = type_end + 1;
        return true;
    }

    bool ParserStatement::ParseFunctionHead(ParserDecls& parser, const Tokens& T, int cursor, int& endptr)
    {
        //TYPE NAME | TYPE main
        //^
        int type_end = -1;
        if(!parser.ValidTypeFront(T, cursor, type_end))
        {
            return false;
        }

        if(!ParserStatement::Is(T, type_end + 1, LexerIds::UNKNOWN) &&
           !ParserStatement::Is(T, type_end + 1, LexerIds::MAIN))
        {
            return false;
        }

        endptr = type_end + 1;
        return true;
    }

    bool ParserStatement::ParseInitializer(ParserDecls& parser, const Tokens& T, int cursor, int& endptr)
    {
        //[= EXPR]
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::OP_ASSIGN))
        {
            endptr = cursor - 1;
            return true;
        }

        int expr_end = -1;
        if(!parser.Expression(T, cursor + 1, expr_end))
        {
            return false;
        }

        endptr = expr_end;
        return true;
    }

    bool ParserStatement::ParseBaseList(ParserDecls& parser, const Tokens& T, int cursor, int& endptr)
    {
        //[: BASE, ...]
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::COLON))
        {
            endptr = cursor - 1;
            return true;
        }

        return parser.InheritanceDecl(T, cursor, endptr);
    }

}

namespace vysionc
{
    bool ParserDecls::Statement(const Tokens& T, int cursor, int& endptr)
    {
        if(ParserStatement::Is(T, cursor, LexerIds::LEFT_BRACE))
        {
            return ParserDecls::Block(T, cursor, endptr);
        }
        if(ParserStatement::Is(T, cursor, LexerIds::IF))
        {
            return ParserDecls::IfStatement(T, cursor, endptr);
        }
        if(ParserStatement::Is(T, cursor, LexerIds::IF_CONST))
        {
            return ParserDecls::IfConstStatement(T, cursor, endptr);
        }
        if(ParserStatement::Is(T, cursor, LexerIds::FOR))
        {
            return ParserDecls::ForStatement(T, cursor, endptr);
        }
        if(ParserStatement::Is(T, cursor, LexerIds::WHILE))
        {
            return ParserDecls::WhileStatement(T, cursor, endptr);
        }
        if(ParserStatement::Is(T, cursor, LexerIds::MATCH))
        {
            return ParserDecls::MatchStatement(T, cursor, endptr);
        }
        if(ParserStatement::Is(T, cursor, LexerIds::RETURN))
        {
            return ParserDecls::ReturnStatement(T, cursor, endptr);
        }
        if(ParserStatement::Is(T, cursor, LexerIds::YIELD) &&
           !ParserStatement::Is(T, cursor + 1, LexerIds::DOT) &&
           !ParserStatement::Is(T, cursor + 1, LexerIds::OP_MEMBER_ACCESS))
        {
            if(ParserDecls::VarDecl(T, cursor, endptr))
            {
                return true;
            }
            return ParserDecls::YieldStatement(T, cursor, endptr);
        }
        if(ParserStatement::IsWord(T, cursor, "when"))
        {
            return ParserDecls::YieldWhenStatement(T, cursor, endptr);
        }
        if(ParserStatement::IsWord(T, cursor, "break"))
        {
            return ParserDecls::BreakStatement(T, cursor, endptr);
        }
        if(ParserStatement::IsWord(T, cursor, "continue"))
        {
            return ParserDecls::ContinueStatement(T, cursor, endptr);
        }
        if(ParserStatement::Is(T, cursor, LexerIds::SYNC))
        {
            return ParserDecls::SyncStatement(T, cursor, endptr);
        }
        if(ParserDecls::VarDecl(T, cursor, endptr))
        {
            return true;
        }

        return ParserStatement::ParseExprStatement(*this, T, cursor, endptr);
    }

    bool ParserDecls::Block(const Tokens& T, int cursor, int& endptr)
    {
        //{ STATEMENT ... }
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::LEFT_BRACE))
        {
            return false;
        }

        int pos = cursor + 1;
        while(pos < (int)T.size() && !ParserStatement::Is(T, pos, LexerIds::RIGHT_BRACE))
        {
            int statement_end = -1;
            if(!ParserDecls::Statement(T, pos, statement_end))
            {
                return false;
            }
            pos = statement_end + 1;
        }

        if(!ParserStatement::Is(T, pos, LexerIds::RIGHT_BRACE))
        {
            return false;
        }

        endptr = pos;
        return true;
    }

    bool ParserDecls::IfStatement(const Tokens& T, int cursor, int& endptr)
    {
        //if ( EXPR ) BLOCK [elseif ( EXPR ) BLOCK] [else BLOCK ;]
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::IF))
        {
            return false;
        }

        return ParserStatement::ParseIfChain(*this, T, cursor + 1, endptr);
    }

    bool ParserDecls::IfConstStatement(const Tokens& T, int cursor, int& endptr)
    {
        //if const ( EXPR ) BLOCK [elseif ( EXPR ) BLOCK] [else BLOCK ;]
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::IF_CONST))
        {
            return false;
        }

        return ParserStatement::ParseIfChain(*this, T, cursor + 1, endptr);
    }

    bool ParserDecls::ForStatement(const Tokens& T, int cursor, int& endptr)
    {
        //for ( TYPE NAME in EXPR ) BLOCK
        //for ( EXPR in EXPR ) BLOCK
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::FOR))
        {
            return false;
        }
        if(!ParserStatement::Is(T, cursor + 1, LexerIds::LEFT_PAREN))
        {
            return false;
        }

        int in_pos = -1;
        int type_end = -1;
        if(ParserDecls::ValidTypeFront(T, cursor + 2, type_end) &&
           ParserStatement::Is(T, type_end + 1, LexerIds::UNKNOWN) &&
           ParserStatement::Is(T, type_end + 2, LexerIds::IN))
        {
            in_pos = type_end + 2;
        }
        else
        {
            int item_end = -1;
            if(!ParserDecls::Expression(T, cursor + 2, item_end))
            {
                return false;
            }
            in_pos = item_end + 1;
        }

        if(!ParserStatement::Is(T, in_pos, LexerIds::IN))
        {
            return false;
        }

        int iter_end = -1;
        if(!ParserDecls::Expression(T, in_pos + 1, iter_end))
        {
            return false;
        }
        if(!ParserStatement::Is(T, iter_end + 1, LexerIds::RIGHT_PAREN))
        {
            return false;
        }

        return ParserDecls::Block(T, iter_end + 2, endptr);
    }

    bool ParserDecls::WhileStatement(const Tokens& T, int cursor, int& endptr)
    {
        //while ( EXPR ) BLOCK
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::WHILE))
        {
            return false;
        }

        int cond_end = -1;
        if(!ParserStatement::ParseCondition(*this, T, cursor + 1, cond_end))
        {
            return false;
        }

        return ParserDecls::Block(T, cond_end + 1, endptr);
    }

    bool ParserDecls::MatchStatement(const Tokens& T, int cursor, int& endptr)
    {
        //match ( EXPR ) { case EXPR => BLOCK; ... }
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::MATCH))
        {
            return false;
        }

        int cond_end = -1;
        if(!ParserStatement::ParseCondition(*this, T, cursor + 1, cond_end))
        {
            return false;
        }
        if(!ParserStatement::Is(T, cond_end + 1, LexerIds::LEFT_BRACE))
        {
            return false;
        }

        int pos = cond_end + 2;
        int case_count = 0;
        while(pos < (int)T.size() && !ParserStatement::Is(T, pos, LexerIds::RIGHT_BRACE))
        {
            int case_end = -1;
            if(!ParserDecls::MatchCase(T, pos, case_end))
            {
                return false;
            }
            pos = case_end + 1;
            case_count++;
        }

        if(case_count == 0)
        {
            return false;
        }
        if(!ParserStatement::Is(T, pos, LexerIds::RIGHT_BRACE))
        {
            return false;
        }

        endptr = pos;
        return true;
    }

    bool ParserDecls::MatchCase(const Tokens& T, int cursor, int& endptr)
    {
        //case EXPR => BLOCK [;]
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::CASE))
        {
            return false;
        }

        int expr_end = -1;
        if(!ParserDecls::Expression(T, cursor + 1, expr_end))
        {
            return false;
        }

        //=>
        if(!ParserStatement::Is(T, expr_end + 1, LexerIds::OP_ASSIGN) ||
           !ParserStatement::Is(T, expr_end + 2, LexerIds::OP_GREATER))
        {
            return false;
        }

        int block_end = -1;
        if(!ParserDecls::Block(T, expr_end + 3, block_end))
        {
            return false;
        }

        endptr = block_end;
        if(ParserStatement::Is(T, block_end + 1, LexerIds::SEMICOLON))
        {
            endptr = block_end + 1;
        }
        return true;
    }

    bool ParserDecls::ReturnStatement(const Tokens& T, int cursor, int& endptr)
    {
        //return [EXPR] ;
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::RETURN))
        {
            return false;
        }

        return ParserStatement::ParseOptionalExprStatement(*this, T, cursor + 1, endptr);
    }

    bool ParserDecls::YieldStatement(const Tokens& T, int cursor, int& endptr)
    {
        //yield [EXPR] ;
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::YIELD))
        {
            return false;
        }

        return ParserStatement::ParseOptionalExprStatement(*this, T, cursor + 1, endptr);
    }

    bool ParserDecls::BreakStatement(const Tokens& T, int cursor, int& endptr)
    {
        //break ;
        //^
        if(!ParserStatement::IsWord(T, cursor, "break") ||
           !ParserStatement::Is(T, cursor + 1, LexerIds::SEMICOLON))
        {
            return false;
        }

        endptr = cursor + 1;
        return true;
    }

    bool ParserDecls::YieldWhenStatement(const Tokens& T, int cursor, int& endptr)
    {
        if(!ParserStatement::IsWord(T, cursor, "when") ||
           !ParserStatement::Is(T, cursor + 1, LexerIds::YIELD) ||
           (!ParserStatement::Is(T, cursor + 2, LexerIds::DOT) &&
            !ParserStatement::Is(T, cursor + 2, LexerIds::OP_MEMBER_ACCESS)) ||
           !ParserStatement::IsWord(T, cursor + 3, "update") ||
           !ParserStatement::Is(T, cursor + 4, LexerIds::LEFT_PAREN) ||
           !ParserStatement::Is(T, cursor + 5, LexerIds::RIGHT_PAREN))
        {
            return false;
        }

        return ParserDecls::Block(T, cursor + 6, endptr);
    }

    bool ParserDecls::ContinueStatement(const Tokens& T, int cursor, int& endptr)
    {
        //continue ;
        //^
        if(!ParserStatement::IsWord(T, cursor, "continue") ||
           !ParserStatement::Is(T, cursor + 1, LexerIds::SEMICOLON))
        {
            return false;
        }

        endptr = cursor + 1;
        return true;
    }

    bool ParserDecls::SyncStatement(const Tokens& T, int cursor, int& endptr)
    {
        //sync VarDecl
        //sync EXPR ;
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::SYNC))
        {
            return false;
        }

        if(ParserDecls::VarDecl(T, cursor + 1, endptr))
        {
            return true;
        }

        return ParserStatement::ParseExprStatement(*this, T, cursor + 1, endptr);
    }

    bool ParserDecls::IfInlineDecl(const Tokens& T, int cursor, int& endptr)
    {
        //if inline ( EXPR ) MEMBER ... endinline
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::IF_INLINE))
        {
            return false;
        }

        int cond_end = -1;
        if(!ParserStatement::ParseCondition(*this, T, cursor + 1, cond_end))
        {
            return false;
        }

        int pos = cond_end + 1;
        int end_pos = -1;
        while(pos < (int)T.size() && !ParserDecls::EndInlineDecl(T, pos, end_pos))
        {
            int member_end = -1;
            if(!ParserDecls::ClassMember(T, pos, member_end))
            {
                return false;
            }
            pos = member_end + 1;
        }

        return ParserDecls::EndInlineDecl(T, pos, endptr);
    }

    bool ParserDecls::EndInlineDecl(const Tokens& T, int cursor, int& endptr)
    {
        //endinline
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::ENDINLINE))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }
}
