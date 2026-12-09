#ifndef LINKER_TARGET_HPP
#define LINKER_TARGET_HPP

#include <string>

namespace vysionc
{
    namespace linker
    {
        enum class OperatingSystem
        {
            Windows
        };

        enum class Architecture
        {
            X86_64
        };

        enum class OutputKind
        {
            Executable,
            DynamicLibrary
        };

        struct Target
        {
            OperatingSystem os = OperatingSystem::Windows;
            Architecture arch = Architecture::X86_64;
            OutputKind output = OutputKind::Executable;
            std::string output_name;
        };
    }
}

#endif
