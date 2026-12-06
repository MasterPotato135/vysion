#include <bytegen/labels.hpp>

namespace vysionc
{
    namespace bytegen
    {
        LabelId LabelTable::Create(const std::string& name)
        {
            Entry entry;
            entry.name = name;
            __Entries.push_back(entry);
            return static_cast<LabelId>(__Entries.size() - 1);
        }

        bool LabelTable::Bind(LabelId label, uint32_t offset)
        {
            if (label >= __Entries.size() || __Entries[label].bound)
            {
                return false;
            }
            __Entries[label].bound = true;
            __Entries[label].offset = offset;
            return true;
        }

        bool LabelTable::Is_Bound(LabelId label) const
        {
            return label < __Entries.size() && __Entries[label].bound;
        }

        uint32_t LabelTable::Offset_Of(LabelId label) const
        {
            return Is_Bound(label) ? __Entries[label].offset : 0;
        }

        const std::string& LabelTable::Name_Of(LabelId label) const
        {
            static const std::string kEmpty;
            return label < __Entries.size() ? __Entries[label].name : kEmpty;
        }

        size_t LabelTable::Count() const
        {
            return __Entries.size();
        }

        void LabelTable::Add_Fixup(uint32_t patch_offset, LabelId label)
        {
            LabelFixup fixup;
            fixup.patch_offset = patch_offset;
            fixup.label = label;
            __Fixups.push_back(fixup);
        }

        bool LabelTable::Resolve(Section& code, GenDiagnostics& diagnostics) const
        {
            bool ok = true;
            for (const LabelFixup& fixup : __Fixups)
            {
                if (!Is_Bound(fixup.label))
                {
                    diagnostics.Error("label não ligada: " + Name_Of(fixup.label));
                    ok = false;
                    continue;
                }
                uint32_t target = Offset_Of(fixup.label);
                code.Patch(fixup.patch_offset, &target, sizeof(target));
            }
            return ok;
        }
    }
}
