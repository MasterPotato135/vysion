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
        // Registradores temporários das expressões. Pool: second, next, offset.
        // main é reservado para retornos e base para o quadro de pilha.
        class TempRegisters
        {
        public:
            TempRegisters();

            std::optional<Reg> Acquire(uint32_t bytes, bool is_signed);
            void Release(Reg reg);
            void Release_All();

            // Marca um registrador específico como ocupado. Falso se a coluna já está em uso.
            bool Reserve(Reg reg);

            bool Is_Live(Reg reg) const;
            const std::vector<Reg>& Live() const;
            size_t Capacity() const;

        private:
            std::vector<Reg> __Live;
        };

        // Quadro de pilha de uma função. Blocos encerrados devolvem seus slots
        // com Restore; o tamanho final é a marca d'água máxima.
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
