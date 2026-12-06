#ifndef LINKER_IMPORTS_HPP
#define LINKER_IMPORTS_HPP

#include <cstdint>
#include <gen/opcodes.hpp>
#include <string>
#include <vector>

namespace vysionc
{
    namespace linker
    {
        // Host function that implements a system opcode on the target operating system.
        struct SystemCall
        {
            const char* library = "";
            const char* function = "";
            uint32_t arity = 0;
        };

        // Returns false when the target has no equivalent for the opcode.
        using SystemCallResolver = bool (*)(opcodes op, SystemCall& out);

        struct ImportEntry
        {
            std::string library;
            std::string function;
        };

        // Host functions the executable needs. Each function has a stable slot index.
        class ImportTable
        {
        public:
            uint32_t Add(const SystemCall& call);
            const std::vector<ImportEntry>& Entries() const;

        private:
            std::vector<ImportEntry> __Entries;
        };
    }
}

#endif
