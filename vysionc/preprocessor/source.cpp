#include <preprocessor/source.hpp>

namespace vysionc
{
    source_processor::source_processor(const std::string& content)
        : __Content(content)
    {}

    void source_processor::source(const std::string& content)
    {
        __Content = content;
    }
}