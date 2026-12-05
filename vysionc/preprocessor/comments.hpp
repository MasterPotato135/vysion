
/*
======================================
file /vysionc/preprocessor/comments.hpp


Description:
    Handles the detection and removal of
    single-line and multi-line comments
    from Vysion source code.


======================================
*/


#ifndef COMMENTS_H
#define COMMENTS_H

#include <string_view>
#include <string>
#include <preprocessor/source.hpp>
namespace vysionc 
{
    struct pre_comments: public virtual source_processor
    {

    
    protected:
    

        static constexpr std::string_view comment_symbol = "//";

        static constexpr std::string_view blocks_comments_symbol_open = "/*";
        static constexpr std::string_view blocks_comments_symbol_close = "*/";


    public:


        void source(const std::string& content);
        pre_comments(const std::string& content);
        pre_comments();



        std::string remove_comments() const;

        virtual ~pre_comments();
    };
}

#endif
