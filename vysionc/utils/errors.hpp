#ifndef ERRORS_H
#define ERRORS_H
#include <string>
namespace vysionc 
{
    namespace utils 
    {
        void error(const std::string& color, const std::string& _Err, int line, int column);
    }
}
#endif