#ifndef LINKER_WINDOWS_SYSCALLS_HPP
#define LINKER_WINDOWS_SYSCALLS_HPP

#include <gen/opcodes.hpp>
#include <linker/arch/x86_64/lowering.hpp>
#include <linker/imports.hpp>

namespace vysionc
{
    namespace linker
    {
        namespace windows
        {
            // Maps a system opcode to the kernel32 function with the same meaning.
            bool Resolve_Call(opcodes op, SystemCall& out);

        }
    }
}

#endif
