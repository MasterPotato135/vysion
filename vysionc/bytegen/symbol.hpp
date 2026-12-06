#ifndef BYTEGEN_SYMBOL_HPP
#define BYTEGEN_SYMBOL_HPP

#include <bytegen/labels.hpp>
#include <bytegen/layout.hpp>
#include <cstdint>
#include <memory>
#include <sema/symbol.hpp>
#include <string>
#include <unordered_map>
#include <vector>

namespace vysionc
{
    namespace bytegen
    {
        enum class SymbolKind : uint8_t
        {
            Unknown,
            Function,
            Global,
            Class
        };

        // Informação de geração ligada a um símbolo semântico.
        struct SymbolInfo
        {
            SymbolKind kind = SymbolKind::Unknown;
            std::string mangled;
            LabelId label = kInvalidLabel;
            uint32_t data_offset = 0;
            TypeLayout layout;
            uint32_t arity = 0;
            bool emitted = false;
        };

        // Tabela de símbolos globais, indexada pelo símbolo do sema.
        class SymbolTable
        {
        public:
            SymbolInfo& Get_Or_Create(const Symbol* symbol);
            const SymbolInfo* Find(const Symbol* symbol) const;
            size_t Size() const;

        private:
            std::unordered_map<const Symbol*, SymbolInfo> __Entries;
        };

        // Variável local ou parâmetro. O offset é relativo ao quadro da função.
        struct LocalVariable
        {
            std::string name;
            uint32_t frame_offset = 0;
            TypeLayout layout;
            TypeInfo type;
        };

        // Pilha de escopos de blocos. Busca do escopo mais interno para o mais externo.
        class LocalScopes
        {
        public:
            void Push();
            void Pop();
            LocalVariable& Declare(const std::string& name, uint32_t frame_offset,
                                   const TypeLayout& layout, const TypeInfo& type);
            LocalVariable* Find(const std::string& name) const;
            size_t Depth() const;

        private:
            std::vector<std::vector<std::unique_ptr<LocalVariable>>> __Scopes;
        };
    }
}

#endif
