#ifndef BYTEGEN_DIAGNOSTICS_HPP
#define BYTEGEN_DIAGNOSTICS_HPP

#include <string>
#include <vector>

namespace vysionc
{
    namespace bytegen
    {
        enum class GenSeverity
        {
            Error,
            Warning,
            Info
        };

        // Message produced by the bytecode generator.
        struct GenDiagnostic
        {
            GenSeverity severity = GenSeverity::Error;
            std::string message;
            int line = 0;
            int column = 0;
        };

        // Accumulates diagnostics during generation. Generation continues after an error
        // whenever possible, so that as many problems as possible are reported at once.
        class GenDiagnostics
        {
        public:
            void Error(const std::string& message, int line = 0, int column = 0);
            void Warning(const std::string& message, int line = 0, int column = 0);

            bool Has_Errors() const;
            const std::vector<GenDiagnostic>& All() const;
            void Clear();

        private:
            std::vector<GenDiagnostic> __Items;
        };
    }
}

#endif
