#ifndef BIN_ARCH_X86_HPP
#define BIN_ARCH_X86_HPP

// x86-64 instruction set used by the assembler and by the lowering.
//
// Everything in this header is a property of the ISA or of the System V / Win64
// calling conventions. It does not depend on the host compiler or on the host
// operating system, so the linker can emit code for any x86-64 target. File
// formats (PE, ELF...) live in their own headers under bin_arch/.

#include <array>
#include <cstdint>

namespace vysionc
{
    namespace linker
    {
        namespace x64
        {
            // General-purpose registers, numbered as in the ModRM/REX encoding.
            enum class Gpr : uint8_t
            {
                Rax = 0,
                Rcx = 1,
                Rdx = 2,
                Rbx = 3,
                Rsp = 4,
                Rbp = 5,
                Rsi = 6,
                Rdi = 7,
                R8 = 8,
                R9 = 9,
                R10 = 10,
                R11 = 11,
                R12 = 12,
                R13 = 13,
                R14 = 14,
                R15 = 15
            };

            // Condition codes: the low nibble of Jcc (0F 80+cc / 70+cc) and SETcc (0F 90+cc).
            enum class Condition : uint8_t
            {
                Overflow = 0,
                NoOverflow = 1,
                Below = 2,
                AboveEqual = 3,
                Equal = 4,
                NotEqual = 5,
                BelowEqual = 6,
                Above = 7,
                Parity = 10,
                NoParity = 11,
                Sign = 8,
                NoSign = 9,
                Less = 12,
                GreaterEqual = 13,
                LessEqual = 14,
                Greater = 15
            };

            // The opposite condition differs only in the lowest bit of the code.
            inline Condition Negate(Condition condition)
            {
                return static_cast<Condition>(static_cast<uint8_t>(condition) ^ 1u);
            }

            // Opcode bytes for an instruction in its wide form (operand size 2, 4 or 8)
            // and in its byte form (operand size 1). A value of 0x0Fxx is a two-byte opcode.
            struct Encoding
            {
                uint16_t wide_form;
                uint16_t byte_form;
            };

            namespace encoding
            {
                // r/m, r forms (ModRM.reg is the source).
                constexpr Encoding kAdd{0x01, 0x00};
                constexpr Encoding kOr{0x09, 0x08};
                constexpr Encoding kAnd{0x21, 0x20};
                constexpr Encoding kSub{0x29, 0x28};
                constexpr Encoding kXor{0x31, 0x30};
                constexpr Encoding kCmp{0x39, 0x38};
                constexpr Encoding kTest{0x85, 0x84};
                constexpr Encoding kMovStore{0x89, 0x88};
                constexpr Encoding kMovRegReg{0x89, 0x88};
                constexpr Encoding kXchg{0x87, 0x86};
                constexpr Encoding kXadd{0x0FC1, 0x0FC0};

                // r, r/m forms (ModRM.reg is the destination).
                constexpr Encoding kMovLoad{0x8B, 0x8A};
                constexpr Encoding kLea{0x8D, 0x8D};
                constexpr Encoding kImul{0x0FAF, 0x0FAF};
                constexpr Encoding kMovsxd{0x63, 0x63};
                constexpr Encoding kMovzxByte{0x0FB6, 0x0FB6};
                constexpr Encoding kMovzxWord{0x0FB7, 0x0FB7};
                constexpr Encoding kMovsxByte{0x0FBE, 0x0FBE};
                constexpr Encoding kMovsxWord{0x0FBF, 0x0FBF};

                // Opcode groups: the ModRM.reg field selects the operation (see extension::).
                constexpr Encoding kGroupUnary{0xF7, 0xF6};   // not, neg, mul, div, idiv
                constexpr Encoding kGroupIncDec{0xFF, 0xFE};  // inc, dec
                constexpr Encoding kGroupShift{0xD3, 0xD2};   // shifts by cl
            }

            // ModRM.reg values that select the operation inside an opcode group.
            namespace extension
            {
                constexpr uint8_t kIncrement = 0;
                constexpr uint8_t kDecrement = 1;
                constexpr uint8_t kNot = 2;
                constexpr uint8_t kNeg = 3;
                constexpr uint8_t kAnd = 4;
                constexpr uint8_t kSub = 5;
                constexpr uint8_t kAdd = 0;
                constexpr uint8_t kDiv = 6;
                constexpr uint8_t kIdiv = 7;
                constexpr uint8_t kShiftLeft = 4;
                constexpr uint8_t kShiftRight = 5;
                constexpr uint8_t kShiftArithmeticRight = 7;
            }

            // Raw byte values used to build instructions.
            // SSE/SSE2 scalar opcodes (two-byte, escape 0F). movq/movd move bits between a GPR and an xmm register.
            namespace sse
            {
                constexpr uint16_t kMoveToXmm = 0x0F6E;     // movd/movq xmm, r/m
                constexpr uint16_t kMoveFromXmm = 0x0F7E;   // movd/movq r/m, xmm
                constexpr uint16_t kAdd = 0x0F58;           // addsd/addss
                constexpr uint16_t kMul = 0x0F59;           // mulsd/mulss
                constexpr uint16_t kSub = 0x0F5C;           // subsd/subss
                constexpr uint16_t kDiv = 0x0F5E;           // divsd/divss
                constexpr uint16_t kUcomi = 0x0F2E;        // ucomisd/ucomiss: sets ZF, PF, CF
            }

            namespace bytes
            {
                // REX prefix.
                constexpr uint8_t kRexBase = 0x40;
                constexpr uint8_t kRexW = 0x08;
                constexpr uint8_t kRexR = 0x04;
                constexpr uint8_t kRexB = 0x01;
                constexpr uint8_t kRexWithB = 0x41;
                constexpr uint8_t kRexWCqo = 0x48;
                constexpr uint8_t kExtendedRegisterBit = 0x08;

                // Prefixes and escapes.
                constexpr uint8_t kOperandSizePrefix = 0x66;
                constexpr uint8_t kTwoByteEscape = 0x0F;
                // Scalar SSE mandatory prefixes: F2 = double (sd), F3 = float (ss). They precede the REX prefix.
                constexpr uint8_t kSseDoublePrefix = 0xF2;
                constexpr uint8_t kSseSinglePrefix = 0xF3;

                // ModRM building blocks.
                constexpr uint8_t kRegisterDirect = 0xC0;   // mod = 11
                constexpr uint8_t kRbpDisp32 = 0x85;        // mod = 10, rm = 101 (rbp + disp32)
                constexpr uint8_t kRipRelative = 0x05;      // mod = 00, rm = 101 (rip + disp32)
                constexpr uint8_t kCallRipRelative = 0x15;  // call r/m64 with reg = 2, rip + disp32

                // Moves and arithmetic.
                constexpr uint8_t kMovImmBase = 0xB8;          // B8+r imm32, or imm64 with REX.W
                constexpr uint8_t kMovImmSignExtended = 0xC7;  // REX.W C7 /0 imm32
                constexpr uint8_t kArithImm8 = 0x83;           // group 1, imm8
                constexpr uint8_t kArithImm32 = 0x81;          // group 1, imm32

                // Stack.
                constexpr uint8_t kPushBase = 0x50;
                constexpr uint8_t kPopBase = 0x58;
                constexpr uint8_t kLeave = 0xC9;
                constexpr uint8_t kRet = 0xC3;

                // Conditions and branches.
                constexpr uint8_t kSetccBase = 0x90;      // 0F 90+cc
                constexpr uint8_t kJccNearBase = 0x80;    // 0F 80+cc rel32
                constexpr uint8_t kJccShortBase = 0x70;   // 70+cc rel8
                constexpr uint8_t kJumpNear = 0xE9;       // rel32
                constexpr uint8_t kJumpShort = 0xEB;      // rel8
                constexpr uint8_t kCallNear = 0xE8;       // rel32
                constexpr uint8_t kCallIndirect = 0xFF;   // FF /2
                constexpr uint8_t kCqo = 0x99;            // REX.W 99
            }

            // A reference to a position that the file writer resolves after layout:
            // a rip-relative displacement in the code, pointing into a section or an import slot.
            enum class ReferenceKind : uint8_t
            {
                Section,
                Import,
                CodeLabel
            };

            struct Reference
            {
                uint32_t position = 0;                    // offset of the 32-bit displacement in the code
                ReferenceKind kind = ReferenceKind::Section;
                uint32_t index = 0;                       // section kind, or import slot
                uint32_t addend = 0;                      // offset inside the section
            };

            // A pending jump or call to a label. The displacement is patched once the layout is known.
            struct Branch
            {
                uint32_t position;   // offset of the displacement in the code
                uint32_t label;      // target label
                uint32_t owner;      // bytecode instruction that produced the branch
                bool near;           // rel32 when true, rel8 otherwise
            };

            // Where the first arguments travel, and how much space the caller reserves above them.
            struct CallingConvention
            {
                uint32_t shadow_space;
                std::array<Gpr, 4> arguments;
            };

            // System V AMD64 calling convention (Linux, BSD, macOS): no shadow space.
            inline CallingConvention SysV_Convention()
            {
                return CallingConvention{0, {Gpr::Rdi, Gpr::Rsi, Gpr::Rdx, Gpr::Rcx}};
            }
        }
    }
}

#endif
