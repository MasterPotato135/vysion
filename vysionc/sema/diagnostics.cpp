#include <sema/diagnostics.hpp>

namespace vysionc
{
    void Diagnostics::Register_Location(const nodes::node* node, SourceLocation location)
    {
        if(node)
        {
            __Locations[node] = location;
        }
    }

    SourceLocation Diagnostics::Locate(const nodes::node* node) const
    {
        auto found = __Locations.find(node);
        if(found == __Locations.end())
        {
            return SourceLocation{};
        }
        return found->second;
    }

    bool Diagnostics::Report(Severity severity, DiagnosticKind kind, const nodes::node* origin,
                             const std::string& element, const std::string& message)
    {
        if(!__Seen.insert(std::make_tuple(kind, origin, element)).second)
        {
            return false;
        }

        Diagnostic diagnostic;
        diagnostic.severity = severity;
        diagnostic.kind = kind;
        diagnostic.location = Locate(origin);
        diagnostic.element = element;
        diagnostic.message = message;
        __History.push_back(diagnostic);
        return true;
    }

    const std::vector<Diagnostic>& Diagnostics::History() const
    {
        return __History;
    }

    std::vector<Diagnostic> Diagnostics::Filter(Severity severity) const
    {
        std::vector<Diagnostic> result;
        for(const Diagnostic& diagnostic : __History)
        {
            if(diagnostic.severity == severity)
            {
                result.push_back(diagnostic);
            }
        }
        return result;
    }

    std::size_t Diagnostics::Count(Severity severity) const
    {
        std::size_t total = 0;
        for(const Diagnostic& diagnostic : __History)
        {
            if(diagnostic.severity == severity)
            {
                ++total;
            }
        }
        return total;
    }

    bool Diagnostics::Has_Errors() const
    {
        return Count(Severity::Error) > 0;
    }

    bool Diagnostics::Has_Errors_Of(DiagnosticKind kind) const
    {
        for(const Diagnostic& diagnostic : __History)
        {
            if(diagnostic.severity == Severity::Error && diagnostic.kind == kind)
            {
                return true;
            }
        }
        return false;
    }

    const char* To_String(Severity severity)
    {
        switch(severity)
        {
            case Severity::Error:   return "error";
            case Severity::Warning: return "warning";
            case Severity::Info:    return "info";
        }
        return "unknown";
    }

    const char* To_String(DiagnosticKind kind)
    {
        switch(kind)
        {
            case DiagnosticKind::GENERAL:                     return "general";
            case DiagnosticKind::GLOBAL_SCOPE_VIOLATION:      return "global-scope-violation";
            case DiagnosticKind::GLOBAL_INIT_NON_CONSTANT_CALL: return "global-init-non-constant-call";
            case DiagnosticKind::GLOBAL_NON_CONSTANT_CALL:    return "global-non-constant-call";
            case DiagnosticKind::UNDECLARED_IDENTIFIER:       return "undeclared-identifier";
            case DiagnosticKind::UNDECLARED_MEMBER:           return "undeclared-member";
            case DiagnosticKind::DUPLICATE_DECLARATION:       return "duplicate-declaration";
            case DiagnosticKind::TYPE_MISMATCH:               return "type-mismatch";
            case DiagnosticKind::NARROWING_CONVERSION:        return "narrowing-conversion";
            case DiagnosticKind::CONSTANT_OUT_OF_RANGE:       return "constant-out-of-range";
            case DiagnosticKind::INVALID_ARRAY_SIZE:          return "invalid-array-size";
            case DiagnosticKind::NOT_CALLABLE:                return "not-callable";
            case DiagnosticKind::INVALID_ARGUMENTS:           return "invalid-arguments";
            case DiagnosticKind::INVALID_ASSIGNMENT:          return "invalid-assignment";
            case DiagnosticKind::INVALID_MODIFIER:            return "invalid-modifier";
            case DiagnosticKind::INVALID_INHERITANCE:         return "invalid-inheritance";
            case DiagnosticKind::INVALID_OVERRIDE:            return "invalid-override";
            case DiagnosticKind::INVALID_RETURN:              return "invalid-return";
            case DiagnosticKind::INVALID_JUMP:                return "invalid-jump";
            case DiagnosticKind::INVALID_CONTEXT:             return "invalid-context";
            case DiagnosticKind::FILE_CLASS_MISMATCH:         return "file-class-mismatch";
            case DiagnosticKind::MULTIPLE_CLASSES:            return "multiple-classes";
            case DiagnosticKind::ENTRY_POINT_NOT_FOUND:       return "entry-point-not-found";
            case DiagnosticKind::ENTRY_POINT_INVALID:         return "entry-point-invalid";
            case DiagnosticKind::PUBLIC_CLASS_NAMED_MAIN:     return "public-class-named-main";
            case DiagnosticKind::ENTRY_POINT_DUPLICATE:       return "entry-point-duplicate";
            case DiagnosticKind::NOT_CONSTANT_EXPRESSION:     return "not-constant-expression";
            case DiagnosticKind::INVALID_UNION:               return "invalid-union";
            case DiagnosticKind::INVALID_INTERFACE:           return "invalid-interface";
            case DiagnosticKind::INVALID_NAMESPACE:           return "invalid-namespace";
        }
        return "unknown";
    }
}
