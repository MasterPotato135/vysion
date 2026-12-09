#include <bytegen/bytegen.hpp>
#include <bytegen/declarations.hpp>

namespace vysionc
{
    namespace bytegen
    {
        ByteGen::ByteGen(const Resolver& resolver, NameMangler::Mode mode) : __Context(resolver, mode)
        {
        }

        bool ByteGen::Generate(const nodes::Program& program)
        {
            __Binary.clear();

            DeclarationGen declarations(__Context);
            bool ok = declarations.Generate(program);

            // Labels are resolved before linking; linking applies the address relocations.
            if (!__Context.labels.Resolve(__Context.image.Get(SectionKind::Code), __Context.diagnostics))
            {
                ok = false;
            }
            if (!ok || __Context.diagnostics.Has_Errors())
            {
                return false;
            }
            return __Context.image.Link(__Binary, __Context.diagnostics) && !__Context.diagnostics.Has_Errors();
        }

        const GenDiagnostics& ByteGen::Diagnostics() const
        {
            return __Context.diagnostics;
        }

        const std::vector<uint8_t>& ByteGen::Binary() const
        {
            return __Binary;
        }

        Context::FloatStats ByteGen::Float_Stats() const
        {
            return __Context.float_stats;
        }
    }
}
