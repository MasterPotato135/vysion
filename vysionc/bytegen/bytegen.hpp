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
        // Ponto de entrada do gerador de bytecode.
        //
        // Uso: ByteGen gen(resolver); if (gen.Generate(program)) { gen.Binary(); }
        // O resolver deve ser o mesmo usado pela análise semântica.
        class ByteGen
        {
        public:
            explicit ByteGen(const Resolver& resolver, NameMangler::Mode mode = NameMangler::Mode::Mangled);

            bool Generate(const nodes::Program& program);

            const GenDiagnostics& Diagnostics() const;
            const std::vector<uint8_t>& Binary() const;

        private:
            Context __Context;
            std::vector<uint8_t> __Binary;
        };
    }
}

#endif
