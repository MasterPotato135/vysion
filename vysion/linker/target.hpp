#ifndef LINKER_TARGET_HPP
#define LINKER_TARGET_HPP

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

        struct Target
        {
            OperatingSystem os = OperatingSystem::Windows;
            Architecture arch = Architecture::X86_64;
        };
    }
}

#endif
