#ifndef BYTEGEN_NAME_MANGLER_HPP
#define BYTEGEN_NAME_MANGLER_HPP

#include <cstddef>
#include <string>
#include <vector>

namespace vysionc
{
    namespace bytegen
    {
        // Modo Mangled: nomes únicos para o bytecode genérico.
        // Modo KeepNames: nomes preservados, usado em módulos .vms
        // (a especificação exige que os nomes de variáveis e funções continuem os mesmos).
        class NameMangler
        {
        public:
            enum class Mode
            {
                Mangled,
                KeepNames
            };

            explicit NameMangler(Mode mode = Mode::Mangled);

            Mode Current_Mode() const;

            std::string Function(const std::vector<std::string>& scope, const std::string& name, size_t arity) const;
            std::string Variable(const std::vector<std::string>& scope, const std::string& name) const;
            std::string Class(const std::vector<std::string>& scope, const std::string& name) const;

            static std::string Join(const std::vector<std::string>& parts, const std::string& separator);

        private:
            std::string Encode(const std::vector<std::string>& scope, const std::string& name, char kind) const;

            Mode __Mode;
        };
    }
}

#endif
