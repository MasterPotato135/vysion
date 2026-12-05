/*
======================================
file /vysionc/preprocessor/source.hpp


Description:
    Provides the shared source code storage
    used by preprocessing components.

    Stores the original source content and
    exposes methods for updating it.


======================================
*/

#ifndef SOURCE_HPP
#define SOURCE_HPP

#include <string>

namespace vysionc
{
    class source_processor
    {
    protected:
        std::string __Content;

    public:
        source_processor() = default;
        source_processor(const std::string& content);

        void source(const std::string& content);

        virtual ~source_processor() = default;
    };
}

#endif