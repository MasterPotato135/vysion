#ifndef BYTEGEN_LABELS_HPP
#define BYTEGEN_LABELS_HPP

#include <bytegen/diagnostics.hpp>
#include <bytegen/sections.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace vysionc
{
    namespace bytegen
    {
        using LabelId = uint32_t;
        constexpr LabelId kInvalidLabel = 0xFFFFFFFFu;

        // Reference to a label inside the code section. The operand
        // (4 bytes, absolute offset) is filled in when the label is resolved.
        struct LabelFixup
        {
            uint32_t patch_offset = 0;
            LabelId label = kInvalidLabel;
        };

        class LabelTable
        {
        public:
            LabelId Create(const std::string& name = "");

            // Binds the label to a code offset. Returns false if it was already bound.
            bool Bind(LabelId label, uint32_t offset);

            bool Is_Bound(LabelId label) const;
            uint32_t Offset_Of(LabelId label) const;
            const std::string& Name_Of(LabelId label) const;
            size_t Count() const;

            void Add_Fixup(uint32_t patch_offset, LabelId label);

            // Writes the offsets of all references. Reports unbound labels.
            bool Resolve(Section& code, GenDiagnostics& diagnostics) const;

        private:
            struct Entry
            {
                std::string name;
                bool bound = false;
                uint32_t offset = 0;
            };

            std::vector<Entry> __Entries;
            std::vector<LabelFixup> __Fixups;
        };
    }
}

#endif
