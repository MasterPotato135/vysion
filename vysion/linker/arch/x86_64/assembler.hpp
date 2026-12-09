#ifndef LINKER_X86_64_ASSEMBLER_HPP
#define LINKER_X86_64_ASSEMBLER_HPP

#include <bin_arch/x86.hpp>
#include <cstdint>
#include <vector>

namespace vysionc
{
    namespace linker
    {
        namespace x64
        {
            class Assembler
            {
            public:
                void Clear();
                void Reserve_Labels(uint32_t count);
                void Bind(uint32_t label);
                uint32_t Label_Position(uint32_t label) const;

                uint32_t Size() const;
                const std::vector<uint8_t>& Bytes() const;
                const std::vector<Reference>& References() const;
                const std::vector<Branch>& Branches() const;

                bool Fits(const Branch& branch) const;
                void Resolve_Branches();

                // op r/m, r. The operand size selects the 8-bit or the wide form of the encoding.
                void Op_Reg(Encoding encoding, uint32_t size, Gpr reg, Gpr rm, bool byte_regs);

                // Same as Op_Reg, but the reg field carries an opcode extension.
                void Op_Ext(Encoding encoding, uint32_t size, uint8_t extension, Gpr rm, bool byte_regs);

                // Memory operand [rbp + displacement].
                void Op_Rbp(Encoding encoding, uint32_t size, Gpr reg, bool byte_regs, int32_t displacement);
                // Register-indirect memory operand with no displacement: [base].
                void Op_Base(Encoding encoding, uint32_t size, Gpr reg, Gpr base);
                void Lock_Op_Base(Encoding encoding, uint32_t size, Gpr reg, Gpr base);

                // Memory operand [rip + target].
                void Op_Rip(Encoding encoding, uint32_t size, Gpr reg, bool byte_regs, const Reference& target);

                void Mov_Imm(Gpr dst, uint32_t size, int64_t value);
                void Push(Gpr reg);
                void Pop(Gpr reg);
                void Setcc(Condition condition, Gpr reg);

                // Arithmetic on a 64-bit register with an immediate. Use the constants in extension::.
                void Arith_Imm(uint8_t extension, Gpr reg, int32_t value);

                // call qword [rip + target]
                void Call_Rip(const Reference& target);
                void Call_Register(Gpr target);

                void Call(uint32_t label, uint32_t owner);
                void Jump(uint32_t label, uint32_t owner, bool near);
                void Jump_If(Condition condition, uint32_t label, uint32_t owner, bool near);

                // Bit moves between a general-purpose register and xmm (size 4: movd, size 8: movq).
                void Sse_Move_To(uint8_t xmm, Gpr src, uint32_t size);
                void Sse_Move_From(Gpr dst, uint8_t xmm, uint32_t size);
                // Scalar arithmetic xmm_dst op= xmm_src. prefix: bytes::kSseDoublePrefix or kSseSinglePrefix.
                void Sse_Arith(uint16_t opcode, uint8_t prefix, uint8_t dst, uint8_t src);
                // Unordered scalar compare of xmm_a with xmm_b. prefix: kOperandSizePrefix for double, 0 for float.
                void Sse_Compare(uint8_t prefix, uint8_t a, uint8_t b);

                void Cqo();
                void Leave();
                void Ret();

            private:
                void Byte(uint8_t value);
                void Dword(uint32_t value);
                void Qword(uint64_t value);
                void Opcode(uint16_t opcode);
                void Prefix(uint32_t size, uint8_t reg, uint8_t rm, bool byte_regs);
                void Op_Modrm(Encoding encoding, uint32_t size, uint8_t reg, uint8_t rm, bool byte_regs);
                void Patch(uint32_t position, uint64_t value, uint32_t size);
                // Mandatory prefix, then REX (only when needed), then the opcode and a register-direct ModRM.
                void Sse_Rr(uint8_t prefix, bool rex_w, uint16_t opcode, uint8_t reg, uint8_t rm);

                std::vector<uint8_t> __Bytes;
                std::vector<uint32_t> __Labels;
                std::vector<Reference> __References;
                std::vector<Branch> __Branches;
            };
        }
    }
}

#endif
