#ifndef BYTEGEN_REGISTERS_HPP
#define BYTEGEN_REGISTERS_HPP

#include <cstdint>
#include <string>

namespace vysionc
{
    namespace bytegen
    {
        // Register file columns: main(M), second(s), next(n), base(b), offset(o).
        enum class Column : uint8_t
        {
            Main = 0,
            Second = 1,
            Next = 2,
            Base = 3,
            Offset = 4
        };

        // Rows (width): a = 64 bits, b = 32 bits, c = 16 bits, d = 8 bits.
        enum class Row : uint8_t
        {
            A = 0,
            B = 1,
            C = 2,
            D = 3
        };

        // Name suffix: x = unsigned, w = signed.
        enum class Sign : uint8_t
        {
            Unsigned = 0,
            Signed = 1
        };

        // Encoding: column * 8 + row * 2 + sign, for the 40 general-purpose registers.
        // Flags is the flags register; None means no register.
        enum class Reg : uint8_t
        {
            None = 0xFF,
            Flags = 40
        };

        constexpr uint8_t kGeneralRegisterCount = 40;

        Reg Register_Of(Column column, Row row, Sign sign);

        // Selects the row by size in bytes (8, 4, 2 or 1). Returns None if none exists.
        Reg Register_For_Size(Column column, uint32_t bytes, bool is_signed);

        bool Is_Valid(Reg reg);
        Column Column_Of(Reg reg);
        Row Row_Of(Reg reg);
        Sign Sign_Of(Reg reg);
        uint32_t Bits_Of(Reg reg);
        uint32_t Bytes_Of(Reg reg);
        bool Is_Signed(Reg reg);

        // Textual name: column + row + sign (e.g. "max", "maw", "sax"), or "flag".
        std::string Name_Of(Reg reg);
        bool Parse_Register(const std::string& name, Reg& out);

        // Syscall convention: argument i goes to main, second, next or offset (64 bits).
        // The base register is reserved for the stack frame (enter/leave).
        Reg Argument_Register(uint32_t index);

        // Function return register: always the main column.
        Reg Return_Register(uint32_t bytes, bool is_signed);
    }
}

#endif
