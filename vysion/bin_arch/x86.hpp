#ifndef BIN_ARCH_X86_HPP
#define BIN_ARCH_X86_HPP

#include <array>
#include <cstdint>

namespace vysionc
{
    namespace linker
    {
        namespace x64
        {
            enum class Gpr : uint8_t
            {
                Rax = 0,
                Rcx,
                Rdx,
                Rbx,
                Rsp,
                Rbp,
                Rsi,
                Rdi,
                R8,
                R9,
                R10,
                R11,
                R12,
                R13,
                R14,
                R15
            };

            // Values are the low nibble of the Jcc and SETcc opcodes.
            enum class Condition : uint8_t
            {
                Below = 0x2,
                AboveEqual = 0x3,
                Equal = 0x4,
                NotEqual = 0x5,
                BelowEqual = 0x6,
                Above = 0x7,
                Less = 0xC,
                GreaterEqual = 0xD,
                LessEqual = 0xE,
                Greater = 0xF
            };

            // Flipping the lowest bit of the condition code inverts the test.
            inline Condition Negate(Condition condition)
            {
                return static_cast<Condition>(static_cast<uint8_t>(condition) ^ 1);
            }

            enum class ReferenceKind : uint8_t
            {
                Section,
                Import
            };

            // Rip-relative displacement. It is always the last field of its instruction,
            // so the target is measured from position + 4.
            struct Reference
            {
                uint32_t position = 0;
                ReferenceKind kind = ReferenceKind::Section;
                uint32_t index = 0;
                uint32_t addend = 0;
            };

            // Label branch. Short branches use a signed 8-bit displacement.
            struct Branch
            {
                uint32_t position = 0;
                uint32_t label = 0;
                uint32_t owner = 0;
                bool near = false;
            };

            // Opcode pair: the 8-bit form and the form used for 16, 32 and 64-bit operands.
            struct Encoding
            {
                uint16_t byte_form;
                uint16_t wide_form;
            };

            namespace encoding
            {
                constexpr Encoding kMovStore{0x88, 0x89};    // mov r/m, r
                constexpr Encoding kMovLoad{0x8A, 0x8B};     // mov r, r/m
                constexpr Encoding kMovRegReg{0x89, 0x89};   // mov r/m, r, always wide
                constexpr Encoding kLea{0x8D, 0x8D};         // lea r, m
                constexpr Encoding kTest{0x84, 0x85};        // test r/m, r
                constexpr Encoding kCmp{0x38, 0x39};         // cmp r/m, r
                constexpr Encoding kAdd{0x00, 0x01};         // add r/m, r
                constexpr Encoding kOr{0x08, 0x09};          // or r/m, r
                constexpr Encoding kAnd{0x20, 0x21};         // and r/m, r
                constexpr Encoding kSub{0x28, 0x29};         // sub r/m, r
                constexpr Encoding kXor{0x30, 0x31};         // xor r/m, r
                constexpr Encoding kImul{0x0FAF, 0x0FAF};    // imul r, r/m
                constexpr Encoding kGroupUnary{0xF6, 0xF7};  // neg, not, mul, div, idiv
                constexpr Encoding kGroupIncDec{0xFE, 0xFF}; // inc, dec
                constexpr Encoding kGroupShift{0xD2, 0xD3};  // shifts by cl
                constexpr Encoding kMovsxd{0x63, 0x63};      // movsxd r64, r/m32
                constexpr Encoding kMovzxByte{0x0FB6, 0x0FB6};
                constexpr Encoding kMovzxWord{0x0FB7, 0x0FB7};
                constexpr Encoding kMovsxByte{0x0FBE, 0x0FBE};
                constexpr Encoding kMovsxWord{0x0FBF, 0x0FBF};
            }

            // Reg field of the ModRM byte when it selects an operation instead of a register.
            namespace extension
            {
                constexpr uint8_t kAdd = 0;
                constexpr uint8_t kOr = 1;
                constexpr uint8_t kAnd = 4;
                constexpr uint8_t kSub = 5;
                constexpr uint8_t kXor = 6;
                constexpr uint8_t kCmp = 7;

                constexpr uint8_t kNot = 2;
                constexpr uint8_t kNeg = 3;
                constexpr uint8_t kMul = 4;
                constexpr uint8_t kDiv = 6;
                constexpr uint8_t kIdiv = 7;

                constexpr uint8_t kIncrement = 0;

                constexpr uint8_t kShiftLeft = 4;
                constexpr uint8_t kShiftRight = 5;
                constexpr uint8_t kShiftArithmeticRight = 7;

                constexpr uint8_t kCallIndirect = 2;
            }

            namespace bytes
            {
                constexpr uint8_t kOperandSizePrefix = 0x66;
                constexpr uint8_t kRexBase = 0x40;
                constexpr uint8_t kRexW = 0x08;
                constexpr uint8_t kRexR = 0x04;
                constexpr uint8_t kRexB = 0x01;
                constexpr uint8_t kExtendedRegisterBit = 0x08; // selects r8 to r15 in a ModRM field
                constexpr uint8_t kRexWithB = 0x41; // REX.B alone, used for push and pop of r8 to r15
                constexpr uint8_t kRegisterDirect = 0xC0;  // ModRM mod = 11
                constexpr uint8_t kRbpDisp32 = 0x85;       // ModRM mod = 10, rm = rbp
                constexpr uint8_t kRipRelative = 0x05;     // ModRM mod = 00, rm = 101
                constexpr uint8_t kCallRipRelative = 0x15; // ModRM of call [rip + disp32]

                constexpr uint8_t kCallNear = 0xE8;
                constexpr uint8_t kJumpNear = 0xE9;
                constexpr uint8_t kJumpShort = 0xEB;
                constexpr uint8_t kJccShortBase = 0x70;
                constexpr uint8_t kTwoByteEscape = 0x0F;
                constexpr uint8_t kJccNearBase = 0x80;
                constexpr uint8_t kSetccBase = 0x90;
                constexpr uint8_t kPushBase = 0x50;
                constexpr uint8_t kPopBase = 0x58;
                constexpr uint8_t kMovImmBase = 0xB8;
                constexpr uint8_t kMovImmSignExtended = 0xC7;
                constexpr uint8_t kArithImm8 = 0x83;
                constexpr uint8_t kArithImm32 = 0x81;
                constexpr uint8_t kCallIndirect = 0xFF;
                constexpr uint8_t kCqo = 0x99;
                constexpr uint8_t kRexWCqo = 0x48;
                constexpr uint8_t kLeave = 0xC9;
                constexpr uint8_t kRet = 0xC3;
            }

            // Argument registers and shadow space required by a target ABI.
            struct CallingConvention
            {
                std::array<Gpr, 4> arguments;
                uint32_t shadow_space = 0;
            };
        }
    }
}

#endif
