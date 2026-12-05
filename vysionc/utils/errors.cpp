#include <utils/errors.hpp>
#include <iostream>

namespace vysionc
{
    void utils::error(const std::string& color, const std::string& _Err, int line, int column)
    {
        std::cerr
            << color
            << "[ERROR] "
            << "\033[0m"
            << _Err
            << "\n"
            << "\033[90m"
            << "at line " << line
            << ", column " << column
            << "\033[0m"
            << '\n';
    }
}