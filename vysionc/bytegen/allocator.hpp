#ifndef BYTEGEN_ALLOCATOR_HPP
#define BYTEGEN_ALLOCATOR_HPP

#include <bytegen/registers.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace vysionc
{
    namespace bytegen
    {
        // Temporary registers for expressions. Pool: second, next, offset.
        // main is reserved for return values and base for the stack frame.
        class TempRegisters
        {
        public:
            TempRegisters();

            std::optional<Reg> Acquire(uint32_t bytes, bool is_signed);
            void Release(Reg reg);
            void Release_All();

            // Marks a specific register as in use. False if its column is already in use.
            bool Reserve(Reg reg);

            bool Is_Live(Reg reg) const;
            const std::vector<Reg>& Live() const;
            size_t Capacity() const;

        private:
            std::vector<Reg> __Live;
        };

        // Stack frame of a function. Closed blocks return their slots
        // via Restore; the final size is the high-water mark.
        class FrameAllocator
        {
        public:
            FrameAllocator();

            uint32_t Allocate(uint32_t size, uint32_t align);
            uint32_t Mark() const;
            void Restore(uint32_t mark);
            uint32_t Frame_Size() const;

        private:
            uint32_t __Top = 0;
            uint32_t __High = 0;
        };
    }
}

#endif
