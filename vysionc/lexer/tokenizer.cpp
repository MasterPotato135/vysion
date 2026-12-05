#include <lexer/tokenizer.hpp>


namespace vysionc
{
    tokenizer::tokenizer()
    {
        LexerTables();
    }
    
    Token_out tokenizer::token(const std::string& str, int line, int col)
    {
        Token_out out{};

        out.lex  = str;
        out.line = line;
        out.col  = col;
        out.id   = LexerIds::UNKNOWN;
        out.f    = Format::IDENTIFIER;

        for (const Token& item : LexerTables::Table)
        {
            if (item.lex == str)
            {
                out.id = item.id;
                out.f  = item.f;
                return out;
            }
        }

        return out;
    }
    
    std::vector<Token_out> tokenizer::__tokenizer(const std::string& Content)
{
        std::vector<Token_out> Buffer;

        size_t cursor = 0;
        int line = 1;
        int col = 0;

        std::string last = Content.substr(0, 0);

        while(cursor < Content.size())
        {
            long long index = 0;

            if(Content[cursor] == ' ')
            {
                col += 1;
                cursor += 1;
                continue;
            }

            if(Content[cursor] == '\t')
            {
                col += 4;
                cursor += 1;
                continue;
            }

            if(Content[cursor] == '\n')
            {
                line += 1;
                col = 0;
                cursor += 1;
                continue;
            }

            if(Content[cursor] == '\r')
            {
                cursor += 1;
                continue;
            }

            // String literal
            if(Content[cursor] == '"')
            {
                last.clear();
                last += Content[cursor++];

                while(cursor < Content.size())
                {
                    char c = Content[cursor++];

                    last += c;

                    if(c == '\\' && cursor < Content.size())
                    {
                        last += Content[cursor++];
                        continue;
                    }

                    if(c == '"')
                        break;

                    if(c == '\n')
                    {
                        line += 1;
                        col = 0;
                    }
                }

                Buffer.push_back(token(last, line, col));

                col += last.size();
                continue;
            }

            // Character literal
            if(Content[cursor] == '\'')
            {
                last.clear();
                last += Content[cursor++];

                while(cursor < Content.size())
                {
                    char c = Content[cursor++];

                    last += c;

                    if(c == '\\' && cursor < Content.size())
                    {
                        last += Content[cursor++];
                        continue;
                    }

                    if(c == '\'')
                        break;
                }

                Buffer.push_back(token(last, line, col));

                col += last.size();
                continue;
            }

            last.clear();

            while(cursor + index < Content.size())
            {
                std::string next = last + Content[cursor + index];

                bool Starts = ItemStarts(next);

                if(Starts)
                {
                    last += Content[cursor + index];
                    index += 1;
                }

                else
                {
                    break;
                }
            }

            if(!last.empty())
            {
                Buffer.push_back(token(last, line, col));

                cursor += last.size();
                col += last.size();
            }
            else
            {
                last = Content.substr(cursor, 1);

                Buffer.push_back(token(last, line, col));

                cursor += 1;
                col += 1;
            }
        }

        return Buffer;
    }
    std::vector<Token_out> tokenizer::operator()(const std::string& Content)
    {   
        return __tokenizer(Content);
        
    }
}