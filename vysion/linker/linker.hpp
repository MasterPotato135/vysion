#ifndef LINKER_LINKER_HPP
#define LINKER_LINKER_HPP

#include <bytegen/diagnostics.hpp>
#include <cstdint>
#include <linker/target.hpp>
#include <vector>

namespace vysionc
{
    namespace linker
    {
        // Produces a native executable for the target from a VYSN bytecode container.
        // New operating systems and architectures are added as new backends behind this call.
        bool Link(const std::vector<uint8_t>& bytecode, const Target& target, std::vector<uint8_t>& out,
                  bytegen::GenDiagnostics& diagnostics);
    }
}

#endif
