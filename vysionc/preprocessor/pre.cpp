#include <preprocessor/pre.h>
//main decl
namespace vysionc 
{
    preprocessor::preprocessor() = default;

    preprocessor::preprocessor(const std::string& content)
        : source_processor(content)
    {}
}