/*
======================================
file /vysionc/preprocessor/pre.hpp


Description:
    Defines the main preprocessor entry point
    for the Vysion compiler.

    Acts as a central interface for preprocessing
    operations, currently integrating comment
    processing and allowing future preprocessing
    stages and components to be added.


======================================
*/

#ifndef PRE_H
#define PRE_H 

#include <preprocessor/comments.hpp>
namespace vysionc 
{
    struct preprocessor: public pre_comments
    {

        preprocessor();
        preprocessor(const std::string& content);
    };
}
#endif