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

        // Mensagem produzida pelo gerador de bytecode.
        struct GenDiagnostic
        {
            GenSeverity severity = GenSeverity::Error;
            std::string message;
            int line = 0;
            int column = 0;
        };

        // Acumula diagnósticos durante a geração. A geração continua após um erro
        // sempre que possível, para reportar o máximo de problemas de uma vez.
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
