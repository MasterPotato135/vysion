#ifndef SEMA_TYPE_CHECKER_HPP
#define SEMA_TYPE_CHECKER_HPP

#include <sema/resolver.hpp>
#include <memory>
#include <string>
#include <vector>

namespace vysionc
{
    // Tipo semântico de uma expressão ou declaração.
    // is_unknown evita cascatas: tipos não determinados nunca geram erro.
    struct TypeInfo
    {
        LexerIds base = LexerIds::UNKNOWN;
        const Symbol* klass = nullptr;
        const nodes::TypedefDecl* unique_alias = nullptr;
        int pointers = 0;
        int references = 0;
        int arrays = 0;
        bool is_const = false;
        bool is_null = false;
        bool is_unknown = true;
        bool is_module = false;
        const Symbol* module_api = nullptr;

        // promise<T>: the awaited type T is kept in 'promised'.
        bool is_promise = false;
        std::shared_ptr<TypeInfo> promised;
        bool is_generator = false;
        std::shared_ptr<TypeInfo> generated;
        bool is_atomic = false;
        std::shared_ptr<TypeInfo> atomic_value;
        bool is_tuple = false;
        std::vector<TypeInfo> tuple_items;
        std::vector<TypeInfo> async_mut_items;
        std::vector<uint32_t> async_mut_indices;
        bool async_result_void = false;

        static TypeInfo Unknown();
        static TypeInfo Primitive(LexerIds base);
        static TypeInfo Class(const Symbol* klass);
        static TypeInfo Null();
        static TypeInfo Promise(const TypeInfo& inner);
        static TypeInfo Generator(const TypeInfo& inner);
        static TypeInfo Atomic(const TypeInfo& inner);
        static TypeInfo Tuple(const std::vector<TypeInfo>& items);

        bool Is_Pointer() const;
        bool Is_Integral() const;
        bool Is_Floating() const;
        bool Is_Numeric() const;
        bool Is_Boolean() const;
        bool Is_Void() const;
        bool Same_As(const TypeInfo& other) const;
    };

    enum class Conversion
    {
        Exact,
        Implicit,
        Narrowing,
        Incompatible
    };

    struct TypeChecker
    {
        explicit TypeChecker(const Resolver& resolver);

        TypeInfo From_Type(const nodes::Type& type) const;
        TypeInfo From_Symbol(const Symbol& symbol) const;

        Conversion Convert(const TypeInfo& from, const TypeInfo& to) const;
        TypeInfo Binary(const TypeInfo& left, const TypeInfo& right, LexerIds op, bool& valid) const;
        TypeInfo Unary(const TypeInfo& operand, LexerIds op, bool& valid) const;

        bool Is_Derived(const Symbol& derived, const Symbol& base) const;

        // Member types of a union, resolved from the file scope where unions are declared.
        std::vector<TypeInfo> Union_Members(const Symbol& union_symbol) const;

        // Conversion of a non-union value into a union: exact or unique implicit member match.
        Conversion Member_Conversion(const TypeInfo& from, const TypeInfo& to) const;
        std::string To_String(const TypeInfo& type) const;

    protected:
        const Resolver& __Resolver;

    private:
        TypeInfo From_Type(const nodes::Type& type, std::vector<const nodes::TypedefDecl*>& aliases) const;
    };

    const char* Operator_Name(LexerIds op);
    // Name of the class member that implements an operator, e.g. "operator+" or "operator+=".
    std::string Operator_Method_Name(LexerIds op);

    // True for a value of a union type (not a pointer, reference or array of one).
    bool Is_Union_Type(const TypeInfo& type);

    // Width in bits of an integral primitive. Returns 0 for any other base type.
    // Widths and signedness follow the backend layout (bytecode/layout.cpp).
    int Integer_Bits(LexerIds base);

    // True for the unsigned integral primitives: byte, ushort, uint, ulong.
    bool Is_Unsigned_Integer(LexerIds base);

    // True when the constant 'value' can be stored in the integral primitive 'base' without loss.
    bool Integer_Fits(LexerIds base, int64_t value);
}

#endif
