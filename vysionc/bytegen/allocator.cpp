#include <bytegen/allocator.hpp>

namespace vysionc
{
    namespace bytegen
    {
        namespace
        {
            // Colunas livres para temporários. main (retorno) e base (quadro) ficam fora do pool.
            constexpr Column kPool[] = {Column::Second, Column::Next, Column::Offset};

            bool In_Pool(Column column)
            {
                for (Column candidate : kPool)
                {
                    if (candidate == column)
                    {
                        return true;
                    }
                }
                return false;
            }
        }

        TempRegisters::TempRegisters() = default;

        std::optional<Reg> TempRegisters::Acquire(uint32_t bytes, bool is_signed)
        {
            for (Column column : kPool)
            {
                if (Is_Live(Register_Of(column, Row::A, Sign::Unsigned)))
                {
                    continue;
                }
                Reg reg = Register_For_Size(column, bytes, is_signed);
                if (reg == Reg::None)
                {
                    return std::nullopt;
                }
                __Live.push_back(reg);
                return reg;
            }
            return std::nullopt;
        }

        bool TempRegisters::Reserve(Reg reg)
        {
            if (!In_Pool(Column_Of(reg)) || Is_Live(reg))
            {
                return false;
            }
            __Live.push_back(reg);
            return true;
        }

        void TempRegisters::Release(Reg reg)
        {
            // Libera pela coluna: o mesmo registrador físico pode ser referenciado com outra largura.
            for (auto it = __Live.begin(); it != __Live.end(); ++it)
            {
                if (Column_Of(*it) == Column_Of(reg))
                {
                    __Live.erase(it);
                    return;
                }
            }
        }

        void TempRegisters::Release_All()
        {
            __Live.clear();
        }

        bool TempRegisters::Is_Live(Reg reg) const
        {
            for (Reg live : __Live)
            {
                if (Column_Of(live) == Column_Of(reg))
                {
                    return true;
                }
            }
            return false;
        }

        const std::vector<Reg>& TempRegisters::Live() const
        {
            return __Live;
        }

        size_t TempRegisters::Capacity() const
        {
            return sizeof(kPool) / sizeof(kPool[0]);
        }

        FrameAllocator::FrameAllocator() = default;

        uint32_t FrameAllocator::Allocate(uint32_t size, uint32_t align)
        {
            if (align == 0)
            {
                align = 1;
            }
            uint32_t aligned = ((__Top + align - 1) / align) * align;
            __Top = aligned + size;
            if (__Top > __High)
            {
                __High = __Top;
            }
            return aligned;
        }

        uint32_t FrameAllocator::Mark() const
        {
            return __Top;
        }

        void FrameAllocator::Restore(uint32_t mark)
        {
            __Top = mark;
        }

        uint32_t FrameAllocator::Frame_Size() const
        {
            return __High;
        }
    }
}
