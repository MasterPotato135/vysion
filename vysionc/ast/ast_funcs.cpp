#include <ast/ast.hpp>
#include <parser/parserTypes.hpp>

namespace vysionc
{
    nodes::node::node() {}
    nodes::node::~node() {}

    nodes::namespace_access::namespace_access() {}
    nodes::namespace_access::~namespace_access() {}

    nodes::Type::Type() {}
    nodes::Type::~Type() {}

    Ast::Ast(Tokens& t)
    {
        Register_Tokens(t);
    }

    Ast::Ast() {}

    nodes::Program::Program() {}
    nodes::Program::~Program() {}

    // Parses the whole token stream as top-level declarations, keeping all of them in source order.
    // Returns nullptr only if a declaration fails to parse; the caller gets no partial program.
    std::unique_ptr<nodes::node> Ast::program()
    {
        auto root = std::make_unique<nodes::Program>();

        while (Has_Token() && !Check_Token(LexerIds::END_OF_FILE))
        {
            std::unique_ptr<nodes::node> declaration = Transform_Node();
            if (!declaration)
                return nullptr;

            root->declarations.push_back(std::move(declaration));
        }

        return root;
    }

    void Ast_func::Register_Tokens(const Tokens& t)
    {
        __tokens = t;
        __Cursor = 0;
    }

    bool Ast_func::Has_Token() const
    {
        return __Cursor >= 0 && __Cursor < (int)__tokens.size() && __tokens[__Cursor].id != LexerIds::END_OF_FILE;
    }

    bool Ast_func::Check_Token(LexerIds id) const
    {
        return Has_Token() && __tokens[__Cursor].id == id;
    }

    bool Ast_func::Match_Token(LexerIds id)
    {
        if(!Check_Token(id))
        {
            return false;
        }

        __Cursor++;
        return true;
    }

    bool Ast_func::Advance_Token()
    {
        if(!Has_Token())
        {
            return false;
        }

        __Cursor++;
        return true;
    }

    Token Ast_func::Previous_Token() const
    {
        int index = __Cursor - 1;
        if(index < 0 || index >= (int)__tokens.size())
        {
            return Token{"", LexerIds::END_OF_FILE, Format::IDENTIFIER};
        }

        return __tokens[index];
    }

    Token Ast_func::Current_Token() const
    {
        return Peek_Token(0);
    }

    Token Ast_func::Peek_Token(int offset) const
    {
        int index = __Cursor + offset;
        if(index < 0 || index >= (int)__tokens.size())
        {
            return Token{"", LexerIds::END_OF_FILE, Format::IDENTIFIER};
        }

        return __tokens[index];
    }

    void Ast_func::Synchronize()
    {
        while(Has_Token())
        {
            if(Match_Token(LexerIds::SEMICOLON))
            {
                return;
            }
            if(Check_Token(LexerIds::RIGHT_BRACE))
            {
                return;
            }
            Advance_Token();
        }
    }

    void Ast_func::Reset_Cursor()
    {
        __Cursor = 0;
    }

    std::unique_ptr<nodes::namespace_access> Ast_func::Read_Namespace_Access()
    {
        int end = -1;
        bool sucess = false;
        __parser.GetNamespaceFront(__tokens, __Cursor, end, sucess);
        if(!sucess)
        {
            return nullptr;
        }

        auto access = std::make_unique<nodes::namespace_access>();
        access->id = vysionc::AstIds::NAMESPACE_ACCESS;
        for(int pos = __Cursor; pos <= end; pos++)
        {
            if(__tokens[pos].id == LexerIds::UNKNOWN || __tokens[pos].id == LexerIds::YIELD ||
               __tokens[pos].id == LexerIds::BACK || __tokens[pos].id == LexerIds::UPDATE)
            {
                access->Names.push_back(__tokens[pos].lex);
            }
        }

        __Cursor = end + 1;
        return access;
    }

    bool Ast_func::Read_Type_Args(std::vector<std::unique_ptr<nodes::Type>>& args)
    {
        if(!Match_Token(LexerIds::OP_LESS))
        {
            return false;
        }

        while(true)
        {
            if(ParserExpressions::IsLiteral(__tokens, __Cursor))
            {
                auto literal = std::make_unique<nodes::Type>();
                literal->id = vysionc::AstIds::LITERAL;
                literal->base = Current_Token().id;
                Advance_Token();
                args.push_back(std::move(literal));
            }
            else
            {
                auto arg = Transform_Type();
                if(!arg)
                {
                    return false;
                }
                args.push_back(std::unique_ptr<nodes::Type>(static_cast<nodes::Type*>(arg.release())));
            }

            if(!Match_Token(LexerIds::COMMA))
            {
                break;
            }
        }

        return Match_Token(LexerIds::OP_GREATER);
    }
}
