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
        template<typename... Args>
        int find_firststrs(const std::string& source,int cursor, Args&&... strings);

        void emitBreakLine(std::string& str, int cursor);
        int CountbreakLines(const std::string& __content, int cursor_b, int cursor_end);
    }
}

#endif