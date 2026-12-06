#ifndef LINKER_WINDOWS_PE_WRITER_HPP
#define LINKER_WINDOWS_PE_WRITER_HPP

#include <bytegen/diagnostics.hpp>
#include <cstdint>
#include <linker/arch/x86_64/lowering.hpp>
#include <linker/imports.hpp>
#include <vector>

namespace vysionc
{
    namespace linker
    {
        namespace windows
        {
            struct PeInput
            {
                const x64::LoweredCode& code;
                const std::vector<uint8_t>& read_only;
                const std::vector<uint8_t>& data;
                const ImportTable& imports;
            };

            // Writes a PE32+ executable for x86-64 with the Windows console subsystem.
            bool Write_Pe(const PeInput& input, std::vector<uint8_t>& out, bytegen::GenDiagnostics& diagnostics);
        }
    }
}

#endif
