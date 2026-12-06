/*
======================================
file /vysionc/utils.hpp


Description:
    Provides general-purpose utility functions
    used throughout the Vysion compiler.

    Includes helper routines for searching,
    detecting, and handling symbols within
    source code strings.


======================================
*/

#ifndef UTILS_H
#define UTILS_H

#include <string>
#include <string_view>

namespace vysionc
{
    namespace utils
    {
        int FindSymbol(const std::string& content, int cursor, std::string_view symbol);
        int GetLineEnd(const std::string& content, int cursor);
        int firstInStr(const std::string& __str, const std::string& symbol);
        void delChars(std::string& __Str, int cursor, int cursor_end);

        void emitBreakLine(std::string& str, int cursor);
        int CountbreakLines(const std::string& __content, int cursor_b, int cursor_end);

        template<typename... Args>
        int find_firststrs(const std::string& source, int cursor, Args&&... strings)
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
}

#endif