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

        // Generation information attached to a semantic symbol.
        struct SymbolInfo
        {
            SymbolKind kind = SymbolKind::Unknown;
            std::string mangled;
            LabelId label = kInvalidLabel;
            // Label of the implicit constructor (field initializers without a declared constructor).
            LabelId ctor_label = kInvalidLabel;
            uint32_t data_offset = 0;
            TypeLayout layout;
            uint32_t arity = 0;
            bool emitted = false;
            bool is_volatile = false;
        };

        // Global symbol table, indexed by the semantic symbol.
        class SymbolTable
        {
        public:
            SymbolInfo& Get_Or_Create(const Symbol* symbol);
            const SymbolInfo* Find(const Symbol* symbol) const;
            size_t Size() const;

        private:
            std::unordered_map<const Symbol*, SymbolInfo> __Entries;
        };

        // Local variable or parameter. The offset is relative to the function frame.
        struct LocalVariable
        {
            std::string name;
            uint32_t frame_offset = 0;
            TypeLayout layout;
            TypeInfo type;
            bool is_reference = false;
            bool is_initialized = false;
            bool is_volatile = false;
            bool is_generator_binding = false;
            uint32_t generator_handle_offset = 0;
            // True for a local of class type: it owns one reference, released at scope end.
            bool owns_instance = false;
            std::string constant_string_literal;
        };

        // Stack of block scopes. Lookup goes from the innermost scope outward.
        class LocalScopes
        {
        public:
            void Push();
            void Pop();
            LocalVariable& Declare(const std::string& name, uint32_t frame_offset,
                                   const TypeLayout& layout, const TypeInfo& type);
            LocalVariable* Find(const std::string& name) const;
            LocalVariable* Find_Generator_Binding() const;
            std::vector<const LocalVariable*> In_Destruction_Order(size_t from_depth) const;
            size_t Depth() const;

        private:
            std::vector<std::vector<std::unique_ptr<LocalVariable>>> __Scopes;
        };
    }
}

#endif
