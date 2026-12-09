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
            for(const Context::PendingExport& exported : __Context.exports)
            {
                uint32_t offset = exported.section == SectionKind::Code
                                      ? __Context.labels.Offset_Of(exported.label)
                                      : exported.offset;
                if(exported.section == SectionKind::Code && !__Context.labels.Is_Bound(exported.label))
                {
                    __Context.Error("rótulo de exportação não ligado: " + exported.name);
                    ok = false;
                    continue;
                }
                std::vector<uint8_t> bytes(4);
                for(uint32_t i = 0; i < 4; ++i)
                    bytes[i] = static_cast<uint8_t>((offset >> (i * 8)) & 0xFF);
                const std::string kind = exported.section == SectionKind::Code ? "export:code:" : "export:data:";
                __Context.image.Get(SectionKind::Info).Append_Element(bytes, kind + exported.name);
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
