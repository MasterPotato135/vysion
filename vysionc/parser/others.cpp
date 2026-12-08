#include <parser/special.hpp>

namespace vysionc
{
    bool ParserDecls::ValidTypeFront(const Tokens& T, int cursor, int& end)
    {
        return ParserDecls::Type(T, cursor, end);
    }

    bool ParserDecls::ValidTypeBack(const Tokens& T, int cursor, int& b)
    {
        //TYPE (ending at cursor)
        //          ^
        const int window = 64;
        for(int start = cursor; start >= 0 && start >= cursor - window; start--)
        {
            int type_end = -1;
            if(ParserDecls::Type(T, start, type_end) && type_end == cursor)
            {
                b = start;
                return true;
            }
        }

        return false;
    }

    void ParserDecls::GetNamespaceFront(const Tokens& T, int cursor, int& b, bool& sucess)
    {
        //Name [. Name ...]
        //^
        sucess = false;
        if(!ParserExpressions::IsName(T, cursor))
        {
            return;
        }

        int pos = cursor;
        while(ParserExpressions::IsMemberAccess(T, pos + 1) && ParserExpressions::IsMemberName(T, pos + 2))
        {
            pos += 2;
        }

        b = pos;
        sucess = true;
    }

    void ParserDecls::GetNamespaceBack(const Tokens& T, int cursor, int& end, bool& sucess)
    {
        //Name [. Name ...]
        //                ^
        sucess = false;
        if(!ParserStatement::Is(T, cursor, LexerIds::UNKNOWN))
        {
            return;
        }

        int start = cursor;
        while(ParserExpressions::IsMemberAccess(T, start - 1) && ParserStatement::Is(T, start - 2, LexerIds::UNKNOWN))
        {
            start -= 2;
        }

        end = start;
        sucess = true;
    }

    bool ParserDecls::StructDecl(const Tokens& T, int cursor, int& endptr)
    {
        //[ACCESS] struct Name [: Base] { BODY }
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::STRUCT))
        {
            return false;
        }

        return ParserDecls::ClassDecl(T, cursor, endptr);
    }

    bool ParserDecls::ImportDecl(const Tokens& T, int cursor, int& endptr)
    {
        //import name.name.name;
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::IMPORT) || !ParserStatement::Is(T, cursor + 1, LexerIds::UNKNOWN))
        {
            return false;
        }

        int pos = cursor + 2;
        while(ParserExpressions::IsMemberAccess(T, pos) && ParserStatement::Is(T, pos + 1, LexerIds::UNKNOWN))
        {
            pos += 2;
        }

        if(!ParserStatement::Is(T, pos, LexerIds::SEMICOLON))
        {
            return false;
        }

        endptr = pos;
        return true;
    }

    bool ParserDecls::RequireDecl(const Tokens& T, int cursor, int& endptr)
    {
        //require(EXPR);
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::REQUIRE))
        {
            return false;
        }

        int cond_end = -1;
        if(!ParserStatement::ParseCondition(*this, T, cursor + 1, cond_end))
        {
            return false;
        }
        if(!ParserStatement::Is(T, cond_end + 1, LexerIds::SEMICOLON))
        {
            return false;
        }

        endptr = cond_end + 1;
        return true;
    }

    bool ParserDecls::Literal(const Tokens& T, int cursor, int& endptr)
    {
        //any literal
        //^
        if(!ParserExpressions::IsLiteral(T, cursor))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::IntegerLiteral(const Tokens& T, int cursor, int& endptr)
    {
        //42
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::INTEGER_LITERAL))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::FloatLiteral(const Tokens& T, int cursor, int& endptr)
    {
        //4.2
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::FLOAT_LITERAL))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::CharacterLiteral(const Tokens& T, int cursor, int& endptr)
    {
        //'a'
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::CHARACTER_LITERAL))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::StringLiteral(const Tokens& T, int cursor, int& endptr)
    {
        //"text"
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::STRING_LITERAL))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::BooleanLiteral(const Tokens& T, int cursor, int& endptr)
    {
        //true | false
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::BOOLEAN_LITERAL) &&
           !ParserStatement::Is(T, cursor, LexerIds::TRUE) &&
           !ParserStatement::Is(T, cursor, LexerIds::FALSE))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::NullLiteral(const Tokens& T, int cursor, int& endptr)
    {
        //Null | nullptr
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::NULL_LITERAL) &&
           !ParserStatement::Is(T, cursor, LexerIds::NULLPTR_T))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::FormatLiteral(const Tokens& T, int cursor, int& endptr)
    {
        //"%d"
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::FORMAT_STRING))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::AccessModifier(const Tokens& T, int cursor, int& endptr)
    {
        //public | private | protected
        //^
        if(!ParserStatement::IsAccess(T, cursor))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::TypeModifiers(const Tokens& T, int cursor, int& endptr)
    {
        //const | volatile | mut
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::CONST) &&
           !ParserStatement::Is(T, cursor, LexerIds::VOLATILE) &&
           !ParserStatement::Is(T, cursor, LexerIds::MUT))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::FunctionModifiers(const Tokens& T, int cursor, int& endptr)
    {
        //static | inline | virtual | override | final | async | sync | yield
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::STATIC) &&
           !ParserStatement::Is(T, cursor, LexerIds::INLINE) &&
           !ParserStatement::Is(T, cursor, LexerIds::VIRTUAL) &&
           !ParserStatement::Is(T, cursor, LexerIds::OVERRIDE) &&
           !ParserStatement::Is(T, cursor, LexerIds::FINAL) &&
           !ParserStatement::Is(T, cursor, LexerIds::ASYNC) &&
           !ParserStatement::Is(T, cursor, LexerIds::SYNC) &&
           !ParserStatement::Is(T, cursor, LexerIds::YIELD))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::VariableModifiers(const Tokens& T, int cursor, int& endptr)
    {
        //static | volatile | const
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::STATIC) &&
           !ParserStatement::Is(T, cursor, LexerIds::VOLATILE) &&
           !ParserStatement::Is(T, cursor, LexerIds::CONST))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }

    bool ParserDecls::ClassModifiers(const Tokens& T, int cursor, int& endptr)
    {
        //sealed | partial | unique
        //^
        if(!ParserStatement::Is(T, cursor, LexerIds::SEALED) &&
           !ParserStatement::Is(T, cursor, LexerIds::PARTIAL) &&
           !ParserStatement::Is(T, cursor, LexerIds::UNIQUE))
        {
            return false;
        }

        endptr = cursor;
        return true;
    }
}
