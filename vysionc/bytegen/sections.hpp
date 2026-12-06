#ifndef BYTEGEN_SECTIONS_HPP
#define BYTEGEN_SECTIONS_HPP

#include <array>
#include <bytegen/diagnostics.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace vysionc
{
    namespace bytegen
    {
        // .text: instruções (implícita na especificação); .data: globais e static;
        // .ro: constantes e strings; .t: informações de compilação e linkagem.
        enum class SectionKind : uint8_t
        {
            Code = 0,
            Data = 1,
            ReadOnly = 2,
            Info = 3
        };

        constexpr size_t kSectionCount = 4;

        // Não existe opcode de fim: cada elemento é registrado com seu tamanho,
        // e o leitor avança elemento a elemento pela tabela.
        struct Element
        {
            uint32_t offset = 0;
            uint32_t size = 0;
            std::string name;
        };

        // Endereço de 64 bits dentro da seção de código, resolvido no link.
        // O valor final é base(target) + addend.
        struct Relocation
        {
            uint32_t offset = 0;
            SectionKind target = SectionKind::Data;
            uint32_t addend = 0;
        };

        class Section
        {
        public:
            explicit Section(SectionKind kind);

            SectionKind Kind() const;
            uint32_t Size() const;
            const std::vector<uint8_t>& Bytes() const;
            const std::vector<Element>& Elements() const;
            std::vector<Relocation>& Relocations();
            const std::vector<Relocation>& Relocations() const;

            // Acrescenta bytes sem registrar elemento. Retorna o offset inicial.
            uint32_t Append_Raw(const std::vector<uint8_t>& bytes);

            // Acrescenta bytes e registra um elemento. Retorna o offset inicial.
            uint32_t Append_Element(const std::vector<uint8_t>& bytes, const std::string& name = "");

            // Registra um elemento já escrito com Append_Raw.
            void Add_Element(uint32_t offset, uint32_t size, const std::string& name = "");

            void Align(uint32_t alignment);
            void Patch(uint32_t offset, const void* data, uint32_t size);

        private:
            SectionKind __Kind;
            std::vector<uint8_t> __Bytes;
            std::vector<Element> __Elements;
            std::vector<Relocation> __Relocations;
        };

        // Imagem completa do módulo. Link() gera o binário com cabeçalho,
        // tabela de seções e relocações aplicadas.
        class Image
        {
        public:
            Image();

            Section& Get(SectionKind kind);
            const Section& Get(SectionKind kind) const;

            void Set_Entry(uint32_t code_offset);
            bool Has_Entry() const;
            uint32_t Entry() const;

            bool Link(std::vector<uint8_t>& out, GenDiagnostics& diagnostics) const;

        private:
            std::array<Section, kSectionCount> __Sections;
            bool __Has_Entry = false;
            uint32_t __Entry = 0;
        };
    }
}

#endif
