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
#include <string>

namespace vysionc
{
    namespace bytegen
    {
        // Estado compartilhado por todos os geradores. A ordem dos membros
        // importa: o emissor depende da imagem e das labels já construídas.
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

            // Label de uma função, criada na primeira referência (suporta chamadas antecipadas).
            LabelId Function_Label(const Symbol& function);

            void Error(const std::string& message, int line = 0, int column = 0);
        };
    }
}

#endif
