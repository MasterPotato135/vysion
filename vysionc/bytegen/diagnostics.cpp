#include <bytegen/diagnostics.hpp>

namespace vysionc
{
    namespace bytegen
    {
        void GenDiagnostics::Error(const std::string& message, int line, int column)
        {
            __Items.push_back(GenDiagnostic{GenSeverity::Error, message, line, column});
        }

        void GenDiagnostics::Warning(const std::string& message, int line, int column)
        {
            __Items.push_back(GenDiagnostic{GenSeverity::Warning, message, line, column});
        }

        bool GenDiagnostics::Has_Errors() const
        {
            for (const GenDiagnostic& item : __Items)
            {
                if (item.severity == GenSeverity::Error)
                {
                    return true;
                }
            }
            return false;
        }

        const std::vector<GenDiagnostic>& GenDiagnostics::All() const
        {
            return __Items;
        }

        void GenDiagnostics::Clear()
        {
            __Items.clear();
        }
    }
}
