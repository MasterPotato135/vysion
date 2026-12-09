#ifndef LINKER_WINDOWS_WIN_X64_HPP
#define LINKER_WINDOWS_WIN_X64_HPP

#include <bytegen/diagnostics.hpp>
#include <cstdint>
#include <linker/target.hpp>
#include <string>
#include <vector>

namespace vysionc
{
    namespace linker
    {
        namespace windows
        {
            // Turns a VYSN container into a native Windows x86-64 executable.
            bool Link_Windows_X64(const std::vector<uint8_t>& bytecode, std::vector<uint8_t>& out,
                                  OutputKind output, const std::string& output_name,
                                  bytegen::GenDiagnostics& diagnostics);
        }
    }
}

#endif
