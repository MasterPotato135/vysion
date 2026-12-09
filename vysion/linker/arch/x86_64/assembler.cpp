#include <cstdint>
#include <linker/arch/x86_64/assembler.hpp>

namespace vysionc
{
    namespace linker
    {
        namespace x64
        {
            namespace
            {
                constexpr uint32_t kUnbound = 0xFFFFFFFFu;

                uint8_t Index(Gpr reg)
                {
                    return static_cast<uint8_t>(reg);
                }

                // spl, bpl, sil and dil need an empty REX prefix to be addressed as byte registers.
                bool Needs_Byte_Rex(uint8_t index)
                {
                    return index >= 4 && index < 8;
                }
            }

            void Assembler::Clear()
            {
                __Bytes.clear();
                __Labels.clear();
                __References.clear();
                __Branches.clear();
            }

            void Assembler::Reserve_Labels(uint32_t count)
            {
                __Labels.assign(count, kUnbound);
            }

            void Assembler::Bind(uint32_t label)
            {
                __Labels[label] = Size();
            }

            uint32_t Assembler::Label_Position(uint32_t label) const
            {
                return __Labels[label];
            }

            uint32_t Assembler::Size() const
            {
                return static_cast<uint32_t>(__Bytes.size());
            }

            const std::vector<uint8_t>& Assembler::Bytes() const
            {
                return __Bytes;
            }

            const std::vector<Reference>& Assembler::References() const
            {
                return __References;
            }

            const std::vector<Branch>& Assembler::Branches() const
            {
                return __Branches;
            }

            bool Assembler::Fits(const Branch& branch) const
            {
                if (branch.near)
                {
                    return true;
                }
                uint32_t target = __Labels[branch.label];
                if (target == kUnbound)
                {
                    return false;
                }
                int64_t displacement = static_cast<int64_t>(target) - static_cast<int64_t>(branch.position + 1);
                return displacement >= -128 && displacement <= 127;
            }

            void Assembler::Resolve_Branches()
            {
                for (const Branch& branch : __Branches)
                {
                    int64_t target = static_cast<int64_t>(__Labels[branch.label]);
                    if (branch.near)
                    {
                        int64_t displacement = target - static_cast<int64_t>(branch.position + 4);
                        Patch(branch.position, static_cast<uint64_t>(displacement), 4);
                    }
                    else
                    {
                        int64_t displacement = target - static_cast<int64_t>(branch.position + 1);
                        Patch(branch.position, static_cast<uint64_t>(displacement), 1);
                    }
                }
            }

            void Assembler::Op_Reg(Encoding encoding, uint32_t size, Gpr reg, Gpr rm, bool byte_regs)
            {
                Op_Modrm(encoding, size, Index(reg), Index(rm), byte_regs);
            }

            void Assembler::Op_Ext(Encoding encoding, uint32_t size, uint8_t extension, Gpr rm, bool byte_regs)
            {
                Op_Modrm(encoding, size, extension, Index(rm), byte_regs);
            }

            void Assembler::Op_Rbp(Encoding encoding, uint32_t size, Gpr reg, bool byte_regs, int32_t displacement)
            {
                Prefix(size, Index(reg), 0, byte_regs || size == 1);
                Opcode(size == 1 ? encoding.byte_form : encoding.wide_form);
                Byte(static_cast<uint8_t>(bytes::kRbpDisp32 | ((Index(reg) & 7) << 3)));
                Dword(static_cast<uint32_t>(displacement));
            }

            // mov reg, [base]: rsp/r12 need a SIB byte, and rbp/r13 cannot use mod 00 (that means RIP-relative),
            // so they take an 8-bit zero displacement.
            void Assembler::Op_Base(Encoding encoding, uint32_t size, Gpr reg, Gpr base)
            {
                uint8_t base_index = Index(base);
                uint8_t reg_bits = static_cast<uint8_t>((Index(reg) & 7) << 3);
                Prefix(size, Index(reg), base_index, size == 1);
                Opcode(size == 1 ? encoding.byte_form : encoding.wide_form);
                uint8_t low = base_index & 7;
                if (low == 5)
                {
                    Byte(static_cast<uint8_t>(0x40 | reg_bits | low));
                    Byte(0x00);
                    return;
                }
                Byte(static_cast<uint8_t>(reg_bits | low));
                if (low == 4)
                {
                    Byte(0x24);
                }
            }

            void Assembler::Lock_Op_Base(Encoding encoding, uint32_t size, Gpr reg, Gpr base)
            {
                Byte(0xF0);
                Op_Base(encoding, size, reg, base);
            }

            void Assembler::Op_Rip(Encoding encoding, uint32_t size, Gpr reg, bool byte_regs, const Reference& target)
            {
                Prefix(size, Index(reg), 0, byte_regs || size == 1);
                Opcode(size == 1 ? encoding.byte_form : encoding.wide_form);
                Byte(static_cast<uint8_t>(bytes::kRipRelative | ((Index(reg) & 7) << 3)));

                Reference placed = target;
                placed.position = Size();
                __References.push_back(placed);
                Dword(0);
            }

            void Assembler::Mov_Imm(Gpr dst, uint32_t size, int64_t value)
            {
                uint8_t index = Index(dst);
                if (size == 8 && (value < INT32_MIN || value > INT32_MAX))
                {
                    Prefix(8, 0, index, false);
                    Byte(static_cast<uint8_t>(bytes::kMovImmBase + (index & 7)));
                    Qword(static_cast<uint64_t>(value));
                }
                else if (size == 8)
                {
                    // Sign-extended 32-bit immediate, shorter than movabs.
                    Prefix(8, 0, index, false);
                    Byte(bytes::kMovImmSignExtended);
                    Byte(static_cast<uint8_t>(bytes::kRegisterDirect | (index & 7)));
                    Dword(static_cast<uint32_t>(value));
                }
                else
                {
                    // Narrow results only need the low bits, so a 32-bit move is enough.
                    Prefix(4, 0, index, false);
                    Byte(static_cast<uint8_t>(bytes::kMovImmBase + (index & 7)));
                    Dword(static_cast<uint32_t>(value));
                }
            }

            void Assembler::Push(Gpr reg)
            {
                uint8_t index = Index(reg);
                if (index >= 8)
                {
                    Byte(bytes::kRexWithB);
                }
                Byte(static_cast<uint8_t>(bytes::kPushBase + (index & 7)));
            }

            void Assembler::Pop(Gpr reg)
            {
                uint8_t index = Index(reg);
                if (index >= 8)
                {
                    Byte(bytes::kRexWithB);
                }
                Byte(static_cast<uint8_t>(bytes::kPopBase + (index & 7)));
            }

            void Assembler::Setcc(Condition condition, Gpr reg)
            {
                Prefix(1, 0, Index(reg), true);
                Byte(bytes::kTwoByteEscape);
                Byte(static_cast<uint8_t>(bytes::kSetccBase | static_cast<uint8_t>(condition)));
                Byte(static_cast<uint8_t>(bytes::kRegisterDirect | (Index(reg) & 7)));
            }

            void Assembler::Arith_Imm(uint8_t extension, Gpr reg, int32_t value)
            {
                uint8_t index = Index(reg);
                Prefix(8, 0, index, false);
                if (value >= -128 && value <= 127)
                {
                    Byte(bytes::kArithImm8);
                    Byte(static_cast<uint8_t>(bytes::kRegisterDirect | (extension << 3) | (index & 7)));
                    Byte(static_cast<uint8_t>(value));
                }
                else
                {
                    Byte(bytes::kArithImm32);
                    Byte(static_cast<uint8_t>(bytes::kRegisterDirect | (extension << 3) | (index & 7)));
                    Dword(static_cast<uint32_t>(value));
                }
            }

            void Assembler::Call_Rip(const Reference& target)
            {
                Byte(bytes::kCallIndirect);
                Byte(bytes::kCallRipRelative);

                Reference placed = target;
                placed.position = Size();
                __References.push_back(placed);
                Dword(0);
            }

            void Assembler::Call_Register(Gpr target)
            {
                uint8_t index = Index(target);
                Prefix(8, 2, index, false);
                Byte(bytes::kCallIndirect);
                Byte(static_cast<uint8_t>(bytes::kRegisterDirect | (2 << 3) | (index & 7)));
            }

            void Assembler::Call(uint32_t label, uint32_t owner)
            {
                Byte(bytes::kCallNear);
                __Branches.push_back(Branch{Size(), label, owner, true});
                Dword(0);
            }

            void Assembler::Jump(uint32_t label, uint32_t owner, bool near)
            {
                Byte(near ? bytes::kJumpNear : bytes::kJumpShort);
                __Branches.push_back(Branch{Size(), label, owner, near});
                if (near)
                {
                    Dword(0);
                }
                else
                {
                    Byte(0);
                }
            }

            void Assembler::Jump_If(Condition condition, uint32_t label, uint32_t owner, bool near)
            {
                uint8_t code = static_cast<uint8_t>(condition);
                if (near)
                {
                    Byte(bytes::kTwoByteEscape);
                    Byte(static_cast<uint8_t>(bytes::kJccNearBase | code));
                }
                else
                {
                    Byte(static_cast<uint8_t>(bytes::kJccShortBase | code));
                }
                __Branches.push_back(Branch{Size(), label, owner, near});
                if (near)
                {
                    Dword(0);
                }
                else
                {
                    Byte(0);
                }
            }

            void Assembler::Cqo()
            {
                Byte(bytes::kRexWCqo);
                Byte(bytes::kCqo);
            }

            void Assembler::Leave()
            {
                Byte(bytes::kLeave);
            }

            void Assembler::Ret()
            {
                Byte(bytes::kRet);
            }

            void Assembler::Byte(uint8_t value)
            {
                __Bytes.push_back(value);
            }

            void Assembler::Dword(uint32_t value)
            {
                for (uint32_t i = 0; i < 4; ++i)
                {
                    __Bytes.push_back(static_cast<uint8_t>((value >> (8 * i)) & 0xFF));
                }
            }

            void Assembler::Qword(uint64_t value)
            {
                for (uint32_t i = 0; i < 8; ++i)
                {
                    __Bytes.push_back(static_cast<uint8_t>((value >> (8 * i)) & 0xFF));
                }
            }

            void Assembler::Opcode(uint16_t opcode)
            {
                if (opcode > 0xFF)
                {
                    Byte(static_cast<uint8_t>(opcode >> 8));
                }
                Byte(static_cast<uint8_t>(opcode & 0xFF));
            }

            // Emits the operand-size prefix and the REX byte when they are needed.
            void Assembler::Prefix(uint32_t size, uint8_t reg, uint8_t rm, bool byte_regs)
            {
                if (size == 2)
                {
                    Byte(bytes::kOperandSizePrefix);
                }

                uint8_t rex = bytes::kRexBase;
                if (size == 8)
                {
                    rex |= bytes::kRexW;
                }
                if (reg & bytes::kExtendedRegisterBit)
                {
                    rex |= bytes::kRexR;
                }
                if (rm & bytes::kExtendedRegisterBit)
                {
                    rex |= bytes::kRexB;
                }

                bool byte_rex = byte_regs && (Needs_Byte_Rex(reg) || Needs_Byte_Rex(rm));
                if (rex != bytes::kRexBase || byte_rex)
                {
                    Byte(rex);
                }
            }

            void Assembler::Op_Modrm(Encoding encoding, uint32_t size, uint8_t reg, uint8_t rm, bool byte_regs)
            {
                Prefix(size, reg, rm, byte_regs || size == 1);
                Opcode(size == 1 ? encoding.byte_form : encoding.wide_form);
                Byte(static_cast<uint8_t>(bytes::kRegisterDirect | ((reg & 7) << 3) | (rm & 7)));
            }

            void Assembler::Patch(uint32_t position, uint64_t value, uint32_t size)
            {
                for (uint32_t i = 0; i < size; ++i)
                {
                    __Bytes[position + i] = static_cast<uint8_t>((value >> (8 * i)) & 0xFF);
                }
            }
        }
    }
}

namespace vysionc
{
    namespace linker
    {
        namespace x64
        {
            void Assembler::Sse_Rr(uint8_t prefix, bool rex_w, uint16_t opcode, uint8_t reg, uint8_t rm)
            {
                if (prefix != 0)
                {
                    Byte(prefix);
                }
                uint8_t rex = bytes::kRexBase;
                if (rex_w)
                {
                    rex |= bytes::kRexW;
                }
                if (reg & bytes::kExtendedRegisterBit)
                {
                    rex |= bytes::kRexR;
                }
                if (rm & bytes::kExtendedRegisterBit)
                {
                    rex |= bytes::kRexB;
                }
                if (rex != bytes::kRexBase)
                {
                    Byte(rex);
                }
                Opcode(opcode);
                Byte(static_cast<uint8_t>(bytes::kRegisterDirect | ((reg & 7) << 3) | (rm & 7)));
            }

            void Assembler::Sse_Move_To(uint8_t xmm, Gpr src, uint32_t size)
            {
                Sse_Rr(bytes::kOperandSizePrefix, size == 8, sse::kMoveToXmm, xmm, static_cast<uint8_t>(src));
            }

            void Assembler::Sse_Move_From(Gpr dst, uint8_t xmm, uint32_t size)
            {
                Sse_Rr(bytes::kOperandSizePrefix, size == 8, sse::kMoveFromXmm, xmm, static_cast<uint8_t>(dst));
            }

            void Assembler::Sse_Arith(uint16_t opcode, uint8_t prefix, uint8_t dst, uint8_t src)
            {
                Sse_Rr(prefix, false, opcode, dst, src);
            }

            void Assembler::Sse_Compare(uint8_t prefix, uint8_t a, uint8_t b)
            {
                Sse_Rr(prefix, false, sse::kUcomi, a, b);
            }
        }
    }
}
