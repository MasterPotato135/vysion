#include <bytegen/name_mangler.hpp>

namespace vysionc
{
    namespace bytegen
    {
        NameMangler::NameMangler(Mode mode) : __Mode(mode)
        {
        }

        NameMangler::Mode NameMangler::Current_Mode() const
        {
            return __Mode;
        }

        std::string NameMangler::Function(const std::vector<std::string>& scope, const std::string& name,
                                          size_t arity) const
        {
            if (__Mode == Mode::KeepNames)
            {
                return name;
            }
            return Encode(scope, name, 'F') + "A" + std::to_string(arity);
        }

        std::string NameMangler::Variable(const std::vector<std::string>& scope, const std::string& name) const
        {
            if (__Mode == Mode::KeepNames)
            {
                return name;
            }
            return Encode(scope, name, 'G');
        }

        std::string NameMangler::Class(const std::vector<std::string>& scope, const std::string& name) const
        {
            if (__Mode == Mode::KeepNames)
            {
                return name;
            }
            return Encode(scope, name, 'C');
        }

        std::string NameMangler::Join(const std::vector<std::string>& parts, const std::string& separator)
        {
            std::string out;
            for (size_t i = 0; i < parts.size(); ++i)
            {
                if (i > 0)
                {
                    out += separator;
                }
                out += parts[i];
            }
            return out;
        }

        // Formato: _V <tipo> (<tamanho><texto>)* E. Ex.: _VFA3 ... E.
        std::string NameMangler::Encode(const std::vector<std::string>& scope, const std::string& name, char kind) const
        {
            std::string out = "_V";
            out += kind;
            std::vector<std::string> parts = scope;
            parts.push_back(name);
            for (const std::string& part : parts)
            {
                out += std::to_string(part.size());
                out += part;
            }
            out += 'E';
            return out;
        }
    }
}
