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

        // Size, alignment and class of a type on the target machine.
        // References and arrays are 64-bit pointers to heap or rodata.
        struct TypeLayout
        {
            uint32_t size = 0;
            uint32_t align = 0;
            bool is_signed = false;
            ValueClass klass = ValueClass::Integer;

            bool Is_Void() const;
            bool Is_Scalar() const;
        };

        // Adopted sizes: char/byte 8 bits, short/ushort 16, int/uint/float 32,
        // long/ulong/double 64, boolean 8. Adjust here if the specification changes.
        TypeLayout Primitive_Layout(LexerIds id);
        TypeLayout Pointer_Layout();
        TypeLayout Layout_Of(const TypeInfo& type);
        bool Is_Managed_Char_Array(const TypeInfo& type);
        // A class instance held by a managed reference (not a pointer, array or reference).
        bool Is_Managed_Instance(const TypeInfo& type);

        // Register that fits the layout, or None when the type does not fit in a register.
        Reg Register_For_Layout(const TypeLayout& layout, Column column);
    }
}

#endif
