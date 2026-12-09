#ifndef LINKER_WINDOWS_PE_WRITER_HPP
#define LINKER_WINDOWS_PE_WRITER_HPP

#include <bytegen/diagnostics.hpp>
#include <cstdint>
#include <linker/arch/x86_64/lowering.hpp>
#include <linker/imports.hpp>
#include <string>
#include <vector>

namespace vysionc
{
    namespace linker
    {
        namespace windows
        {
            struct PeExport
            {
                std::string name;
                bytegen::SectionKind section = bytegen::SectionKind::Code;
                uint32_t offset = 0;
            };

            struct PeInput
            {
                const x64::LoweredCode& code;
                const std::vector<uint8_t>& read_only;
                const std::vector<uint8_t>& data;
                const ImportTable& imports;
                bool is_dll = false;
                std::string dll_name;
                const std::vector<PeExport>& exports;
            };

            // Writes a PE32+ executable or DLL for x86-64 with shared section/import handling.
            bool Write_Pe(const PeInput& input, std::vector<uint8_t>& out, bytegen::GenDiagnostics& diagnostics);
        }
    }
}

#endif
