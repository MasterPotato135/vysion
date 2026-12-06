#include <bytegen/registers.hpp>

namespace vysionc
{
    namespace bytegen
    {
        namespace
        {
            constexpr char kColumnLetters[] = {'m', 's', 'n', 'b', 'o'};
            constexpr char kRowLetters[] = {'a', 'b', 'c', 'd'};
            constexpr uint32_t kRowBits[] = {64, 32, 16, 8};
            constexpr Column kArgumentColumns[] = {Column::Main, Column::Second, Column::Next, Column::Offset};
            constexpr uint32_t kArgumentCount = 4;
        }

        Reg Register_Of(Column column, Row row, Sign sign)
        {
            uint8_t code = static_cast<uint8_t>(column) * 8 + static_cast<uint8_t>(row) * 2 + static_cast<uint8_t>(sign);
            return static_cast<Reg>(code);
        }

        Reg Register_For_Size(Column column, uint32_t bytes, bool is_signed)
        {
            Row row;
            switch (bytes)
            {
                case 8: row = Row::A; break;
                case 4: row = Row::B; break;
                case 2: row = Row::C; break;
                case 1: row = Row::D; break;
                default: return Reg::None;
            }
            return Register_Of(column, row, is_signed ? Sign::Signed : Sign::Unsigned);
        }

        bool Is_Valid(Reg reg)
        {
            return reg == Reg::Flags || static_cast<uint8_t>(reg) < kGeneralRegisterCount;
        }

        Column Column_Of(Reg reg)
        {
            return static_cast<Column>(static_cast<uint8_t>(reg) / 8);
        }

        Row Row_Of(Reg reg)
        {
            return static_cast<Row>((static_cast<uint8_t>(reg) % 8) / 2);
        }

        Sign Sign_Of(Reg reg)
        {
            return static_cast<Sign>(static_cast<uint8_t>(reg) % 2);
        }

        uint32_t Bits_Of(Reg reg)
        {
            return kRowBits[static_cast<uint8_t>(Row_Of(reg))];
        }

        uint32_t Bytes_Of(Reg reg)
        {
            return Bits_Of(reg) / 8;
        }

        bool Is_Signed(Reg reg)
        {
            return Sign_Of(reg) == Sign::Signed;
        }

        std::string Name_Of(Reg reg)
        {
            if (reg == Reg::Flags)
            {
                return "flag";
            }
            if (!Is_Valid(reg) || reg == Reg::None)
            {
                return "";
            }

            std::string name;
            name += kColumnLetters[static_cast<uint8_t>(Column_Of(reg))];
            name += kRowLetters[static_cast<uint8_t>(Row_Of(reg))];
            name += Is_Signed(reg) ? 'w' : 'x';
            return name;
        }

        bool Parse_Register(const std::string& name, Reg& out)
        {
            if (name == "flag")
            {
                out = Reg::Flags;
                return true;
            }
            if (name.size() != 3)
            {
                return false;
            }

            int column = -1;
            int row = -1;
            for (int i = 0; i < 5; ++i)
            {
                if (kColumnLetters[i] == name[0])
                {
                    column = i;
                }
            }
            for (int i = 0; i < 4; ++i)
            {
                if (kRowLetters[i] == name[1])
                {
                    row = i;
                }
            }
            if (column < 0 || row < 0 || (name[2] != 'x' && name[2] != 'w'))
            {
                return false;
            }

            out = Register_Of(static_cast<Column>(column), static_cast<Row>(row),
                              name[2] == 'w' ? Sign::Signed : Sign::Unsigned);
            return true;
        }

        Reg Argument_Register(uint32_t index)
        {
            if (index >= kArgumentCount)
            {
                return Reg::None;
            }
            return Register_Of(kArgumentColumns[index], Row::A, Sign::Unsigned);
        }

        Reg Return_Register(uint32_t bytes, bool is_signed)
        {
            return Register_For_Size(Column::Main, bytes, is_signed);
        }
    }
}
