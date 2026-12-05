#include <preprocessor/comments.hpp>
#include <utils/utils.h>
#include <utils/errors.hpp>

//main decl
namespace vysionc 
{
    pre_comments::pre_comments() = default;
    pre_comments::pre_comments(const std::string& content): source_processor(content) {}

    pre_comments::~pre_comments()
    {
        __Content.clear();

    }

    void pre_comments::source(const std::string& content) 
    {
        __Content = content;
    }


    std::string pre_comments::remove_comments() const
{

    

    bool running = true;

    std::string NewContent = __Content;
    int cursor = 0;
    int line = 1;
    while(running )
    {
        bool InString = false;

        int pos_comment = utils::find_firststrs(NewContent, cursor, comment_symbol, blocks_comments_symbol_open, "\"");


        if(pos_comment == -1)
        {               
            break;
        }

        else if (utils::FindSymbol(NewContent, pos_comment, "\"") == pos_comment)
        {
            InString = !InString;
            cursor = pos_comment + 1;
        }

        else if (!InString && utils::FindSymbol(NewContent, pos_comment, blocks_comments_symbol_open) == pos_comment)
        {
            int close = utils::FindSymbol(NewContent, pos_comment + 2, blocks_comments_symbol_close);
            if(close == -1)
            {
                utils::error("\033[31m", "Block comment was not properly closed", line, 0 );
                return "";
            }

            int lines = utils::CountbreakLines(NewContent, pos_comment, close + 2);


            utils::delChars(NewContent, pos_comment, close + 2);

            for(int i = 0; i<lines; i++)
            {
                line ++;
                utils::emitBreakLine(NewContent, pos_comment);
            }

            cursor = pos_comment;
        }   
        else if (!InString && utils::FindSymbol(NewContent, pos_comment, comment_symbol) == pos_comment)
        {
            int end_line = utils::GetLineEnd(NewContent, pos_comment);

            if (end_line == -1)
                end_line = static_cast<int>(NewContent.size());

            utils::delChars(NewContent, pos_comment, end_line);
            cursor = pos_comment;
        }
        else
        {
            cursor = pos_comment + 1;
        }

    }
    return NewContent;
}
}