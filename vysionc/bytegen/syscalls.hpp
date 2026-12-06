#ifndef BYTEGEN_SYSCALLS_HPP
#define BYTEGEN_SYSCALLS_HPP

#include <gen/opcodes.hpp>
#include <string>
#include <vector>

namespace vysionc
{
    namespace bytegen
    {
        // Resolve o caminho sys.<nome> para o opcode de syscall (sys_<nome> em gen/opcodes.hpp).
        bool Lookup_Syscall(const std::vector<std::string>& path, opcodes& out);
        bool Is_Syscall_Path(const std::vector<std::string>& path);
        const char* Syscall_Name(opcodes op);
    }
}

#endif
