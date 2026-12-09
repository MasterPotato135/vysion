#ifndef BYTEGEN_HPP
#define BYTEGEN_HPP

#include <ast/nodes.hpp>
#include <bytegen/context.hpp>
#include <bytegen/diagnostics.hpp>
#include <bytegen/name_mangler.hpp>
#include <cstdint>
#include <sema/resolver.hpp>
#include <vector>

namespace vysionc
{
    namespace bytegen
    {
        // Entry point of the bytecode generator.
        //
        // Usage: ByteGen gen(resolver); if (gen.Generate(program)) { gen.Binary(); }
        // The resolver must be the same one used by semantic analysis.
        class ByteGen
        {
        public:
            explicit ByteGen(const Resolver& resolver, NameMangler::Mode mode = NameMangler::Mode::Mangled);

            bool Generate(const nodes::Program& program);

            const GenDiagnostics& Diagnostics() const;
            const std::vector<uint8_t>& Binary() const;

            // Float policy cost: domain transfers and IEEE operations emitted by the last Generate.
            Context::FloatStats Float_Stats() const;

        private:
            Context __Context;
            std::vector<uint8_t> __Binary;
        };
    }
}

#endif
