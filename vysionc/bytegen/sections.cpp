#include <bytegen/sections.hpp>
#include <cstring>

namespace vysionc
{
    namespace bytegen
    {
        namespace
        {
            // Formato: "VYSN", versão u16, flags u8, entrada u32, número de seções u8,
            // tabela de seções (tipo, base, tamanho, elementos) e depois os dados.
            constexpr char kMagic[4] = {'V', 'Y', 'S', 'N'};
            constexpr uint16_t kVersion = 1;

            void Put_U8(std::vector<uint8_t>& out, uint8_t value)
            {
                out.push_back(value);
            }

            void Put_Le(std::vector<uint8_t>& out, uint64_t value, int bytes)
            {
                for (int i = 0; i < bytes; ++i)
                {
                    out.push_back(static_cast<uint8_t>((value >> (8 * i)) & 0xFF));
                }
            }

            std::vector<uint8_t> Build_Header(const std::array<Section, kSectionCount>& sections,
                                              const std::array<uint32_t, kSectionCount>& bases,
                                              bool has_entry, uint32_t entry)
            {
                std::vector<uint8_t> out;
                out.insert(out.end(), kMagic, kMagic + 4);
                Put_Le(out, kVersion, 2);
                Put_U8(out, has_entry ? 1 : 0);
                Put_Le(out, entry, 4);
                Put_U8(out, static_cast<uint8_t>(kSectionCount));

                for (size_t i = 0; i < kSectionCount; ++i)
                {
                    const Section& section = sections[i];
                    Put_U8(out, static_cast<uint8_t>(section.Kind()));
                    Put_Le(out, bases[i], 4);
                    Put_Le(out, section.Size(), 4);
                    Put_Le(out, section.Elements().size(), 4);
                    for (const Element& element : section.Elements())
                    {
                        Put_Le(out, element.offset, 4);
                        Put_Le(out, element.size, 4);
                        Put_Le(out, element.name.size(), 2);
                        out.insert(out.end(), element.name.begin(), element.name.end());
                    }
                }
                return out;
            }
        }

        Section::Section(SectionKind kind) : __Kind(kind)
        {
        }

        SectionKind Section::Kind() const
        {
            return __Kind;
        }

        uint32_t Section::Size() const
        {
            return static_cast<uint32_t>(__Bytes.size());
        }

        const std::vector<uint8_t>& Section::Bytes() const
        {
            return __Bytes;
        }

        const std::vector<Element>& Section::Elements() const
        {
            return __Elements;
        }

        std::vector<Relocation>& Section::Relocations()
        {
            return __Relocations;
        }

        const std::vector<Relocation>& Section::Relocations() const
        {
            return __Relocations;
        }

        uint32_t Section::Append_Raw(const std::vector<uint8_t>& bytes)
        {
            uint32_t offset = Size();
            __Bytes.insert(__Bytes.end(), bytes.begin(), bytes.end());
            return offset;
        }

        uint32_t Section::Append_Element(const std::vector<uint8_t>& bytes, const std::string& name)
        {
            uint32_t offset = Append_Raw(bytes);
            Add_Element(offset, static_cast<uint32_t>(bytes.size()), name);
            return offset;
        }

        void Section::Add_Element(uint32_t offset, uint32_t size, const std::string& name)
        {
            Element element;
            element.offset = offset;
            element.size = size;
            element.name = name;
            __Elements.push_back(element);
        }

        void Section::Align(uint32_t alignment)
        {
            if (alignment <= 1)
            {
                return;
            }
            while (Size() % alignment != 0)
            {
                __Bytes.push_back(0);
            }
        }

        void Section::Patch(uint32_t offset, const void* data, uint32_t size)
        {
            if (static_cast<uint64_t>(offset) + size > __Bytes.size())
            {
                return;
            }
            std::memcpy(__Bytes.data() + offset, data, size);
        }

        Image::Image()
            : __Sections{{Section(SectionKind::Code), Section(SectionKind::Data),
                          Section(SectionKind::ReadOnly), Section(SectionKind::Info)}}
        {
        }

        Section& Image::Get(SectionKind kind)
        {
            return __Sections[static_cast<size_t>(kind)];
        }

        const Section& Image::Get(SectionKind kind) const
        {
            return __Sections[static_cast<size_t>(kind)];
        }

        void Image::Set_Entry(uint32_t code_offset)
        {
            __Has_Entry = true;
            __Entry = code_offset;
        }

        bool Image::Has_Entry() const
        {
            return __Has_Entry;
        }

        uint32_t Image::Entry() const
        {
            return __Entry;
        }

        bool Image::Link(std::vector<uint8_t>& out, GenDiagnostics& diagnostics) const
        {
            // O cabeçalho tem tamanho fixo para uma mesma tabela, então é medido com bases zeradas
            // e reconstruído com os endereços reais.
            std::array<uint32_t, kSectionCount> bases{};
            std::vector<uint8_t> header = Build_Header(__Sections, bases, false, 0);
            uint32_t cursor = static_cast<uint32_t>(header.size());
            for (size_t i = 0; i < kSectionCount; ++i)
            {
                bases[i] = cursor;
                cursor += __Sections[i].Size();
            }

            uint32_t entry_address = __Has_Entry ? bases[static_cast<size_t>(SectionKind::Code)] + __Entry : 0;
            header = Build_Header(__Sections, bases, __Has_Entry, entry_address);

            // Cópia da seção de código com as relocações aplicadas.
            std::vector<uint8_t> code = __Sections[static_cast<size_t>(SectionKind::Code)].Bytes();
            for (const Relocation& relocation : __Sections[static_cast<size_t>(SectionKind::Code)].Relocations())
            {
                if (static_cast<uint64_t>(relocation.offset) + 8 > code.size())
                {
                    diagnostics.Error("relocação fora dos limites da seção de código");
                    return false;
                }
                uint64_t target = static_cast<uint64_t>(bases[static_cast<size_t>(relocation.target)]) + relocation.addend;
                for (int i = 0; i < 8; ++i)
                {
                    code[relocation.offset + i] = static_cast<uint8_t>((target >> (8 * i)) & 0xFF);
                }
            }

            out.clear();
            out.insert(out.end(), header.begin(), header.end());
            out.insert(out.end(), code.begin(), code.end());
            for (size_t i = 0; i < kSectionCount; ++i)
            {
                if (i == static_cast<size_t>(SectionKind::Code))
                {
                    continue;
                }
                const std::vector<uint8_t>& bytes = __Sections[i].Bytes();
                out.insert(out.end(), bytes.begin(), bytes.end());
            }
            return true;
        }
    }
}
