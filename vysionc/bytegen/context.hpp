#ifndef BYTEGEN_CONTEXT_HPP
#define BYTEGEN_CONTEXT_HPP

#include <ast/nodes.hpp>
#include <bytegen/diagnostics.hpp>
#include <bytegen/instructions.hpp>
#include <bytegen/labels.hpp>
#include <bytegen/name_mangler.hpp>
#include <bytegen/sections.hpp>
#include <bytegen/symbol.hpp>
#include <sema/resolver.hpp>
#include <sema/type_checker.hpp>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace vysionc
{
    namespace bytegen
    {
        // State shared by all generators. The member order
        // matters: the emitter depends on the image and labels already built.
        struct Context
        {
            Context(const Resolver& resolver, NameMangler::Mode mode);

            Context(const Context&) = delete;
            Context& operator=(const Context&) = delete;

            const Resolver& resolver;
            TypeChecker types;
            NameMangler mangler;
            GenDiagnostics diagnostics;
            Image image;
            LabelTable labels;
            Emitter emitter;
            SymbolTable symbols;

            // Compile-time identifier of a type, shared by typeid(T) and union tags. Ids start at 1; 0 means none.
            uint32_t Type_Id(const TypeInfo& type);
            std::map<std::string, uint32_t> type_ids;

            // Cost of the hybrid float policy: domain transfers and IEEE operations emitted.
            struct FloatStats
            {
                uint32_t transfers = 0;
                uint32_t operations = 0;
            };
            FloatStats float_stats;

            struct PendingExport
            {
                std::string name;
                SectionKind section = SectionKind::Code;
                LabelId label = kInvalidLabel;
                uint32_t offset = 0;
            };
            std::vector<PendingExport> exports;
            bool Add_Function_Export(const std::string& name, LabelId label);
            bool Add_Data_Export(const std::string& name, uint32_t offset);

            // Label of a function, created on first reference (supports forward calls).
            LabelId Function_Label(const Symbol& function);

            void Error(const std::string& message, int line = 0, int column = 0);
        };
    }
}

#endif
