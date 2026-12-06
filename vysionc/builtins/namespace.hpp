#ifndef BUILTINS_NAMESPACE_HPP
#define BUILTINS_NAMESPACE_HPP

#include <sema/scope.hpp>

namespace vysionc
{
    namespace builtins
    {
        // Declares the built-in `system` namespace in the global scope. Its body receives one
        // function symbol per syscall, so calls such as system.getpid() are checked by SEMA like
        // any other call, and the bytegen dispatches them to the syscall (Symbol::builtin).
        void Declare_System_Namespace(Scope& global, Scope& body);
    }
}

#endif
