#ifndef BYTEGEN_REGISTERS_HPP
#define BYTEGEN_REGISTERS_HPP

#include <cstdint>
#include <string>

namespace vysionc
{
    namespace bytegen
    {
        // Colunas do banco de registradores: main(M), second(s), next(n), base(b), offset(o).
        enum class Column : uint8_t
        {
            Main = 0,
            Second = 1,
            Next = 2,
            Base = 3,
            Offset = 4
        };

        // Linhas (largura): a = 64 bits, b = 32 bits, c = 16 bits, d = 8 bits.
        enum class Row : uint8_t
        {
            A = 0,
            B = 1,
            C = 2,
            D = 3
        };

        // Sufixo do nome: x = sem sinal, w = com sinal.
        enum class Sign : uint8_t
        {
            Unsigned = 0,
            Signed = 1
        };

        // Codificação: columna * 8 + linha * 2 + sinal, para os 40 registradores de uso geral.
        // Flags é o registrador de flags; None indica ausência de registrador.
        enum class Reg : uint8_t
        {
            None = 0xFF,
            Flags = 40
        };

        constexpr uint8_t kGeneralRegisterCount = 40;

        Reg Register_Of(Column column, Row row, Sign sign);

        // Escolhe a linha pelo tamanho em bytes (8, 4, 2 ou 1). Retorna None se não existir.
        Reg Register_For_Size(Column column, uint32_t bytes, bool is_signed);

        bool Is_Valid(Reg reg);
        Column Column_Of(Reg reg);
        Row Row_Of(Reg reg);
        Sign Sign_Of(Reg reg);
        uint32_t Bits_Of(Reg reg);
        uint32_t Bytes_Of(Reg reg);
        bool Is_Signed(Reg reg);

        // Nome textual: coluna + linha + sinal (ex.: "max", "maw", "sax"), ou "flag".
        std::string Name_Of(Reg reg);
        bool Parse_Register(const std::string& name, Reg& out);

        // Convenção de syscalls: argumento i vai para main, second, next ou offset (64 bits).
        // O registrador base é reservado para o quadro de pilha (enter/leave).
        Reg Argument_Register(uint32_t index);

        // Registrador de retorno de funções: sempre a coluna main.
        Reg Return_Register(uint32_t bytes, bool is_signed);
    }
}

#endif
