#include <bin_arch/vysion_win.hpp>
#include <linker/arch/x86_64/lowering.hpp>
#include <linker/bytecode.hpp>
#include <linker/os/windows/pe_writer.hpp>
#include <linker/os/windows/syscalls.hpp>
#include <linker/os/windows/win_x64.hpp>
#include <algorithm>

namespace vysionc
{
    namespace linker
    {
        namespace windows
        {
            bool Link_Windows_X64(const std::vector<uint8_t>& bytecode, std::vector<uint8_t>& out,
                                  OutputKind output, const std::string& output_name,
                                  bytegen::GenDiagnostics& diagnostics)
            {
                BytecodeModule module;
                if (!module.Parse(bytecode, diagnostics))
                {
                    return false;
                }
                const bool is_dll = output == OutputKind::DynamicLibrary;
                if (!is_dll && !module.Has_Entry())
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
                std::vector<PeExport> exports;
                if(is_dll)
                {
                    const BytecodeSection& info = module.Get(bytegen::SectionKind::Info);
                    for(const BytecodeElement& element : info.elements)
                    {
                        bytegen::SectionKind section;
                        std::string name;
                        if(element.name.rfind("export:code:", 0) == 0)
                        {
                            section = bytegen::SectionKind::Code;
                            name = element.name.substr(12);
                        }
                        else if(element.name.rfind("export:data:", 0) == 0)
                        {
                            section = bytegen::SectionKind::Data;
                            name = element.name.substr(12);
                        }
                        else continue;
                        if(element.size < 4 || static_cast<uint64_t>(element.offset) + 4 > info.bytes.size())
                        {
                            diagnostics.Error("registro de exportação inválido no bytecode");
                            return false;
                        }
                        uint32_t offset = static_cast<uint32_t>(info.bytes[element.offset]) |
                                          (static_cast<uint32_t>(info.bytes[element.offset + 1]) << 8) |
                                          (static_cast<uint32_t>(info.bytes[element.offset + 2]) << 16) |
                                          (static_cast<uint32_t>(info.bytes[element.offset + 3]) << 24);
                        if(section == bytegen::SectionKind::Code && offset >= code.bytes.size())
                        {
                            diagnostics.Error("export offset is outside the code section: " + name);
                            return false;
                        }
                        exports.push_back(PeExport{name, section, offset});
                    }
                    if(exports.empty())
                    {
                        diagnostics.Error("a DLL precisa exportar pelo menos uma função ou variável public");
                        return false;
                    }
                }
                ImportTable imports;
                x64::LoweringEnvironment environment{Resolve_Call, Win64_Convention(), imports, diagnostics, is_dll};
                x64::Lowering lowering(instructions, is_dll ? 0 : module.Entry_Offset(), static_cast<uint32_t>(code.bytes.size()),
                                       environment);

                x64::LoweredCode lowered;
                if (!lowering.Run(lowered))
                {
                    return false;
                }
                for(PeExport& exported : exports)
                {
                    if(exported.section != bytegen::SectionKind::Code) continue;
                    auto instruction = std::lower_bound(instructions.begin(), instructions.end(), exported.offset,
                        [](const Instruction& item, uint32_t value) { return item.offset < value; });
                    if(instruction == instructions.end() || instruction->offset != exported.offset)
                    {
                        diagnostics.Error("export does not point to an instruction: " + exported.name);
                        return false;
                    }
                    const std::size_t index = static_cast<std::size_t>(instruction - instructions.begin());
                    if(index >= lowered.instruction_offsets.size())
                    {
                        diagnostics.Error("native export offset is missing: " + exported.name);
                        return false;
                    }
                    exported.offset = lowered.instruction_offsets[index];
                }

                PeInput input{lowered, module.Get(bytegen::SectionKind::ReadOnly).bytes,
                              module.Get(bytegen::SectionKind::Data).bytes, imports, is_dll, output_name, exports};
                return Write_Pe(input, out, diagnostics);
            }
        }
    }
}
