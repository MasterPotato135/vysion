#include <sema/type_checker.hpp>
#include <algorithm>
#include <set>

namespace vysionc
{
    namespace
    {
        bool Template_Integer_Value(const nodes::Expr& expression, std::string& value)
        {
            if(const auto* primary = dynamic_cast<const nodes::PrimaryExpr*>(&expression))
            {
                if(const auto* nested = dynamic_cast<const nodes::Expr*>(primary->value.get()))
                    return Template_Integer_Value(*nested, value);
            }
            if(const auto* literal = dynamic_cast<const nodes::ValueExpr*>(&expression))
            {
                if(expression.id == vysionc::AstIds::INTEGER_LITERAL)
                {
                    value = literal->value;
                    return !value.empty();
                }
            }
            if(const auto* unary = dynamic_cast<const nodes::UnaryExpr*>(&expression))
            {
                if(unary->operand && (unary->op == LexerIds::OP_SUB || unary->op == LexerIds::OP_ADD))
                {
                    std::string nested;
                    if(Template_Integer_Value(*unary->operand, nested))
                    {
                        value = unary->op == LexerIds::OP_SUB ? "-" + nested : nested;
                        return true;
                    }
                }
            }
            return false;
        }
    }

    namespace
    {
        bool Derives(const Symbol& derived, const Symbol& base, std::set<const Symbol*>& visited)
        {
            if(&derived == &base)
            {
                return true;
            }
            if(!visited.insert(&derived).second)
            {
                return false;
            }
            for(const Symbol* parent : derived.bases)
            {
                if(parent && Derives(*parent, base, visited))
                {
                    return true;
                }
            }
            return false;
        }

        const char* Primitive_Name(LexerIds base)
        {
            switch(base)
            {
                case LexerIds::CHAR:     return "char";
                case LexerIds::BYTE:     return "byte";
                case LexerIds::SHORT:    return "short";
                case LexerIds::USHORT:   return "ushort";
                case LexerIds::INT:      return "int";
                case LexerIds::UINT:     return "uint";
                case LexerIds::LONG:     return "long";
                case LexerIds::ULONG:    return "ulong";
                case LexerIds::FLOAT:    return "float";
                case LexerIds::DOUBLE:   return "double";
                case LexerIds::BOOLEAN:  return "boolean";
                case LexerIds::VOID:     return "void";
                case LexerIds::FORMAT:   return "format";
                default:                 return "?";
            }
        }

        // Integer promotion: operands narrower than int are evaluated as int.
        LexerIds Promote(LexerIds base)
        {
            return Integer_Bits(base) < 32 ? LexerIds::INT : base;
        }

        // Builds the integral primitive with the given width and signedness (width is 32 or 64 here).
        LexerIds Integer_Result(int bits, bool is_unsigned)
        {
            if(bits <= 32)
            {
                return is_unsigned ? LexerIds::UINT : LexerIds::INT;
            }
            return is_unsigned ? LexerIds::ULONG : LexerIds::LONG;
        }

        // Usual arithmetic conversions between two promoted integral types.
        // Same signedness keeps the wider type. Mixed signedness picks the unsigned type
        // when it is at least as wide as the signed one, otherwise the wider signed type.
        LexerIds Common_Integer(LexerIds a, LexerIds b)
        {
            const int a_bits = Integer_Bits(a);
            const int b_bits = Integer_Bits(b);
            const bool a_unsigned = Is_Unsigned_Integer(a);
            const bool b_unsigned = Is_Unsigned_Integer(b);

            if(a_unsigned == b_unsigned)
            {
                return Integer_Result(a_bits > b_bits ? a_bits : b_bits, a_unsigned);
            }

            const int unsigned_bits = a_unsigned ? a_bits : b_bits;
            const int signed_bits = a_unsigned ? b_bits : a_bits;
            if(unsigned_bits >= signed_bits)
            {
                return Integer_Result(unsigned_bits, true);
            }
            return Integer_Result(signed_bits, false);
        }

        // True when every value of 'from' is representable in 'to'.
        bool Integer_Lossless(LexerIds from, LexerIds to)
        {
            const int from_bits = Integer_Bits(from);
            const int to_bits = Integer_Bits(to);
            const bool from_unsigned = Is_Unsigned_Integer(from);
            const bool to_unsigned = Is_Unsigned_Integer(to);

            if(from_unsigned == to_unsigned)
            {
                return from_bits <= to_bits;
            }
            if(from_unsigned && !to_unsigned)
            {
                return from_bits < to_bits;
            }
            // A signed source never fits an unsigned target, even when it is wider.
            return false;
        }

        TypeInfo Arithmetic_Result(const TypeInfo& left, const TypeInfo& right)
        {
            TypeInfo result;
            // Floating point wins over integers. DOUBLE wins over FLOAT.
            if(left.Is_Floating() || right.Is_Floating())
            {
                const bool any_double = (left.Is_Floating() && left.base == LexerIds::DOUBLE) ||
                                        (right.Is_Floating() && right.base == LexerIds::DOUBLE);
                result = TypeInfo::Primitive(any_double ? LexerIds::DOUBLE : LexerIds::FLOAT);
            }
            else
            {
                result = TypeInfo::Primitive(Common_Integer(Promote(left.base), Promote(right.base)));
            }
            result.unique_alias = left.unique_alias;
            return result;
        }
    }

    int Integer_Bits(LexerIds base)
    {
        switch(base)
        {
            case LexerIds::CHAR:
            case LexerIds::BYTE:    return 8;
            case LexerIds::SHORT:
            case LexerIds::USHORT:  return 16;
            case LexerIds::INT:
            case LexerIds::UINT:    return 32;
            case LexerIds::LONG:
            case LexerIds::ULONG:   return 64;
            default:                return 0;
        }
    }

    bool Is_Unsigned_Integer(LexerIds base)
    {
        return base == LexerIds::BYTE || base == LexerIds::USHORT ||
               base == LexerIds::UINT || base == LexerIds::ULONG;
    }

    bool Integer_Fits(LexerIds base, int64_t value)
    {
        const int bits = Integer_Bits(base);
        if(bits == 0)
        {
            return false;
        }
        if(bits == 64)
        {
            // int64_t holds every value of the 64-bit signed type; only negative values miss the unsigned one.
            return !Is_Unsigned_Integer(base) || value >= 0;
        }
        if(Is_Unsigned_Integer(base))
        {
            return value >= 0 && value <= (static_cast<int64_t>(1) << bits) - 1;
        }
        const int64_t limit = static_cast<int64_t>(1) << (bits - 1);
        return value >= -limit && value <= limit - 1;
    }

    TypeInfo TypeInfo::Unknown()
    {
        return TypeInfo{};
    }

    TypeInfo TypeInfo::Promise(const TypeInfo& inner)
    {
        TypeInfo type;
        type.base = LexerIds::PROMISE;
        type.is_unknown = false;
        type.is_promise = true;
        type.promised = std::make_shared<TypeInfo>(inner);
        return type;
    }

    TypeInfo TypeInfo::Generator(const TypeInfo& inner)
    {
        TypeInfo type;
        type.base = LexerIds::VOID;
        type.is_unknown = false;
        type.is_generator = true;
        type.generated = std::make_shared<TypeInfo>(inner);
        return type;
    }

    TypeInfo TypeInfo::Atomic(const TypeInfo& inner)
    {
        TypeInfo type;
        type.base = inner.base;
        type.klass = inner.klass;
        type.unique_alias = inner.unique_alias;
        type.pointers = inner.pointers;
        type.references = inner.references;
        type.arrays = inner.arrays;
        type.is_const = inner.is_const;
        type.is_unknown = false;
        type.is_atomic = true;
        type.atomic_value = std::make_shared<TypeInfo>(inner);
        return type;
    }

    TypeInfo TypeInfo::Tuple(const std::vector<TypeInfo>& items)
    {
        TypeInfo type;
        type.base = LexerIds::TUPLE;
        type.is_unknown = false;
        type.is_tuple = true;
        type.tuple_items = items;
        return type;
    }

    TypeInfo TypeInfo::Primitive(LexerIds base)
    {
        TypeInfo type;
        type.base = base;
        type.is_unknown = false;
        return type;
    }

    TypeInfo TypeInfo::Class(const Symbol* klass)
    {
        TypeInfo type;
        type.klass = klass;
        type.is_unknown = false;
        return type;
    }

    TypeInfo TypeInfo::Null()
    {
        TypeInfo type;
        type.is_null = true;
        type.is_unknown = false;
        return type;
    }

    bool TypeInfo::Is_Pointer() const
    {
        return !is_unknown && (is_module || pointers > 0 || arrays > 0);
    }

    bool TypeInfo::Is_Integral() const
    {
        if(is_unknown || is_null || klass || is_atomic || is_tuple || is_generator || pointers != 0 || arrays != 0)
        {
            return false;
        }

        switch(base)
        {
            case LexerIds::CHAR:
            case LexerIds::BYTE:
            case LexerIds::SHORT:
            case LexerIds::USHORT:
            case LexerIds::INT:
            case LexerIds::UINT:
            case LexerIds::LONG:
            case LexerIds::ULONG:
                return true;
            default:
                return false;
        }
    }

    bool TypeInfo::Is_Floating() const
    {
        if(is_unknown || is_null || klass || is_atomic || is_tuple || is_generator || pointers != 0 || arrays != 0)
        {
            return false;
        }
        return base == LexerIds::FLOAT || base == LexerIds::DOUBLE;
    }

    bool TypeInfo::Is_Numeric() const
    {
        return Is_Integral() || Is_Floating();
    }

    bool TypeInfo::Is_Boolean() const
    {
        return !is_unknown && !is_null && !klass && !is_atomic && !is_tuple && !is_generator &&
               pointers == 0 && arrays == 0 && base == LexerIds::BOOLEAN;
    }

    bool TypeInfo::Is_Void() const
    {
        return !is_unknown && !is_null && !klass && !is_module && !is_atomic && !is_tuple && !is_generator &&
               pointers == 0 && arrays == 0 && base == LexerIds::VOID;
    }

    bool TypeInfo::Same_As(const TypeInfo& other) const
    {
        if(is_promise != other.is_promise)
        {
            return false;
        }
        if(is_promise && (!promised || !other.promised || !promised->Same_As(*other.promised)))
        {
            return false;
        }
        if(is_generator != other.is_generator)
        {
            return false;
        }
        if(is_generator && (!generated || !other.generated || !generated->Same_As(*other.generated)))
        {
            return false;
        }
        if(is_atomic != other.is_atomic)
        {
            return false;
        }
        if(is_atomic && (!atomic_value || !other.atomic_value ||
                         !atomic_value->Same_As(*other.atomic_value)))
        {
            return false;
        }
        if(is_tuple != other.is_tuple || tuple_items.size() != other.tuple_items.size())
        {
            return false;
        }
        for(std::size_t i = 0; i < tuple_items.size(); ++i)
        {
            if(!tuple_items[i].Same_As(other.tuple_items[i]))
            {
                return false;
            }
        }
        return base == other.base && klass == other.klass && unique_alias == other.unique_alias &&
               is_module == other.is_module && module_api == other.module_api &&
               pointers == other.pointers && arrays == other.arrays;
    }

    TypeChecker::TypeChecker(const Resolver& resolver) : __Resolver(resolver)
    {
    }

    TypeInfo TypeChecker::From_Type(const nodes::Type& type) const
    {
        std::vector<const nodes::TypedefDecl*> aliases;
        return From_Type(type, aliases);
    }

    TypeInfo TypeChecker::From_Type(const nodes::Type& type,
                                    std::vector<const nodes::TypedefDecl*>& aliases) const
    {
        TypeInfo result;
        if(type.name)
        {
            if(type.name->Names.size() == 1 && type.name->Names[0] == "module_t")
            {
                if(type.args.size() > 1)
                    return TypeInfo::Unknown();
                TypeInfo module;
                module.base = LexerIds::VOID;
                module.is_unknown = false;
                module.is_module = true;
                if(!type.args.empty() && type.args[0] && type.args[0]->name)
                    module.module_api = __Resolver.Find_Type(type.args[0]->name->Names, __Resolver.Current());
                return module;
            }
            if(type.name->Names.size() == 1 && type.name->Names[0] == "atomic")
            {
                if(type.args.size() != 1 || !type.args[0])
                {
                    return TypeInfo::Unknown();
                }
                TypeInfo inner = From_Type(*type.args[0], aliases);
                return inner.Is_Integral() ? TypeInfo::Atomic(inner) : TypeInfo::Unknown();
            }
            const Symbol* type_symbol = nullptr;
            if(!type.args.empty() || !type.value_args.empty())
            {
                std::vector<std::string> specialization = type.name->Names;
                std::string type_suffix;
                bool valid_specialization = false;
                if(type.args.size() == 1 && type.args[0])
                {
                    TypeInfo argument = From_Type(*type.args[0], aliases);
                    if(!argument.is_unknown)
                    {
                        type_suffix = To_String(argument);
                        valid_specialization = true;
                    }
                }
                else if(type.args.empty() && !type.value_args.empty())
                {
                    type_suffix = "int";
                    valid_specialization = true;
                }
                if(valid_specialization && !specialization.empty() && type.value_args.empty())
                {
                    specialization.back() += "$" + type_suffix;
                    type_symbol = __Resolver.Find_Type(specialization, __Resolver.Current());
                }
                else if(valid_specialization && !specialization.empty() && type.value_args.size() == 1)
                {
                    std::string value;
                    if(Template_Integer_Value(*type.value_args.front(), value))
                    {
                        specialization.back() += "$" + type_suffix + "$" + value;
                        type_symbol = __Resolver.Find_Type(specialization, __Resolver.Current());
                    }
                }
                if(type_symbol == nullptr)
                {
                    return TypeInfo::Unknown();
                }
            }
            else
            {
                type_symbol = __Resolver.Find_Type(type.name->Names, __Resolver.Current());
            }
            if(!type_symbol)
            {
                return TypeInfo::Unknown();
            }
            if(type_symbol->kind == vysionc::AstIds::CLASS_DECL ||
               type_symbol->kind == vysionc::AstIds::STRUCT_DECL ||
               type_symbol->kind == vysionc::AstIds::SEALED_DECL ||
               type_symbol->kind == vysionc::AstIds::PARTIAL_DECL)
            {
                auto* instance = const_cast<nodes::ClassDecl*>(type_symbol->Class());
                if(instance && instance->is_template_instance)
                {
                    instance->template_used = true;
                }
            }
            if(type_symbol->kind == vysionc::AstIds::TYPEDEF_DECL)
            {
                const auto* alias = static_cast<const nodes::TypedefDecl*>(type_symbol->declaration);
                if(!alias->target)
                {
                    return TypeInfo::Unknown();
                }
                if(std::find(aliases.begin(), aliases.end(), alias) != aliases.end())
                {
                    return TypeInfo::Unknown();
                }
                aliases.push_back(alias);
                result = From_Type(*alias->target, aliases);
                aliases.pop_back();
                if(alias->is_unique)
                {
                    result.unique_alias = alias;
                }
            }
            else
            {
                result = TypeInfo::Class(type_symbol);
            }
        }
        else if(type.base == LexerIds::PROMISE)
        {
            if(type.args.size() != 1 || !type.args[0])
            {
                return TypeInfo::Unknown();
            }
            TypeInfo inner = From_Type(*type.args[0], aliases);
            if(inner.is_unknown)
            {
                return TypeInfo::Unknown();
            }
            result = TypeInfo::Promise(inner);
        }
        else if(type.base == LexerIds::TUPLE)
        {
            std::vector<TypeInfo> items;
            for(const auto& argument : type.args)
            {
                if(!argument)
                {
                    return TypeInfo::Unknown();
                }
                TypeInfo item = From_Type(*argument, aliases);
                if(item.is_unknown)
                {
                    return TypeInfo::Unknown();
                }
                items.push_back(item);
            }
            result = TypeInfo::Tuple(items);
        }
        else if(type.base != LexerIds::UNKNOWN && type.base != LexerIds::AUTO)
        {
            result = TypeInfo::Primitive(type.base);
        }
        else
        {
            return TypeInfo::Unknown();
        }

        result.pointers = type.pointers;
        result.references = type.references;
        result.arrays = type.arrays;
        result.is_const = type.is_const;
        return result;
    }

    TypeInfo TypeChecker::From_Symbol(const Symbol& symbol) const
    {
        if(symbol.Is_Function() || !symbol.type)
        {
            return TypeInfo::Unknown();
        }
        return From_Type(*symbol.type);
    }

    Conversion TypeChecker::Convert(const TypeInfo& from, const TypeInfo& to) const
    {
        if(from.is_unknown || to.is_unknown)
        {
            return Conversion::Exact;
        }
        if(from.is_generator || to.is_generator)
        {
            return from.Same_As(to) ? Conversion::Exact : Conversion::Incompatible;
        }

        if(from.is_null)
        {
            return (to.pointers > 0 || to.arrays > 0 || (to.klass && !Is_Union_Type(to))) ? Conversion::Implicit
                                                                                          : Conversion::Incompatible;
        }

        if(from.Same_As(to))
        {
            return Conversion::Exact;
        }

        if(from.unique_alias || to.unique_alias)
        {
            return Conversion::Incompatible;
        }

        if(from.Is_Numeric() && to.Is_Numeric())
        {
            if(to.Is_Integral() && from.Is_Floating())
            {
                return Conversion::Narrowing;
            }
            if(from.Is_Integral() && to.Is_Integral())
            {
                return Integer_Lossless(from.base, to.base) ? Conversion::Implicit : Conversion::Narrowing;
            }
            if(from.base == LexerIds::DOUBLE && to.base == LexerIds::FLOAT)
            {
                return Conversion::Narrowing;
            }
            return Conversion::Implicit;
        }

        if(Is_Union_Type(to) && !Is_Union_Type(from))
        {
            return Member_Conversion(from, to);
        }

        if(from.klass && to.klass && from.pointers == 0 && to.pointers == 0 &&
           from.arrays == 0 && to.arrays == 0 && Is_Derived(*from.klass, *to.klass))
        {
            return Conversion::Implicit;
        }

        return Conversion::Incompatible;
    }

    TypeInfo TypeChecker::Binary(const TypeInfo& left, const TypeInfo& right, LexerIds op, bool& valid) const
    {
        valid = true;
        switch(op)
        {
            case LexerIds::OP_ADD:
            case LexerIds::OP_SUB:
                if(left.is_unknown || right.is_unknown)
                {
                    return TypeInfo::Unknown();
                }
                if(left.Is_Numeric() && right.Is_Numeric())
                {
                    if(left.unique_alias != right.unique_alias)
                    {
                        valid = false;
                        return TypeInfo::Unknown();
                    }
                    return Arithmetic_Result(left, right);
                }
                if(left.Is_Pointer() && right.Is_Integral())
                {
                    return TypeInfo::Unknown();
                }
                if(op == LexerIds::OP_ADD && right.Is_Pointer() && left.Is_Integral())
                {
                    return TypeInfo::Unknown();
                }
                valid = false;
                return TypeInfo::Unknown();

            case LexerIds::OP_MUL:
            case LexerIds::OP_DIV:
            case LexerIds::OP_MOD:
                if(left.is_unknown || right.is_unknown)
                {
                    return TypeInfo::Unknown();
                }
                if(left.Is_Numeric() && right.Is_Numeric())
                {
                    if(left.unique_alias != right.unique_alias)
                    {
                        valid = false;
                        return TypeInfo::Unknown();
                    }
                    return Arithmetic_Result(left, right);
                }
                valid = false;
                return TypeInfo::Unknown();

            case LexerIds::OP_BITWISE_AND:
            case LexerIds::OP_BITWISE_OR:
            case LexerIds::OP_BITWISE_XOR:
            case LexerIds::OP_SHIFT_LEFT:
            case LexerIds::OP_SHIFT_RIGHT:
                if(left.is_unknown || right.is_unknown)
                {
                    return TypeInfo::Unknown();
                }
                if(left.Is_Integral() && right.Is_Integral())
                {
                    // Shifts keep the promoted type of the left operand. Other bitwise
                    // operators use the usual arithmetic conversions.
                    if(op == LexerIds::OP_SHIFT_LEFT || op == LexerIds::OP_SHIFT_RIGHT)
                    {
                        return TypeInfo::Primitive(Promote(left.base));
                    }
                    return TypeInfo::Primitive(Common_Integer(Promote(left.base), Promote(right.base)));
                }
                valid = false;
                return TypeInfo::Unknown();

            case LexerIds::OP_EQUAL:
            case LexerIds::OP_NOT_EQUAL:
            case LexerIds::OP_LESS:
            case LexerIds::OP_GREATER:
            case LexerIds::OP_LESS_EQUAL:
            case LexerIds::OP_GREATER_EQUAL:
            case LexerIds::OP_LOGICAL_AND:
            case LexerIds::OP_LOGICAL_OR:
                if(op != LexerIds::OP_LOGICAL_AND && op != LexerIds::OP_LOGICAL_OR &&
                   (left.unique_alias || right.unique_alias) && left.unique_alias != right.unique_alias)
                {
                    valid = false;
                    return TypeInfo::Unknown();
                }
                return TypeInfo::Primitive(LexerIds::BOOLEAN);

            default:
                return TypeInfo::Unknown();
        }
    }

    TypeInfo TypeChecker::Unary(const TypeInfo& operand, LexerIds op, bool& valid) const
    {
        valid = true;
        switch(op)
        {
            case LexerIds::OP_LOGICAL_NOT:
                return TypeInfo::Primitive(LexerIds::BOOLEAN);

            case LexerIds::OP_ADD:
            case LexerIds::OP_SUB:
            case LexerIds::OP_BITWISE_NOT:
            {
                if(operand.is_unknown)
                {
                    return TypeInfo::Unknown();
                }
                bool accepted = operand.Is_Numeric() || (op == LexerIds::OP_BITWISE_NOT && operand.Is_Integral());
                if(!accepted)
                {
                    valid = false;
                    return TypeInfo::Unknown();
                }
                TypeInfo result = operand;
                result.is_const = false;
                return result;
            }

            case LexerIds::OP_INCREMENT:
            case LexerIds::OP_DECREMENT:
            {
                if(operand.is_unknown)
                {
                    return TypeInfo::Unknown();
                }
                if(!(operand.Is_Numeric() || operand.Is_Pointer()))
                {
                    valid = false;
                    return TypeInfo::Unknown();
                }
                TypeInfo result = operand;
                result.is_const = false;
                return result;
            }

            default:
                return TypeInfo::Unknown();
        }
    }

    bool TypeChecker::Is_Derived(const Symbol& derived, const Symbol& base) const
    {
        std::set<const Symbol*> visited;
        return Derives(derived, base, visited);
    }

    std::string TypeChecker::To_String(const TypeInfo& type) const
    {
        if(type.unique_alias)
        {
            return type.unique_alias->alias;
        }
        if(type.is_unknown)
        {
            return "?";
        }
        if(type.is_null)
        {
            return "null";
        }
        if(type.is_promise && type.promised)
        {
            return "promise<" + To_String(*type.promised) + ">";
        }
        if(type.is_generator && type.generated)
        {
            return "generator<" + To_String(*type.generated) + ">";
        }
        if(type.is_atomic && type.atomic_value)
        {
            return "atomic<" + To_String(*type.atomic_value) + ">";
        }
        if(type.is_tuple)
        {
            std::string text = "tuple<";
            for(std::size_t i = 0; i < type.tuple_items.size(); ++i)
            {
                if(i != 0)
                {
                    text += ", ";
                }
                text += To_String(type.tuple_items[i]);
            }
            return text + ">";
        }

        std::string text = type.klass ? type.klass->name : Primitive_Name(type.base);
        for(int i = 0; i < type.pointers; ++i)
        {
            text += "*";
        }
        for(int i = 0; i < type.arrays; ++i)
        {
            text += "[]";
        }
        return text;
    }

    std::string Operator_Method_Name(LexerIds op)
    {
        switch(op)
        {
            case LexerIds::OP_ADD_ASSIGN: return "operator+=";
            case LexerIds::OP_SUB_ASSIGN: return "operator-=";
            case LexerIds::OP_MUL_ASSIGN: return "operator*=";
            case LexerIds::OP_DIV_ASSIGN: return "operator/=";
            default:                      return std::string("operator") + Operator_Name(op);
        }
    }

    const char* Operator_Name(LexerIds op)
    {
        switch(op)
        {
            case LexerIds::OP_ADD:              return "+";
            case LexerIds::OP_SUB:              return "-";
            case LexerIds::OP_MUL:              return "*";
            case LexerIds::OP_DIV:              return "/";
            case LexerIds::OP_MOD:              return "%";
            case LexerIds::OP_BITWISE_AND:      return "&";
            case LexerIds::OP_BITWISE_OR:       return "|";
            case LexerIds::OP_BITWISE_XOR:      return "^";
            case LexerIds::OP_BITWISE_NOT:      return "~";
            case LexerIds::OP_SHIFT_LEFT:       return "<<";
            case LexerIds::OP_SHIFT_RIGHT:      return ">>";
            case LexerIds::OP_EQUAL:            return "==";
            case LexerIds::OP_NOT_EQUAL:        return "!=";
            case LexerIds::OP_LESS:             return "<";
            case LexerIds::OP_GREATER:          return ">";
            case LexerIds::OP_LESS_EQUAL:       return "<=";
            case LexerIds::OP_GREATER_EQUAL:    return ">=";
            case LexerIds::OP_LOGICAL_AND:      return "&&";
            case LexerIds::OP_LOGICAL_OR:       return "||";
            case LexerIds::OP_LOGICAL_NOT:      return "!";
            case LexerIds::OP_INCREMENT:        return "++";
            case LexerIds::OP_DECREMENT:        return "--";
            default:                            return "?";
        }
    }
}

namespace vysionc
{
    bool Is_Union_Type(const TypeInfo& type)
    {
        return type.klass != nullptr && type.klass->kind == vysionc::AstIds::UNION_DECL &&
               type.pointers == 0 && type.arrays == 0 && type.references == 0;
    }

    std::vector<TypeInfo> TypeChecker::Union_Members(const Symbol& union_symbol) const
    {
        std::vector<TypeInfo> members;
        const auto* decl = static_cast<const nodes::UnionDecl*>(union_symbol.declaration);
        if (decl == nullptr)
        {
            return members;
        }
        for (const auto& type : decl->types)
        {
            if (!type)
            {
                continue;
            }
            TypeInfo member = From_Type(*type);
            if (!member.is_unknown)
            {
                members.push_back(member);
            }
        }
        return members;
    }

    Conversion TypeChecker::Member_Conversion(const TypeInfo& from, const TypeInfo& to) const
    {
        // An exact member is preferred; otherwise the value must fit exactly one member implicitly.
        int implicit_matches = 0;
        for (const TypeInfo& member : Union_Members(*to.klass))
        {
            Conversion step = Convert(from, member);
            if (step == Conversion::Exact)
            {
                return Conversion::Exact;
            }
            if (step == Conversion::Implicit)
            {
                ++implicit_matches;
            }
        }
        return implicit_matches == 1 ? Conversion::Implicit : Conversion::Incompatible;
    }
}
