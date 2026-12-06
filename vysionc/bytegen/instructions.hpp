#ifndef BYTEGEN_INSTRUCTIONS_HPP
#define BYTEGEN_INSTRUCTIONS_HPP

#include <bytegen/diagnostics.hpp>
#include <bytegen/labels.hpp>
#include <bytegen/registers.hpp>
#include <bytegen/sections.hpp>
#include <cstddef>
#include <cstdint>
#include <gen/opcodes.hpp>
#include <initializer_list>
#include <vector>

namespace vysionc
{
    namespace bytegen
    {
        // Operand kinds from the specification: [REG], [IMM], [ADDRESS], [LABEL], [TYPE], [COUNT/OFFSET/SIZE/INDEX].
        enum class OperandKind : uint8_t
        {
            Register,
            Immediate,
            Address,
            Label,
            Type,
            Word
        };

        struct Operand
        {
            OperandKind kind = OperandKind::Word;
            Reg reg = Reg::None;
            int64_t value = 0;
            LabelId label = kInvalidLabel;
            SectionKind section = SectionKind::Data;
            bool relocated = false;

            static Operand Register(Reg reg);
            static Operand Immediate(int64_t value);
            static Operand Word(uint32_t value);
            static Operand Type(uint32_t type_id);
            static Operand Label(LabelId label);
            static Operand Address(uint64_t absolute);

            // Address of a position in another section, resolved at link time.
            // kind = Address for ld/wr; kind = Immediate to load the address (ldi).
            static Operand Reference(SectionKind section, uint32_t offset,
                                     OperandKind kind = OperandKind::Address);
        };

        struct InstructionSpec
        {
            std::vector<OperandKind> operands;
            bool is_syscall = false;
        };

        constexpr uint32_t kOpcodeBytes = 2;

        const InstructionSpec& Spec_Of(opcodes op);
        uint32_t Operand_Size(OperandKind kind);
        uint32_t Encoded_Size(opcodes op);
        uint32_t Operand_Offset(opcodes op, size_t index);

        // Writes instructions into the code section. Each instruction becomes a table element.
        class Emitter
        {
        public:
            Emitter(Section& code, LabelTable& labels, GenDiagnostics& diagnostics);

            uint32_t Emit(opcodes op, std::initializer_list<Operand> operands = {});
            uint32_t Emit_Vector(opcodes op, const std::vector<Operand>& operands);

            // Binds a label to the current position in the code section.
            void Bind(LabelId label);

            // Rewrites an already emitted 4-byte operand (e.g. the frame size).
            void Patch_Word(uint32_t instruction, size_t operand_index, uint32_t value);

            uint32_t Offset() const;

        private:
            bool Validate(opcodes op, const std::vector<Operand>& operands) const;

            Section& __Code;
            LabelTable& __Labels;
            GenDiagnostics& __Diagnostics;
        };
    }
}

#endif
