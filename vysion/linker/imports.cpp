#include <linker/imports.hpp>

namespace vysionc
{
    namespace linker
    {
        uint32_t ImportTable::Add(const SystemCall& call)
        {
            for (uint32_t slot = 0; slot < __Entries.size(); ++slot)
            {
                if (__Entries[slot].library == call.library && __Entries[slot].function == call.function)
                {
                    return slot;
                }
            }
            __Entries.push_back(ImportEntry{call.library, call.function});
            return static_cast<uint32_t>(__Entries.size() - 1);
        }

        const std::vector<ImportEntry>& ImportTable::Entries() const
        {
            return __Entries;
        }
    }
}
