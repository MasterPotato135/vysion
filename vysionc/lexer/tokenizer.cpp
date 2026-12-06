#include <lexer/tokenizer.hpp>
#include <cctype>


namespace vysionc
{
    tokenizer::tokenizer()
    {
        LexerTables();
    }
    
    // Literal and identifier lexemes are not in the keyword/operator table, so classify them here.
    static void Classify_Literal(Token_out& out)
    {
        const std::string& s = out.lex;
        if (s.size() >= 2 && s.front() == '"' && s.back() == '"')
        {
            out.id = LexerIds::STRING_LITERAL;
            out.f = Format::LITERAL;
        }
        else if (s.size() >= 2 && s.front() == '\'' && s.back() == '\'')
        {
            out.id = LexerIds::CHARACTER_LITERAL;
            out.f = Format::LITERAL;
        }
        else if (!s.empty() && std::isdigit(static_cast<unsigned char>(s[0])))
        {
            bool is_float = s.find('.') != std::string::npos;
            out.id = is_float ? LexerIds::FLOAT_LITERAL : LexerIds::INTEGER_LITERAL;
            out.f = Format::LITERAL;
        }
    }

    Token_out tokenizer::Literal_Token(const std::string& str, int line, int col)
    {
        Token_out out = token(str, line, col);
        if (out.id == LexerIds::UNKNOWN)
        {
            Classify_Literal(out);
        }
        return out;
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

                Buffer.push_back(Literal_Token(last, line, col));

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

                Buffer.push_back(Literal_Token(last, line, col));

                col += last.size();
                continue;
            }

            // Identifier or number: a letter or '_' starts a word, a digit starts a number.
            if (std::isalpha(static_cast<unsigned char>(Content[cursor])) || Content[cursor] == '_' ||
                std::isdigit(static_cast<unsigned char>(Content[cursor])))
            {
                const bool is_number = std::isdigit(static_cast<unsigned char>(Content[cursor])) != 0;
                size_t end = cursor;
                while (end < Content.size())
                {
                    char c = Content[end];
                    bool part = std::isalnum(static_cast<unsigned char>(c)) || c == '_';
                    if (is_number && c == '.' && end + 1 < Content.size() &&
                        std::isdigit(static_cast<unsigned char>(Content[end + 1])))
                    {
                        part = true;
                    }
                    if (!part)
                        break;
                    ++end;
                }
                // Multi-word keywords ("if const", "if inline") are one token.
                if (Content.compare(cursor, end - cursor, "if") == 0)
                {
                    size_t peek = end;
                    while (peek < Content.size() && (Content[peek] == ' ' || Content[peek] == '\t'))
                        ++peek;
                    size_t next_end = peek;
                    while (next_end < Content.size() &&
                           (std::isalnum(static_cast<unsigned char>(Content[next_end])) || Content[next_end] == '_'))
                        ++next_end;
                    const std::string next = Content.substr(peek, next_end - peek);
                    if (next == "const" || next == "inline")
                        end = next_end;
                }

                std::string word = Content.substr(cursor, end - cursor);
                if (word.compare(0, 3, "if ") == 0)
                    word = "if " + word.substr(word.find_last_of(' ') + 1);

                Buffer.push_back(Literal_Token(word, line, col));
                col += static_cast<int>(end - cursor);
                cursor = end;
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

        Token_out end{};
        end.id = LexerIds::END_OF_FILE;
        end.f = Format::IDENTIFIER;
        end.line = line;
        end.col = col;
        Buffer.push_back(end);
        return Buffer;
    }
    std::vector<Token_out> tokenizer::operator()(const std::string& Content)
    {   
        return __tokenizer(Content);
        
    }
}