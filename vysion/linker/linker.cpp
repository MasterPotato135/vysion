#include <linker/linker.hpp>
#include <linker/os/windows/win_x64.hpp>

namespace vysionc
{
    namespace linker
    {
        bool Link(const std::vector<uint8_t>& bytecode, const Target& target, std::vector<uint8_t>& out,
                  bytegen::GenDiagnostics& diagnostics)
        {
            if (target.os == OperatingSystem::Windows && target.arch == Architecture::X86_64)
            {
                return windows::Link_Windows_X64(bytecode, out, target.output,
                                                 target.output_name.empty() ? "VysionModule.dll" : target.output_name,
                                                 diagnostics);
            }

            diagnostics.Error("alvo de execução não suportado pelo linker atual");
            return false;
        }
    }
}
