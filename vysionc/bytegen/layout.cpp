#include <bytegen/layout.hpp>
#include <sema/symbol.hpp>

namespace vysionc
{
    namespace bytegen
    {
        bool TypeLayout::Is_Void() const
        {
            return klass == ValueClass::Void;
        }

        bool TypeLayout::Is_Scalar() const
        {
            return klass == ValueClass::Integer || klass == ValueClass::Float || klass == ValueClass::Pointer;
        }

        TypeLayout Primitive_Layout(LexerIds id)
        {
            TypeLayout layout;
            layout.klass = ValueClass::Integer;

            switch (id)
            {
                case LexerIds::CHAR:    layout.size = 1; layout.align = 1; layout.is_signed = true;  break;
                case LexerIds::BYTE:    layout.size = 1; layout.align = 1; layout.is_signed = false; break;
                case LexerIds::BOOLEAN: layout.size = 1; layout.align = 1; layout.is_signed = false; break;
                case LexerIds::SHORT:   layout.size = 2; layout.align = 2; layout.is_signed = true;  break;
                case LexerIds::USHORT:  layout.size = 2; layout.align = 2; layout.is_signed = false; break;
                case LexerIds::INT:     layout.size = 4; layout.align = 4; layout.is_signed = true;  break;
                case LexerIds::UINT:    layout.size = 4; layout.align = 4; layout.is_signed = false; break;
                case LexerIds::LONG:    layout.size = 8; layout.align = 8; layout.is_signed = true;  break;
                case LexerIds::ULONG:   layout.size = 8; layout.align = 8; layout.is_signed = false; break;
                case LexerIds::FLOAT:
                    layout.size = 4; layout.align = 4; layout.is_signed = true; layout.klass = ValueClass::Float;
                    break;
                case LexerIds::DOUBLE:
                    layout.size = 8; layout.align = 8; layout.is_signed = true; layout.klass = ValueClass::Float;
                    break;
                case LexerIds::VOID:
                    layout.size = 0; layout.align = 1; layout.klass = ValueClass::Void;
                    break;
                default:
                    layout.size = 0; layout.align = 1; layout.klass = ValueClass::Aggregate;
                    break;
            }
            return layout;
        }

        TypeLayout Pointer_Layout()
        {
            TypeLayout layout;
            layout.size = 8;
            layout.align = 8;
            layout.is_signed = false;
            layout.klass = ValueClass::Pointer;
            return layout;
        }

        TypeLayout Layout_Of(const TypeInfo& type)
        {
            if (type.is_unknown)
            {
                TypeLayout unknown;
                unknown.klass = ValueClass::Aggregate;
                return unknown;
            }
            if (type.is_promise || type.is_generator || type.is_module)
            {
                return Pointer_Layout();
            }
            if (type.is_atomic && type.atomic_value)
            {
                return Layout_Of(*type.atomic_value);
            }
            if (type.is_tuple)
            {
                TypeLayout aggregate;
                aggregate.klass = ValueClass::Aggregate;
                return aggregate;
            }
            // References, arrays and class instances are 64-bit pointers.
            if (type.is_null || type.pointers > 0 || type.references > 0 || type.arrays > 0 || type.klass != nullptr)
            {
                return Pointer_Layout();
            }
            return Primitive_Layout(type.base);
        }

        bool Is_Managed_Instance(const TypeInfo& type)
{
    return type.klass != nullptr && !type.klass->is_static_class && type.pointers == 0 &&
           type.arrays == 0 && type.references == 0 && !type.is_unknown &&
           !type.is_promise && !type.is_generator;
}

bool Is_Managed_Char_Array(const TypeInfo& type)
        {
            return type.base == LexerIds::CHAR && type.arrays == 1 && type.pointers == 0 &&
                   type.references == 0 && !type.is_promise && !type.is_generator;
        }

        Reg Register_For_Layout(const TypeLayout& layout, Column column)
        {
            // Floats live in integer registers as their IEEE bit pattern (see reinterpret).
            if (!layout.Is_Scalar())
            {
                return Reg::None;
            }
            return Register_For_Size(column, layout.size, layout.is_signed);
        }
    }
}

