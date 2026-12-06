#ifndef BYTEGEN_LAYOUT_HPP
#define BYTEGEN_LAYOUT_HPP

#include <bytegen/registers.hpp>
#include <cstdint>
#include <sema/type_checker.hpp>

namespace vysionc
{
    namespace bytegen
    {
        enum class ValueClass : uint8_t
        {
            Void,
            Integer,
            Float,
            Pointer,
            Aggregate
        };

        // Tamanho, alinhamento e classe de um tipo na máquina alvo.
        // Referências e arrays são ponteiros de 64 bits para heap ou rodata.
        struct TypeLayout
        {
            uint32_t size = 0;
            uint32_t align = 0;
            bool is_signed = false;
            ValueClass klass = ValueClass::Integer;

            bool Is_Void() const;
            bool Is_Scalar() const;
        };

        // Tamanhos adotados: char/byte 8 bits, short/ushort 16, int/uint/float 32,
        // long/ulong/double 64, boolean 8. Ajuste aqui se a especificação mudar.
        TypeLayout Primitive_Layout(LexerIds id);
        TypeLayout Pointer_Layout();
        TypeLayout Layout_Of(const TypeInfo& type);

        // Registrador que comporta o layout, ou None quando o tipo não cabe em registrador.
        Reg Register_For_Layout(const TypeLayout& layout, Column column);
    }
}

#endif
