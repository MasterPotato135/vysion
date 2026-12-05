
#include <utils/utils.h>

namespace vysionc
{
    int utils::FindSymbol(const std::string& content, int cursor, std::string_view symbol)
    {
        if (cursor < 0 || static_cast<std::size_t>(cursor) > content.size())
            return -1;

        std::size_t pos = content.find(symbol, cursor);

        if (pos == std::string::npos)
            return -1;

        return static_cast<int>(pos);
    }






    void utils::delChars(std::string& __Str, int cursor, int cursor_end)
    {
        if (cursor < 0 || cursor_end < cursor ||
            static_cast<std::size_t>(cursor_end) > __Str.size())
            return;

        __Str.erase(cursor, cursor_end - cursor);
    }

    int utils::firstInStr(const std::string& __str, const std::string& symbol)
    {
        std::size_t pos = __str.find(symbol);

        if (pos == std::string::npos)
            return -1;

        return static_cast<int>(pos);
    }




    int utils::CountbreakLines(const std::string& __content, int cursor_b, int cursor_end)
    {
        if (cursor_b < 0 || cursor_end < cursor_b ||
            static_cast<std::size_t>(cursor_end) > __content.size())
            return -1;

        int count = 0;

        for (int i = cursor_b; i < cursor_end; ++i)
        {
            if (__content[i] == '\n')
                ++count;
        }

        return count;
    }
    void utils::emitBreakLine(std::string& str, int cursor)
    {
        if (cursor < 0 || static_cast<std::size_t>(cursor) > str.size())
            return;

        str.insert(cursor, "\n");
    }
    int utils::GetLineEnd(const std::string& content, int cursor)
    {
        if (cursor < 0 || static_cast<std::size_t>(cursor) >= content.size())
            return -1;

        std::size_t pos = content.find_first_of("\r\n", cursor);

        if (pos == std::string::npos)
            return static_cast<int>(content.size());

        return static_cast<int>(pos);
    }





    template<typename... Args>
    int utils::find_firststrs(const std::string& source, int cursor, Args&&... strings)
    {
        if (cursor < 0 || static_cast<std::size_t>(cursor) > source.size())
            return -1;

        std::size_t first_pos = std::string::npos;

        auto find = [&](std::string_view str)
        {
            std::size_t pos = source.find(str, cursor);

            if (pos != std::string::npos && pos < first_pos)
                first_pos = pos;
        };

        (find(std::string_view(strings)), ...);

        return first_pos == std::string::npos
            ? -1
            : static_cast<int>(first_pos);
    }
}