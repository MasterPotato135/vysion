#ifndef BUILTINS_SYSCALLS_HPP
#define BUILTINS_SYSCALLS_HPP

#include <gen/opcodes.hpp>
#include <cstddef>
#include <cstdint>
#include <string>

namespace vysionc
{
    namespace builtins
    {
        // Built-in namespace that exposes the syscalls: system.getpid(), system.debug_output(...).
        // It needs no import and is reserved in the global scope.
        constexpr const char* kSystemNamespace = "system";

        // Source-level types of syscall parameters and results.
        enum class Kind : uint8_t
        {
            Void,
            Int,        // int
            UInt,       // uint
            Long,       // long
            Boolean,    // boolean
            CharArray,  // char[]
            Pointer     // void*
        };

        struct Parameter
        {
            const char* name;   // name in the source-level signature
            Kind type;
            const char* reg;    // register that carries it: "max", "sax", "nax", or "flag" (abstract)
            bool is_mut;        // output register: the syscall modifies this argument (mut)
        };

        // The return value always comes from the max register; Kind::Void when there is none.
        struct Result
        {
            Kind type;
            bool is_promise = false;    // the syscall starts an asynchronous operation: result is promise<type>
        };

        struct Syscall
        {
            const char* name;       // name inside the namespace: system.<name>
            opcodes op;             // opcode emitted by the bytegen
            uint8_t count;          // number of arguments in use
            Parameter params[3];    // the documented syscalls use at most three registers
            Result result;
        };

        size_t Syscall_Count();
        const Syscall& Syscall_At(size_t index);

        // Looks up system.<name>. Returns nullptr when there is no such syscall.
        const Syscall* Find_Syscall(const std::string& name);

        // Name of the syscall for an opcode, or an empty string.
        const char* Name_Of(opcodes op);
    }
}

#endif
