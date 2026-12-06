#ifndef PE_HPP
#define PE_HPP 

#include <enconder/enconder.hpp>
namespace vysion 
{   
    struct linker_generate
    {
    protected:
        
    public:

        linker_generate();

        void generate_bin(std::vector<std::ifstream> Objects_File);
        
        void generate_dot_o_files(const vysion::NativeModule& mdl);  





    };
}
#endif 