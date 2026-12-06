#include <bin_arch/vysion_win.hpp>
#include <linker/arch/x86_64/lowering.hpp>
#include <linker/bytecode.hpp>
#include <linker/os/windows/pe_writer.hpp>
#include <linker/os/windows/syscalls.hpp>
#include <linker/os/windows/win_x64.hpp>

namespace vysionc
{
    namespace linker
    {
        namespace windows
        {
            bool Link_Windows_X64(const std::vector<uint8_t>& bytecode, std::vector<uint8_t>& out,
                                  bytegen::GenDiagnostics& diagnostics)
            {
                BytecodeModule module;
                if (!module.Parse(bytecode, diagnostics))
                {
                    return false;
                }
                if (!module.Has_Entry())
                {
                    diagnostics.Error("ponto de entrada Main.main não encontrado no bytecode");
                    return false;
                }

                std::vector<Instruction> instructions;
                if (!Decode_Code(module, instructions, diagnostics))
                {
                    return false;
                }

                const BytecodeSection& code = module.Get(bytegen::SectionKind::Code);
                ImportTable imports;
                x64::LoweringEnvironment environment{Resolve_Call, Win64_Convention(), imports, diagnostics};
                x64::Lowering lowering(instructions, module.Entry_Offset(), static_cast<uint32_t>(code.bytes.size()),
                                       environment);

                x64::LoweredCode lowered;
                if (!lowering.Run(lowered))
                {
                    return false;
                }

                PeInput input{lowered, module.Get(bytegen::SectionKind::ReadOnly).bytes,
                              module.Get(bytegen::SectionKind::Data).bytes, imports};
                return Write_Pe(input, out, diagnostics);
            }
        }
    }
}
