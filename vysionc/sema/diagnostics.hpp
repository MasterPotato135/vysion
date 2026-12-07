#ifndef SEMA_DIAGNOSTICS_HPP
#define SEMA_DIAGNOSTICS_HPP

#include <ast/nodes.hpp>
#include <cstddef>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace vysionc
{
    enum class Severity
    {
        Error,
        Warning,
        Info
    };

    enum class DiagnosticKind
    {
        GENERAL,
        GLOBAL_SCOPE_VIOLATION,
        GLOBAL_INIT_NON_CONSTANT_CALL,
        GLOBAL_NON_CONSTANT_CALL,
        UNDECLARED_IDENTIFIER,
        UNDECLARED_MEMBER,
        DUPLICATE_DECLARATION,
        TYPE_MISMATCH,
        NARROWING_CONVERSION,
        CONSTANT_OUT_OF_RANGE,
        INVALID_ARRAY_SIZE,
        NOT_CALLABLE,
        INVALID_ARGUMENTS,
        INVALID_ASSIGNMENT,
        INVALID_MODIFIER,
        INVALID_INHERITANCE,
        INVALID_OVERRIDE,
        INVALID_RETURN,
        INVALID_JUMP,
        INVALID_CONTEXT,
        FILE_CLASS_MISMATCH,      // class name differs from the file name
        MULTIPLE_CLASSES,         // more than one class in the same file
        ENTRY_POINT_NOT_FOUND,    // no valid Entry Point in the program
        ENTRY_POINT_INVALID,      // main() exists in a public class but has the wrong signature
        ENTRY_POINT_DUPLICATE,    // more than one Entry Point
        PUBLIC_CLASS_NAMED_MAIN,  // a public class cannot be named 'main'
        NOT_CONSTANT_EXPRESSION,  // value required at compile time is not constant
        INVALID_UNION,            // union sem dois tipos distintos, ou com tipo repetido/aninhado
        INVALID_INTERFACE,        // assinatura de interface inválida (corpo, tipo desconhecido)
        INVALID_NAMESPACE         // namespace mal posicionado, com nome composto ou com classe pública dentro
    };

    struct SourceLocation
    {
        int line = 0;
        int column = 0;
    };

    struct Diagnostic
    {
        Severity severity = Severity::Error;
        DiagnosticKind kind = DiagnosticKind::GENERAL;
        SourceLocation location;
        std::string element;   // identificador ou elemento envolvido, quando houver
        std::string message;   // explicação objetiva da violação
    };

    // Histórico de diagnósticos da compilação.
    // Uma mesma construção não gera o mesmo diagnóstico duas vezes
    // (chave: tipo, nó de origem e elemento).
    struct Diagnostics
    {
    protected:
        std::vector<Diagnostic> __History;
        std::unordered_map<const nodes::node*, SourceLocation> __Locations;
        std::set<std::tuple<DiagnosticKind, const nodes::node*, std::string>> __Seen;

    public:
        void Register_Location(const nodes::node* node, SourceLocation location);
        SourceLocation Locate(const nodes::node* node) const;

        // Retorna false quando o diagnóstico já havia sido registrado.
        bool Report(Severity severity, DiagnosticKind kind, const nodes::node* origin,
                    const std::string& element, const std::string& message);

        const std::vector<Diagnostic>& History() const;
        std::vector<Diagnostic> Filter(Severity severity) const;
        std::size_t Count(Severity severity) const;
        bool Has_Errors() const;
        bool Has_Errors_Of(DiagnosticKind kind) const;
    };

    const char* To_String(Severity severity);
    const char* To_String(DiagnosticKind kind);
}

#endif
