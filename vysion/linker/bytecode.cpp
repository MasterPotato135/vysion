#include <linker/bytecode.hpp>

namespace vysionc
{
    namespace linker
    {
        namespace
        {
            constexpr char kMagic[4] = {'V', 'Y', 'S', 'N'};
            constexpr uint16_t kVersion = 1;
            constexpr uint8_t kFlagHasEntry = 0x01;
            constexpr uint16_t kOpcodeCount = static_cast<uint16_t>(opcodes::sys_debug_getprocess) + 1;

            // Sequential little-endian reader with bounds checks.
            class ByteReader
            {
            public:
                explicit ByteReader(const std::vector<uint8_t>& bytes) : __Bytes(bytes)
                {
                }

                bool Read(uint64_t& value, uint32_t size)
                {
                    if (__Position + size > __Bytes.size())
                    {
                        return false;
                    }
                    value = 0;
                    for (uint32_t i = 0; i < size; ++i)
                    {
                        value |= static_cast<uint64_t>(__Bytes[__Position + i]) << (8 * i);
                    }
                    __Position += size;
                    return true;
                }

                bool Read_Text(std::string& text, uint32_t size)
                {
                    if (__Position + size > __Bytes.size())
                    {
                        return false;
                    }
                    text.assign(__Bytes.begin() + __Position, __Bytes.begin() + __Position + size);
                    __Position += size;
                    return true;
                }

            private:
                const std::vector<uint8_t>& __Bytes;
                size_t __Position = 0;
            };

            uint64_t Load(const std::vector<uint8_t>& bytes, uint32_t position, uint32_t size)
            {
                uint64_t value = 0;
                for (uint32_t i = 0; i < size; ++i)
                {
                    value |= static_cast<uint64_t>(bytes[position + i]) << (8 * i);
                }
                return value;
            }
        }

        bool BytecodeModule::Parse(const std::vector<uint8_t>& container, bytegen::GenDiagnostics& diagnostics)
        {
            ByteReader reader(container);
            uint64_t value = 0;

            for (char expected : kMagic)
            {
                if (!reader.Read(value, 1) || value != static_cast<uint8_t>(expected))
                {
                    diagnostics.Error("contêiner de bytecode inválido: assinatura VYSN ausente");
                    return false;
                }
            }

            if (!reader.Read(value, 2) || value != kVersion)
            {
                diagnostics.Error("versão de bytecode não suportada pelo linker");
                return false;
            }

            uint64_t flags = 0;
            uint64_t entry = 0;
            uint64_t count = 0;
            if (!reader.Read(flags, 1) || !reader.Read(entry, 4) || !reader.Read(count, 1))
            {
                diagnostics.Error("cabeçalho de bytecode truncado");
                return false;
            }
            if (count != bytegen::kSectionCount)
            {
                diagnostics.Error("quantidade de seções do bytecode inesperada");
                return false;
            }

            for (size_t i = 0; i < bytegen::kSectionCount; ++i)
            {
                __Sections[i].kind = static_cast<bytegen::SectionKind>(i);
            }

            std::array<uint32_t, bytegen::kSectionCount> sizes{};
            for (uint64_t s = 0; s < count; ++s)
            {
                uint64_t kind = 0;
                uint64_t base = 0;
                uint64_t size = 0;
                uint64_t element_count = 0;
                if (!reader.Read(kind, 1) || !reader.Read(base, 4) || !reader.Read(size, 4) ||
                    !reader.Read(element_count, 4))
                {
                    diagnostics.Error("tabela de seções do bytecode truncada");
                    return false;
                }
                if (kind >= bytegen::kSectionCount)
                {
                    diagnostics.Error("tipo de seção desconhecido no bytecode");
                    return false;
                }

                BytecodeSection& section = __Sections[static_cast<size_t>(kind)];
                section.base = static_cast<uint32_t>(base);
                sizes[static_cast<size_t>(kind)] = static_cast<uint32_t>(size);

                for (uint64_t e = 0; e < element_count; ++e)
                {
                    BytecodeElement element;
                    uint64_t element_offset = 0;
                    uint64_t element_size = 0;
                    uint64_t name_size = 0;
                    if (!reader.Read(element_offset, 4) || !reader.Read(element_size, 4) ||
                        !reader.Read(name_size, 2) || !reader.Read_Text(element.name, static_cast<uint32_t>(name_size)))
                    {
                        diagnostics.Error("tabela de elementos do bytecode truncada");
                        return false;
                    }
                    element.offset = static_cast<uint32_t>(element_offset);
                    element.size = static_cast<uint32_t>(element_size);
                    section.elements.push_back(element);
                }
            }

            for (size_t i = 0; i < bytegen::kSectionCount; ++i)
            {
                BytecodeSection& section = __Sections[i];
                if (static_cast<uint64_t>(section.base) + sizes[i] > container.size())
                {
                    diagnostics.Error("seção do bytecode fora dos limites do contêiner");
                    return false;
                }
                section.bytes.assign(container.begin() + section.base,
                                     container.begin() + section.base + sizes[i]);
            }

            __Has_Entry = (flags & kFlagHasEntry) != 0;
            __Entry = static_cast<uint32_t>(entry);
            return true;
        }

        const BytecodeSection& BytecodeModule::Get(bytegen::SectionKind kind) const
        {
            return __Sections[static_cast<size_t>(kind)];
        }

        bool BytecodeModule::Has_Entry() const
        {
            return __Has_Entry;
        }

        uint32_t BytecodeModule::Entry_Offset() const
        {
            return __Entry - Get(bytegen::SectionKind::Code).base;
        }

        bool BytecodeModule::Resolve(uint64_t address, bytegen::SectionKind& kind, uint32_t& offset) const
        {
            for (const BytecodeSection& section : __Sections)
            {
                if (section.bytes.empty() || address < section.base)
                {
                    continue;
                }
                uint64_t relative = address - section.base;
                if (relative < section.bytes.size())
                {
                    kind = section.kind;
                    offset = static_cast<uint32_t>(relative);
                    return true;
                }
            }
            return false;
        }

        bool Decode_Code(const BytecodeModule& module, std::vector<Instruction>& out,
                         bytegen::GenDiagnostics& diagnostics)
        {
            const BytecodeSection& code = module.Get(bytegen::SectionKind::Code);
            out.clear();
            out.reserve(code.elements.size());

            for (const BytecodeElement& element : code.elements)
            {
                if (element.size < bytegen::kOpcodeBytes ||
                    static_cast<uint64_t>(element.offset) + element.size > code.bytes.size())
                {
                    diagnostics.Error("elemento de código fora dos limites da seção");
                    return false;
                }

                uint16_t raw = static_cast<uint16_t>(Load(code.bytes, element.offset, bytegen::kOpcodeBytes));
                if (raw >= kOpcodeCount)
                {
                    diagnostics.Error("opcode desconhecido no bytecode: " + std::to_string(raw));
                    return false;
                }

                opcodes op = static_cast<opcodes>(raw);
                if (bytegen::Encoded_Size(op) != element.size)
                {
                    diagnostics.Error("tamanho de instrução incompatível com a especificação: opcode " +
                                      std::to_string(raw));
                    return false;
                }

                Instruction inst;
                inst.op = op;
                inst.offset = element.offset;

                const bytegen::InstructionSpec& spec = bytegen::Spec_Of(op);
                inst.operands.reserve(spec.operands.size());

                for (size_t i = 0; i < spec.operands.size(); ++i)
                {
                    DecodedOperand operand;
                    operand.kind = spec.operands[i];
                    uint32_t position = element.offset + bytegen::Operand_Offset(op, i);

                    switch (operand.kind)
                    {
                        case bytegen::OperandKind::Register:
                            operand.reg = static_cast<bytegen::Reg>(code.bytes[position]);
                            if (!bytegen::Is_Valid(operand.reg))
                            {
                                diagnostics.Error("registrador inválido no bytecode");
                                return false;
                            }
                            break;

                        case bytegen::OperandKind::Immediate:
                        case bytegen::OperandKind::Address:
                        {
                            uint64_t raw_value = Load(code.bytes, position, 8);
                            operand.value = static_cast<int64_t>(raw_value);

                            // Only memory access and address loads can refer to another section.
                            bool may_reference = operand.kind == bytegen::OperandKind::Address ||
                                                 op == opcodes::ldi;
                            bytegen::SectionKind section = bytegen::SectionKind::Data;
                            uint32_t section_offset = 0;
                            if (may_reference && module.Resolve(raw_value, section, section_offset))
                            {
                                operand.is_reference = true;
                                operand.section = section;
                                operand.section_offset = section_offset;
                            }
                            else if (operand.kind == bytegen::OperandKind::Address)
                            {
                                diagnostics.Error("endereço absoluto não reconhecido no bytecode");
                                return false;
                            }
                            break;
                        }

                        case bytegen::OperandKind::Label:
                        case bytegen::OperandKind::Type:
                        case bytegen::OperandKind::Word:
                            operand.value = static_cast<int64_t>(Load(code.bytes, position, 4));
                            break;
                    }

                    inst.operands.push_back(operand);
                }

                out.push_back(inst);
            }
            return true;
        }
    }
}
