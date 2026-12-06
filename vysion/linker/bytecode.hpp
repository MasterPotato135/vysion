#ifndef LINKER_BYTECODE_HPP
#define LINKER_BYTECODE_HPP

#include <array>
#include <bytegen/diagnostics.hpp>
#include <bytegen/instructions.hpp>
#include <bytegen/registers.hpp>
#include <bytegen/sections.hpp>
#include <cstdint>
#include <gen/opcodes.hpp>
#include <string>
#include <vector>

namespace vysionc
{
    namespace linker
    {
        struct BytecodeElement
        {
            uint32_t offset = 0;
            uint32_t size = 0;
            std::string name;
        };

        struct BytecodeSection
        {
            bytegen::SectionKind kind = bytegen::SectionKind::Code;
            uint32_t base = 0;
            std::vector<uint8_t> bytes;
            std::vector<BytecodeElement> elements;
        };

        // Parsed VYSN container. Addresses stored inside it are flat: section base + offset.
        class BytecodeModule
        {
        public:
            bool Parse(const std::vector<uint8_t>& container, bytegen::GenDiagnostics& diagnostics);

            const BytecodeSection& Get(bytegen::SectionKind kind) const;
            bool Has_Entry() const;

            // Offset of the entry point inside the code section.
            uint32_t Entry_Offset() const;

            // Maps a flat container address back to (section, offset).
            bool Resolve(uint64_t address, bytegen::SectionKind& kind, uint32_t& offset) const;

        private:
            std::array<BytecodeSection, bytegen::kSectionCount> __Sections;
            bool __Has_Entry = false;
            uint32_t __Entry = 0;
        };

        struct DecodedOperand
        {
            bytegen::OperandKind kind = bytegen::OperandKind::Word;
            bytegen::Reg reg = bytegen::Reg::None;

            // Immediate, word, type or label value. Labels hold a code offset.
            int64_t value = 0;

            // True when the operand is an address inside the Data or ReadOnly section.
            bool is_reference = false;
            bytegen::SectionKind section = bytegen::SectionKind::Data;
            uint32_t section_offset = 0;
        };

        struct Instruction
        {
            opcodes op = opcodes::nop;
            uint32_t offset = 0;
            std::vector<DecodedOperand> operands;
        };

        // Decodes every element of the code section, one instruction per element.
        bool Decode_Code(const BytecodeModule& module, std::vector<Instruction>& out,
                         bytegen::GenDiagnostics& diagnostics);
    }
}

#endif
