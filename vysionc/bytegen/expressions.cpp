#include <bytegen/calls.hpp>
#include <bytegen/expressions.hpp>
#include <bytegen/instructions.hpp>
#include <bytegen/layout.hpp>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace vysionc
{
    namespace bytegen
    {
        namespace
        {
            using Op = LexerIds;

            bool Is_Comparison(Op op)
            {
                switch (op)
                {
                    case Op::OP_EQUAL:
                    case Op::OP_NOT_EQUAL:
                    case Op::OP_LESS:
                    case Op::OP_GREATER:
                    case Op::OP_LESS_EQUAL:
                    case Op::OP_GREATER_EQUAL:
                        return true;
                    default:
                        return false;
                }
            }

            bool Is_Logical(Op op)
            {
                return op == Op::OP_LOGICAL_AND || op == Op::OP_LOGICAL_OR;
            }

            // C-like precedence. Zero means an unknown binary operator.
            int Precedence(Op op)
            {
                switch (op)
                {
                    case Op::OP_LOGICAL_OR: return 1;
                    case Op::OP_LOGICAL_AND: return 2;
                    case Op::OP_BITWISE_OR: return 3;
                    case Op::OP_BITWISE_XOR: return 4;
                    case Op::OP_BITWISE_AND: return 5;
                    case Op::OP_EQUAL:
                    case Op::OP_NOT_EQUAL: return 6;
                    case Op::OP_LESS:
                    case Op::OP_GREATER:
                    case Op::OP_LESS_EQUAL:
                    case Op::OP_GREATER_EQUAL: return 7;
                    case Op::OP_SHIFT_LEFT:
                    case Op::OP_SHIFT_RIGHT: return 8;
                    case Op::OP_ADD:
                    case Op::OP_SUB: return 9;
                    case Op::OP_MUL:
                    case Op::OP_DIV:
                    case Op::OP_MOD: return 10;
                    default: return 0;
                }
            }

            opcodes Arithmetic_Opcode(Op op, bool is_signed)
            {
                switch (op)
                {
                    case Op::OP_ADD: return opcodes::addx;
                    case Op::OP_SUB: return opcodes::subx;
                    case Op::OP_MUL: return opcodes::multx;
                    case Op::OP_DIV: return opcodes::divx;
                    case Op::OP_MOD: return opcodes::modx;
                    case Op::OP_BITWISE_AND: return opcodes::andx;
                    case Op::OP_BITWISE_OR: return opcodes::orx;
                    case Op::OP_BITWISE_XOR: return opcodes::xorx;
                    case Op::OP_SHIFT_LEFT: return opcodes::shlx;
                    case Op::OP_SHIFT_RIGHT: return is_signed ? opcodes::sarx : opcodes::shrx;
                    default: return opcodes::nop;
                }
            }

            opcodes Compare_Opcode(Op op)
            {
                switch (op)
                {
                    case Op::OP_EQUAL: return opcodes::cmpeq;
                    case Op::OP_NOT_EQUAL: return opcodes::cmpne;
                    case Op::OP_LESS: return opcodes::cmplt;
                    case Op::OP_LESS_EQUAL: return opcodes::cmple;
                    case Op::OP_GREATER: return opcodes::cmpgt;
                    case Op::OP_GREATER_EQUAL: return opcodes::cmpge;
                    default: return opcodes::nop;
                }
            }

            // Base operator of a compound assignment (+=, -=, *=, /=). UNKNOWN if not compound.
            Op Base_Of_Compound(Op op)
            {
                switch (op)
                {
                    case Op::OP_ADD_ASSIGN: return Op::OP_ADD;
                    case Op::OP_SUB_ASSIGN: return Op::OP_SUB;
                    case Op::OP_MUL_ASSIGN: return Op::OP_MUL;
                    case Op::OP_DIV_ASSIGN: return Op::OP_DIV;
                    default: return Op::UNKNOWN;
                }
            }

            bool Is_Literal_Node(const nodes::node& node)
            {
                return dynamic_cast<const nodes::IntegerLiteral*>(&node) ||
                       dynamic_cast<const nodes::FloatLiteral*>(&node) ||
                       dynamic_cast<const nodes::CharacterLiteral*>(&node) ||
                       dynamic_cast<const nodes::StringLiteral*>(&node) ||
                       dynamic_cast<const nodes::BooleanLiteral*>(&node) ||
                       dynamic_cast<const nodes::NullLiteral*>(&node) ||
                       dynamic_cast<const nodes::FormatLiteral*>(&node);
            }

            // An identifier is a ValueExpr that is not a literal.
            bool Identifier_Of(const nodes::node& node, std::string& name);

            bool Simple_Name(const nodes::Expr& expr, std::string& name)
            {
                if (const auto* primary = dynamic_cast<const nodes::PrimaryExpr*>(&expr))
                {
                    return primary->value && Identifier_Of(*primary->value, name);
                }
                if (const auto* postfix = dynamic_cast<const nodes::PostfixExpr*>(&expr))
                {
                    return postfix->parts.empty() && postfix->primary && Simple_Name(*postfix->primary, name);
                }
                return false;
            }

            bool Identifier_Of(const nodes::node& node, std::string& name)
            {
                if (Is_Literal_Node(node))
                {
                    return false;
                }
                if (const auto* expr = dynamic_cast<const nodes::Expr*>(&node))
                {
                    if (!dynamic_cast<const nodes::ValueExpr*>(&node))
                    {
                        return Simple_Name(*expr, name);
                    }
                }
                const auto* value = dynamic_cast<const nodes::ValueExpr*>(&node);
                if (!value || value->value.empty())
                {
                    return false;
                }
                name = value->value;
                return true;
            }

            bool Parse_Integer(const std::string& text, int64_t& out)
            {
                std::string clean;
                for (char c : text)
                {
                    if (c != '_')
                    {
                        clean += c;
                    }
                }
                if (clean.empty())
                {
                    return false;
                }
                char* end = nullptr;
                long long parsed = std::strtoll(clean.c_str(), &end, 0);
                if (end == clean.c_str() || *end != '\0')
                {
                    return false;
                }
                out = static_cast<int64_t>(parsed);
                return true;
            }

            // Decodes simple escape sequences (\n, \t, \r, \0, \\, \", \').
            bool Decode_Escape(char c, char& out)
            {
                switch (c)
                {
                    case 'n': out = '\n'; return true;
                    case 't': out = '\t'; return true;
                    case 'r': out = '\r'; return true;
                    case '0': out = '\0'; return true;
                    case '\\': out = '\\'; return true;
                    case '"': out = '"'; return true;
                    case '\'': out = '\''; return true;
                    default: return false;
                }
            }

            std::string Unescape(const std::string& raw)
            {
                std::string out;
                for (size_t i = 0; i < raw.size(); ++i)
                {
                    char decoded = raw[i];
                    if (raw[i] == '\\' && i + 1 < raw.size() && Decode_Escape(raw[i + 1], decoded))
                    {
                        ++i;
                    }
                    out += decoded;
                }
                return out;
            }

            bool Parse_Char(const std::string& text, int64_t& out)
            {
                std::string content = text;
                if (content.size() >= 2 && content.front() == '\'' && content.back() == '\'')
                {
                    content = content.substr(1, content.size() - 2);
                }
                if (content.size() == 1)
                {
                    out = static_cast<unsigned char>(content[0]);
                    return true;
                }
                if (content.size() == 2 && content[0] == '\\')
                {
                    char decoded = 0;
                    if (Decode_Escape(content[1], decoded))
                    {
                        out = static_cast<unsigned char>(decoded);
                        return true;
                    }
                }
                return false;
            }

            bool Parse_Boolean(const std::string& text, int64_t& out)
            {
                if (text == "True" || text == "true")
                {
                    out = 1;
                    return true;
                }
                if (text == "False" || text == "false")
                {
                    out = 0;
                    return true;
                }
                return false;
            }

            // Picks, among the candidates, the first function whose arity accepts the argument count.
            const Symbol* Select_Overload(const std::vector<Symbol*>& candidates, size_t argc)
            {
                for (const Symbol* candidate : candidates)
                {
                    if (candidate == nullptr || !candidate->Is_Function())
                    {
                        continue;
                    }
                    const nodes::FuncDecl* declaration = candidate->Function();
                    if (declaration == nullptr)
                    {
                        continue;
                    }
                    size_t total = declaration->params.size();
                    size_t required = 0;
                    for (const auto& param : declaration->params)
                    {
                        if (!param->default_value)
                        {
                            ++required;
                        }
                    }
                    if (argc >= required && argc <= total)
                    {
                        return candidate;
                    }
                }
                return nullptr;
            }

            std::string Join_Path(const std::vector<std::string>& path)
            {
                std::string out;
                for (size_t i = 0; i < path.size(); ++i)
                {
                    if (i > 0)
                    {
                        out += '.';
                    }
                    out += path[i];
                }
                return out;
            }
        }

        bool Constant_Integer(const nodes::Expr& expr, int64_t& out)
        {
            if (const auto* integer = dynamic_cast<const nodes::IntegerLiteral*>(&expr))
            {
                return Parse_Integer(integer->value, out);
            }
            if (const auto* character = dynamic_cast<const nodes::CharacterLiteral*>(&expr))
            {
                return Parse_Char(character->value, out);
            }
            if (const auto* boolean = dynamic_cast<const nodes::BooleanLiteral*>(&expr))
            {
                return Parse_Boolean(boolean->value, out);
            }
            if (const auto* primary = dynamic_cast<const nodes::PrimaryExpr*>(&expr))
            {
                const auto* inner = primary->value ? dynamic_cast<const nodes::Expr*>(primary->value.get()) : nullptr;
                return inner != nullptr && Constant_Integer(*inner, out);
            }
            return false;
        }

        ExpressionGen::ExpressionGen(FunctionState& fn) : __Fn(fn)
        {
        }

        void ExpressionGen::Attach(CallGen& calls)
        {
            __Calls = &calls;
        }

        std::optional<Value> ExpressionGen::Generate(const nodes::Expr& expr)
        {
            if (const auto* literal = dynamic_cast<const nodes::ValueExpr*>(&expr))
            {
                return Literal(*literal);
            }
            if (const auto* binary = dynamic_cast<const nodes::Binary*>(&expr))
            {
                return Binary(*binary);
            }
            if (const auto* unary = dynamic_cast<const nodes::UnaryExpr*>(&expr))
            {
                return Unary(*unary);
            }
            if (const auto* assignment = dynamic_cast<const nodes::AssignmentExpr*>(&expr))
            {
                return Assignment(*assignment);
            }
            if (const auto* postfix = dynamic_cast<const nodes::PostfixExpr*>(&expr))
            {
                return Postfix(*postfix);
            }
            if (const auto* unionid = dynamic_cast<const nodes::UnionidExpr*>(&expr))
            {
                std::optional<Value> operand = Generate(*unionid->operand);
                if (!operand)
                {
                    return std::nullopt;
                }
                if (!Is_Union_Type(operand->type))
                {
                    __Fn.Ctx().Error("unionid exige uma union");
                    Release(*operand);
                    return std::nullopt;
                }
                return Union_Id(std::move(*operand));
            }
            if (const auto* typeid_expr = dynamic_cast<const nodes::TypeidExpr*>(&expr))
            {
                if (!typeid_expr->type)
                {
                    __Fn.Ctx().Error("typeid sem tipo ainda não suportado pelo gerador de bytecode");
                    return std::nullopt;
                }
                return Typeid_Of(__Fn.Ctx().types.From_Type(*typeid_expr->type));
            }
            if (const auto* cast = dynamic_cast<const nodes::CastExpr*>(&expr))
            {
                return Cast(*cast);
            }
            if (const auto* primary = dynamic_cast<const nodes::PrimaryExpr*>(&expr))
            {
                if (primary->value)
                {
                    return Generate_Node(*primary->value);
                }
            }
            if (const auto* created = dynamic_cast<const nodes::NewExpr*>(&expr))
            {
                if (!created->is_array)
                {
                    return New_Object(*created);
                }
            }
            __Fn.Ctx().Error("expressão ainda não suportada pelo gerador de bytecode");
            return std::nullopt;
        }

        std::optional<Value> ExpressionGen::Generate_Node(const nodes::node& node)
        {
            if (const auto* await = dynamic_cast<const nodes::AwaitExpr*>(&node))
            {
                return Await(*await);
            }
            if (const auto* expr = dynamic_cast<const nodes::Expr*>(&node))
            {
                return Generate(*expr);
            }
            __Fn.Ctx().Error("nó não é uma expressão");
            return std::nullopt;
        }

        std::optional<Value> ExpressionGen::Await(const nodes::AwaitExpr& expr)
        {
            if (!expr.operand)
            {
                __Fn.Ctx().Error("await sem operando");
                return std::nullopt;
            }

            std::optional<Value> promise = Generate(*expr.operand);
            if (!promise)
            {
                return std::nullopt;
            }
            return Await_Value(std::move(*promise));
        }

        std::optional<Value> ExpressionGen::Await_Value(Value promise_value)
        {
            std::optional<Value> promise(std::move(promise_value));
            if (!promise->type.is_promise || !promise->type.promised || promise->reg == Reg::None)
            {
                __Fn.Ctx().Error("await exige um valor promise<T>");
                Release(*promise);
                return std::nullopt;
            }

            TypeInfo result_type = *promise->type.promised;
            TypeLayout result_layout = Layout_Of(result_type);
            bool is_char_array = result_type.base == LexerIds::CHAR && result_type.arrays == 1 &&
                                 result_type.pointers == 0 && result_type.references == 0;
            if (!result_layout.Is_Void() &&
                !is_char_array &&
                (result_layout.klass != ValueClass::Integer || result_layout.size > 4))
            {
                __Fn.Ctx().Error("await no backend Windows x86-64 só suporta void, char[] ou valores inteiros de "
                                 "até 32 bits");
                Release(*promise);
                return std::nullopt;
            }

            bool has_mut_args = !promise->type.async_mut_items.empty();
            if (has_mut_args &&
                promise->type.async_mut_indices.size() != promise->type.async_mut_items.size())
            {
                __Fn.Ctx().Error("metadados inconsistentes dos argumentos mutáveis da promise");
                Release(*promise);
                return std::nullopt;
            }

            std::optional<Value> result;
            TypeInfo ignored_type = TypeInfo::Primitive(LexerIds::ULONG);
            TypeLayout ignored_layout = Primitive_Layout(LexerIds::ULONG);
            std::optional<Value> task_result = result_layout.Is_Void()
                                                   ? Acquire_Value(ignored_type, ignored_layout)
                                                   : Acquire_Value(result_type, result_layout);
            if (!task_result)
            {
                Release(*promise);
                __Fn.Ctx().Error("sem registrador para concluir await");
                return std::nullopt;
            }

            __Fn.Emit().Emit(is_char_array ? opcodes::task_await_ptr : opcodes::task_await,
                             {Operand::Register(promise->reg), Operand::Register(task_result->reg)});
            if (is_char_array)
            {
                __Fn.Emit().Emit(opcodes::managed_retain, {Operand::Register(task_result->reg)});
                task_result->owns_managed_reference = true;
            }

            if (!has_mut_args)
            {
                Release(*promise);
                if (result_layout.Is_Void())
                {
                    Release(*task_result);
                    Value none;
                    none.type = result_type;
                    none.layout = result_layout;
                    return none;
                }
                task_result->type = result_type;
                task_result->layout = result_layout;
                return task_result;
            }

            Value tuple;
            tuple.type = TypeInfo::Tuple({});
            tuple.layout.klass = ValueClass::Aggregate;
            if (!result_layout.Is_Void())
            {
                tuple.items.push_back(*task_result);
            }
            else
            {
                Release(*task_result);
            }

            for (std::size_t i = 0; i < promise->type.async_mut_items.size(); ++i)
            {
                TypeInfo item_type = promise->type.async_mut_items[i];
                TypeLayout item_layout = Layout_Of(item_type);
                std::optional<Value> address = Acquire_Value(TypeInfo::Primitive(LexerIds::VOID), Pointer_Layout());
                if (!address)
                {
                    Release(*promise);
                    Release(tuple);
                    __Fn.Ctx().Error("sem registrador para ler argumento mutável após await");
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::task_getarg,
                                 {Operand::Register(address->reg), Operand::Register(promise->reg),
                                  Operand::Word(promise->type.async_mut_indices[i])});

                address->reg = Register_For_Layout(item_layout, Column_Of(address->reg));
                address->type = item_type;
                address->layout = item_layout;
                __Fn.Emit().Emit(opcodes::atomic_loadr,
                                 {Operand::Register(address->reg), Operand::Register(address->reg)});
                tuple.items.push_back(*address);
            }

            std::vector<TypeInfo> tuple_types;
            for (const Value& item : tuple.items)
            {
                tuple_types.push_back(item.type);
            }
            tuple.type = TypeInfo::Tuple(tuple_types);
            Release(*promise);
            return tuple;
        }

        // Field offsets are assigned in declaration order, each aligned to its own alignment.
        bool Instance_Layout(Context& ctx, const Symbol& klass, std::vector<InstanceField>& fields, uint32_t& size)
        {
            size = 0;
            fields.clear();
            const nodes::ClassDecl* decl = klass.Class();
            if (decl == nullptr || !decl->body)
            {
                return true;
            }

            for (const auto& member : decl->body->members)
            {
                if (!member || member->id != vysionc::AstIds::FIELD_DECL)
                {
                    continue;
                }
                const auto& field = static_cast<const nodes::FieldDecl&>(*member);
                if (field.is_static)
                {
                    continue;
                }
                if (!field.type)
                {
                    ctx.Error("campo sem tipo: " + field.name);
                    return false;
                }
                TypeLayout layout = Layout_Of(ctx.types.From_Type(*field.type));
                if (layout.size == 0 || layout.align == 0)
                {
                    ctx.Error("tipo de campo ainda não suportado: " + field.name);
                    return false;
                }
                uint32_t offset = (size + layout.align - 1) / layout.align * layout.align;
                InstanceField entry;
                entry.field = &field;
                entry.offset = offset;
                entry.layout = layout;
                fields.push_back(entry);
                size = offset + layout.size;
            }

            size = (size + 7) / 8 * 8;
            return true;
        }

        // Picks the first constructor whose parameters accept the given argument count.
        static const Symbol* Select_Constructor(const std::vector<Symbol*>& constructors, size_t argc)
        {
            for (const Symbol* candidate : constructors)
            {
                if (candidate == nullptr || candidate->declaration == nullptr)
                {
                    continue;
                }
                const auto* declaration = static_cast<const nodes::ConstructorDecl*>(candidate->declaration);
                size_t required = 0;
                for (const auto& parameter : declaration->params)
                {
                    if (!parameter->default_value)
                    {
                        ++required;
                    }
                }
                if (argc >= required && argc <= declaration->params.size())
                {
                    return candidate;
                }
            }
            return nullptr;
        }

        std::optional<Value> ExpressionGen::New_Object(const nodes::NewExpr& expr)
        {
            Context& ctx = __Fn.Ctx();
            TypeInfo type = ctx.types.From_Type(*expr.type);
            if (!type.klass || type.is_unknown)
            {
                ctx.Error("new de tipo desconhecido");
                return std::nullopt;
            }
            if (type.klass->is_static_class)
            {
                ctx.Error("não é possível criar instância de classe estática: " + type.klass->name);
                return std::nullopt;
            }

            std::vector<InstanceField> fields;
            uint32_t size = 0;
            if (!Instance_Layout(ctx, *type.klass, fields, size))
            {
                return std::nullopt;
            }
            bool has_initializers = false;
            for (const InstanceField& entry : fields)
            {
                if (entry.field->init)
                {
                    has_initializers = true;
                }
            }

            // Constructor selection: a declared constructor, or the implicit one when fields have initializers.
            std::vector<Symbol*> constructors;
            if (type.klass->body)
            {
                constructors = type.klass->body->Find_Local("<constructor>");
            }
            const Symbol* constructor = Select_Constructor(constructors, expr.args.size());
            if (!constructors.empty() && constructor == nullptr)
            {
                ctx.Error("nenhum construtor de '" + type.klass->name + "' aceita " +
                          std::to_string(expr.args.size()) + " argumento(s)");
                return std::nullopt;
            }
            if (constructors.empty() && !expr.args.empty())
            {
                ctx.Error("classe sem construtor declarado não aceita argumentos: " + type.klass->name);
                return std::nullopt;
            }

            std::optional<Reg> reg = __Fn.Temps().Acquire(8, false);
            if (!reg)
            {
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::obj_new, {Operand::Register(*reg), Operand::Immediate(size)});

            // The new object carries one owned reference, which is transferred to the local that stores it.
            Value result;
            result.reg = *reg;
            result.type = type;
            result.layout = Pointer_Layout();
            result.owned = true;
            result.owns_managed_reference = true;

            if (constructor != nullptr || has_initializers)
            {
                if (__Calls == nullptr)
                {
                    ctx.Error("new sem gerador de chamadas");
                    return std::nullopt;
                }
                Value receiver = result;
                receiver.owns_managed_reference = false;
                LabelId label = constructor != nullptr ? ctx.Function_Label(*constructor)
                                                       : Implicit_Constructor_Label(ctx, *type.klass);
                const nodes::ConstructorDecl* declaration =
                    constructor != nullptr ? static_cast<const nodes::ConstructorDecl*>(constructor->declaration)
                                           : nullptr;
                std::optional<Value> done = __Calls->Call_Constructor(label, declaration, expr.args, receiver);
                if (!done)
                {
                    return std::nullopt;
                }
                Release(*done);
            }
            return result;
        }

        std::optional<Value> ExpressionGen::Immediate(int64_t value, const TypeInfo& type)
        {
            TypeLayout layout = Layout_Of(type);
            std::optional<Value> result = Acquire_Value(type, layout);
            if (!result)
            {
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::movi, {Operand::Register(result->reg), Operand::Immediate(value)});
            return result;
        }

        std::optional<Value> ExpressionGen::Acquire_Value(const TypeInfo& type, const TypeLayout& layout)
        {
            if (!layout.Is_Scalar() || layout.klass == ValueClass::Float)
            {
                __Fn.Ctx().Error("tipo ainda não suportado em registrador");
                return std::nullopt;
            }
            std::optional<Reg> reg = __Fn.Temps().Acquire(layout.size, layout.is_signed);
            if (!reg)
            {
                __Fn.Ctx().Error("expressão complexa demais: sem registrador temporário livre");
                return std::nullopt;
            }
            Value value;
            value.reg = *reg;
            value.type = type;
            value.layout = layout;
            value.owned = true;
            return value;
        }

        std::optional<Value> ExpressionGen::Convert(Value value, const TypeLayout& target)
        {
            if (value.reg == Reg::None || !target.Is_Scalar())
            {
                __Fn.Ctx().Error("conversão entre tipos incompatíveis");
                return std::nullopt;
            }

            uint32_t from = Bytes_Of(value.reg);
            if (from == target.size)
            {
                value.layout = target;
                return value;
            }

            TypeInfo original = value.type;
            std::optional<Value> result = Acquire_Value(original, target);
            if (!result)
            {
                return std::nullopt;
            }

            opcodes op;
            if (target.size < from)
            {
                op = opcodes::trunc;
            }
            else
            {
                op = value.layout.is_signed ? opcodes::sext : opcodes::zext;
            }
            __Fn.Emit().Emit(op, {Operand::Register(result->reg), Operand::Register(value.reg)});
            Release(value);
            result->type = original;
            return result;
        }

        void ExpressionGen::Release(Value& value)
        {
            for (Value& item : value.items)
            {
                Release(item);
            }
            value.items.clear();
            if (value.owns_managed_reference && value.reg != Reg::None)
            {
                opcodes release = value.type.is_generator
                                      ? opcodes::iter_free
                                      : value.type.is_promise
                                            ? opcodes::task_release
                                            : opcodes::managed_release;
                __Fn.Emit().Emit(release, {Operand::Register(value.reg)});
                value.owns_managed_reference = false;
            }
            if (value.owned)
            {
                __Fn.Temps().Release(value.reg);
                value.owned = false;
            }
        }

        const SymbolInfo* ExpressionGen::Find_Global(const std::string& name, const Symbol** symbol) const
        {
            Context& ctx = __Fn.Ctx();
            std::vector<Symbol*> candidates;
            if (const Symbol* owner = __Fn.Owner())
            {
                candidates = ctx.resolver.Find_Members(*owner, name);
            }
            if (candidates.empty())
            {
                candidates = ctx.resolver.Find(name, ctx.resolver.Global()).symbols;
            }
            for (Symbol* candidate : candidates)
            {
                const SymbolInfo* info = ctx.symbols.Find(candidate);
                if (info != nullptr && info->kind == SymbolKind::Global)
                {
                    *symbol = candidate;
                    return info;
                }
            }
            return nullptr;
        }

        std::optional<Value> ExpressionGen::Load_Variable(const std::string& name, const nodes::node& /*origin*/)
        {
            if (LocalVariable* local = __Fn.Locals().Find(name))
            {
                TypeInfo value_type = local->type;
                TypeLayout value_layout = local->layout;
                if (local->type.is_atomic && local->type.atomic_value)
                {
                    value_type = *local->type.atomic_value;
                    value_layout = Layout_Of(value_type);
                    std::optional<Value> address = Address_Variable(name);
                    if (!address)
                    {
                        return std::nullopt;
                    }
                    std::optional<Value> value = Acquire_Value(value_type, value_layout);
                    if (!value)
                    {
                        Release(*address);
                        return std::nullopt;
                    }
                    __Fn.Emit().Emit(opcodes::atomic_loadr,
                                     {Operand::Register(value->reg), Operand::Register(address->reg)});
                    Release(*address);
                    value->type = local->type;
                    return value;
                }

                std::optional<Value> value = Acquire_Value(value_type, value_layout);
                if (!value)
                {
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::loadlocal,
                                 {Operand::Register(value->reg), Operand::Word(local->frame_offset)});
                if (local->type.is_promise)
                {
                    __Fn.Emit().Emit(opcodes::task_retain, {Operand::Register(value->reg)});
                    value->owns_managed_reference = true;
                }
                else if (Is_Managed_Char_Array(local->type) || Is_Managed_Instance(local->type))
                {
                    __Fn.Emit().Emit(opcodes::managed_retain, {Operand::Register(value->reg)});
                    value->owns_managed_reference = true;
                }
                return value;
            }

            const Symbol* symbol = nullptr;
            const SymbolInfo* info = Find_Global(name, &symbol);
            if (info != nullptr)
            {
                TypeInfo type = __Fn.Ctx().types.From_Symbol(*symbol);
                if (type.is_atomic && type.atomic_value)
                {
                    std::optional<Value> address = Address_Variable(name);
                    if (!address)
                    {
                        return std::nullopt;
                    }
                    TypeInfo inner = *type.atomic_value;
                    TypeLayout layout = Layout_Of(inner);
                    std::optional<Value> value = Acquire_Value(type, layout);
                    if (!value)
                    {
                        Release(*address);
                        return std::nullopt;
                    }
                    __Fn.Emit().Emit(opcodes::atomic_loadr,
                                     {Operand::Register(value->reg), Operand::Register(address->reg)});
                    Release(*address);
                    return value;
                }
                std::optional<Value> value = Acquire_Value(type, info->layout);
                if (!value)
                {
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::ld, {Operand::Register(value->reg),
                                               Operand::Reference(SectionKind::Data, info->data_offset)});
                if (type.is_promise)
                {
                    __Fn.Emit().Emit(opcodes::task_retain, {Operand::Register(value->reg)});
                    value->owns_managed_reference = true;
                }
                else if (Is_Managed_Char_Array(type))
                {
                    __Fn.Emit().Emit(opcodes::managed_retain, {Operand::Register(value->reg)});
                    value->owns_managed_reference = true;
                }
                return value;
            }

            __Fn.Ctx().Error("identificador não declarado: " + name);
            return std::nullopt;
        }

        std::optional<Value> ExpressionGen::Address_Variable(const std::string& name)
        {
            TypeInfo pointer_type = TypeInfo::Primitive(LexerIds::VOID);
            pointer_type.pointers = 1;
            TypeLayout layout = Pointer_Layout();
            std::optional<Value> address = Acquire_Value(pointer_type, layout);
            if (!address)
            {
                __Fn.Ctx().Error("sem registrador para endereço de argumento mutável: " + name);
                return std::nullopt;
            }

            if (LocalVariable* local = __Fn.Locals().Find(name))
            {
                if (local->is_reference)
                {
                    __Fn.Emit().Emit(opcodes::loadlocal,
                                     {Operand::Register(address->reg), Operand::Word(local->frame_offset)});
                }
                else
                {
                    __Fn.Emit().Emit(opcodes::localaddr,
                                     {Operand::Register(address->reg), Operand::Word(local->frame_offset)});
                }
                return address;
            }

            const Symbol* symbol = nullptr;
            const SymbolInfo* info = Find_Global(name, &symbol);
            if (info != nullptr)
            {
                __Fn.Emit().Emit(opcodes::ldi,
                                 {Operand::Register(address->reg),
                                  Operand::Reference(SectionKind::Data, info->data_offset,
                                                     OperandKind::Immediate)});
                return address;
            }

            Release(*address);
            __Fn.Ctx().Error("identificador não declarado: " + name);
            return std::nullopt;
        }

        bool ExpressionGen::Store_Variable(const std::string& name, Value& value, const nodes::node& /*origin*/)
        {
            if (LocalVariable* local = __Fn.Locals().Find(name))
            {
                // A member value stored in a union local is boxed first; the local takes the box's reference.
                if (Is_Union_Type(local->type) && !Is_Union_Type(value.type))
                {
                    std::optional<Value> boxed = Box_Union(value, local->type);
                    if (!boxed)
                    {
                        return false;
                    }
                    value = *boxed;
                }
                TypeLayout target_layout = local->type.is_atomic && local->type.atomic_value
                                               ? Layout_Of(*local->type.atomic_value)
                                               : local->layout;
                std::optional<Value> converted = Convert(value, target_layout);
                if (!converted)
                {
                    return false;
                }
                value = *converted;
                if (local->type.is_atomic)
                {
                    std::optional<Value> address = Address_Variable(name);
                    if (!address)
                    {
                        return false;
                    }
                    __Fn.Emit().Emit(opcodes::atomic_storer,
                                     {Operand::Register(address->reg), Operand::Register(value.reg)});
                    Release(*address);
                    return true;
                }
                if (local->type.is_promise && value.type.is_promise)
                {
                    local->type = value.type;
                }
                if (local->type.is_promise && local->is_initialized)
                {
                    std::optional<Value> previous = Acquire_Value(local->type, local->layout);
                    if (!previous)
                    {
                        return false;
                    }
                    __Fn.Emit().Emit(opcodes::loadlocal,
                                     {Operand::Register(previous->reg), Operand::Word(local->frame_offset)});
                    __Fn.Emit().Emit(opcodes::task_release, {Operand::Register(previous->reg)});
                    Release(*previous);
                }
                else if ((Is_Managed_Char_Array(local->type) || local->owns_instance) && local->is_initialized)
                {
                    std::optional<Value> previous = Acquire_Value(local->type, local->layout);
                    if (!previous)
                    {
                        return false;
                    }
                    __Fn.Emit().Emit(opcodes::loadlocal,
                                     {Operand::Register(previous->reg), Operand::Word(local->frame_offset)});
                    __Fn.Emit().Emit(opcodes::managed_release, {Operand::Register(previous->reg)});
                    Release(*previous);
                }
                __Fn.Emit().Emit(opcodes::storelocal,
                                 {Operand::Word(local->frame_offset), Operand::Register(value.reg)});
                local->is_initialized = true;
                value.owns_managed_reference = false;
                return true;
            }

            const Symbol* symbol = nullptr;
            const SymbolInfo* info = Find_Global(name, &symbol);
            if (info != nullptr)
            {
                TypeInfo type = __Fn.Ctx().types.From_Symbol(*symbol);
                TypeLayout target_layout = type.is_atomic && type.atomic_value
                                               ? Layout_Of(*type.atomic_value)
                                               : info->layout;
                std::optional<Value> converted = Convert(value, target_layout);
                if (!converted)
                {
                    return false;
                }
                value = *converted;
                if (type.is_atomic)
                {
                    std::optional<Value> address = Address_Variable(name);
                    if (!address)
                    {
                        return false;
                    }
                    __Fn.Emit().Emit(opcodes::atomic_storer,
                                     {Operand::Register(address->reg), Operand::Register(value.reg)});
                    Release(*address);
                    return true;
                }
                if (Is_Managed_Char_Array(type))
                {
                    std::optional<Value> previous = Acquire_Value(type, info->layout);
                    if (!previous)
                    {
                        return false;
                    }
                    __Fn.Emit().Emit(opcodes::ld,
                                     {Operand::Register(previous->reg),
                                      Operand::Reference(SectionKind::Data, info->data_offset)});
                    __Fn.Emit().Emit(opcodes::managed_release, {Operand::Register(previous->reg)});
                    Release(*previous);
                }
                __Fn.Emit().Emit(opcodes::wr, {Operand::Reference(SectionKind::Data, info->data_offset),
                                               Operand::Register(value.reg)});
                value.owns_managed_reference = false;
                return true;
            }

            __Fn.Ctx().Error("atribuição a identificador não declarado: " + name);
            return false;
        }

        std::optional<Value> ExpressionGen::Literal(const nodes::ValueExpr& literal)
        {
            if (dynamic_cast<const nodes::IntegerLiteral*>(&literal))
            {
                int64_t value = 0;
                if (!Parse_Integer(literal.value, value))
                {
                    __Fn.Ctx().Error("literal inteiro inválido: " + literal.value);
                    return std::nullopt;
                }
                bool fits_int = value >= INT32_MIN && value <= INT32_MAX;
                return Immediate(value, TypeInfo::Primitive(fits_int ? LexerIds::INT : LexerIds::LONG));
            }
            if (dynamic_cast<const nodes::CharacterLiteral*>(&literal))
            {
                int64_t value = 0;
                if (!Parse_Char(literal.value, value))
                {
                    __Fn.Ctx().Error("literal char inválido: " + literal.value);
                    return std::nullopt;
                }
                return Immediate(value, TypeInfo::Primitive(LexerIds::CHAR));
            }
            if (dynamic_cast<const nodes::BooleanLiteral*>(&literal))
            {
                int64_t value = 0;
                if (!Parse_Boolean(literal.value, value))
                {
                    __Fn.Ctx().Error("literal bool inválido: " + literal.value);
                    return std::nullopt;
                }
                return Immediate(value, TypeInfo::Primitive(LexerIds::BOOLEAN));
            }
            if (dynamic_cast<const nodes::NullLiteral*>(&literal))
            {
                return Immediate(0, TypeInfo::Null());
            }
            if (dynamic_cast<const nodes::StringLiteral*>(&literal))
            {
                return String_Literal(literal.value);
            }
            if (dynamic_cast<const nodes::FloatLiteral*>(&literal) ||
                dynamic_cast<const nodes::FormatLiteral*>(&literal))
            {
                __Fn.Ctx().Error("literal de ponto flutuante ou formato ainda não suportado");
                return std::nullopt;
            }
            // Simple identifier.
            return Load_Variable(literal.value, literal);
        }

        std::optional<Value> ExpressionGen::String_Literal(const std::string& raw)
        {
            std::string text = raw;
            if (text.size() >= 2 && text.front() == '"' && text.back() == '"')
            {
                text = text.substr(1, text.size() - 2);
            }
            std::string decoded = Unescape(text);

            // Layout in .ro: immortal reference count, length, bytes and a null terminator.
            // The pointer points to the bytes, right after the 16-byte header.
            std::vector<uint8_t> bytes;
            for (int i = 0; i < 8; ++i)
            {
                bytes.push_back(0xFF);
            }
            uint64_t length = decoded.size();
            for (int i = 0; i < 8; ++i)
            {
                bytes.push_back(static_cast<uint8_t>((length >> (8 * i)) & 0xFF));
            }
            bytes.insert(bytes.end(), decoded.begin(), decoded.end());
            bytes.push_back(0);

            Section& readonly = __Fn.Ctx().image.Get(SectionKind::ReadOnly);
            uint32_t offset = readonly.Append_Element(bytes, "str") + 16;

            TypeInfo type;
            type.base = LexerIds::CHAR;
            type.arrays = 1;
            type.is_unknown = false;

            std::optional<Value> value = Acquire_Value(type, Pointer_Layout());
            if (!value)
            {
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::ldi, {Operand::Register(value->reg),
                                            Operand::Reference(SectionKind::ReadOnly, offset,
                                                               OperandKind::Immediate)});
            value->owns_managed_reference = true;
            return value;
        }

        std::optional<Value> ExpressionGen::Binary(const nodes::Binary& expr)
        {
            // Flat sequence of operands and operators -> postfix notation (shunting-yard).
            struct Token
            {
                bool is_op;
                size_t operand;
                Op op;
            };

            std::vector<Token> output;
            std::vector<Op> stack;
            for (size_t i = 0; i < expr.operands.size(); ++i)
            {
                output.push_back(Token{false, i, Op::UNKNOWN});
                if (i < expr.ops.size())
                {
                    Op current = expr.ops[i];
                    if (Precedence(current) == 0)
                    {
                        __Fn.Ctx().Error("operador binário desconhecido");
                        return std::nullopt;
                    }
                    while (!stack.empty() && Precedence(stack.back()) >= Precedence(current))
                    {
                        output.push_back(Token{true, 0, stack.back()});
                        stack.pop_back();
                    }
                    stack.push_back(current);
                }
            }
            while (!stack.empty())
            {
                output.push_back(Token{true, 0, stack.back()});
                stack.pop_back();
            }

            std::vector<Value> values;
            for (const Token& token : output)
            {
                if (!token.is_op)
                {
                    std::optional<Value> operand = Generate(*expr.operands[token.operand]);
                    if (!operand)
                    {
                        return std::nullopt;
                    }
                    values.push_back(*operand);
                    continue;
                }

                if (values.size() < 2)
                {
                    __Fn.Ctx().Error("expressão binária malformada");
                    return std::nullopt;
                }
                Value right = values.back();
                values.pop_back();
                Value left = values.back();
                values.pop_back();

                std::optional<Value> combined = Apply(token.op, left, right, expr);
                if (!combined)
                {
                    return std::nullopt;
                }
                values.push_back(*combined);
            }

            if (values.size() != 1)
            {
                __Fn.Ctx().Error("expressão binária malformada");
                return std::nullopt;
            }
            return values.back();
        }

        std::optional<Value> ExpressionGen::Apply(LexerIds op, Value left, Value right, const nodes::node& /*origin*/)
        {
            Context& ctx = __Fn.Ctx();
            Emitter& emitter = __Fn.Emit();

            if (Is_Logical(op))
            {
                std::optional<Value> l = Normalize_Boolean(left);
                if (!l)
                {
                    return std::nullopt;
                }
                std::optional<Value> r = Normalize_Boolean(right);
                if (!r)
                {
                    return std::nullopt;
                }
                emitter.Emit(op == Op::OP_LOGICAL_AND ? opcodes::andx : opcodes::orx,
                             {Operand::Register(l->reg), Operand::Register(r->reg)});
                Release(*r);
                return l;
            }

            bool valid = true;
            TypeInfo result_type = ctx.types.Binary(left.type, right.type, op, valid);
            if (!valid)
            {
                ctx.Error("operação inválida entre os tipos das operandas");
                return std::nullopt;
            }

            bool comparison = Is_Comparison(op);
            TypeLayout work = left.layout.size >= right.layout.size ? left.layout : right.layout;
            if (!work.Is_Scalar() || work.klass == ValueClass::Float || work.size == 0)
            {
                ctx.Error("operação em tipo ainda não suportado");
                return std::nullopt;
            }

            std::optional<Value> l = Convert(left, work);
            if (!l)
            {
                return std::nullopt;
            }
            std::optional<Value> r = Convert(right, work);
            if (!r)
            {
                return std::nullopt;
            }

            Value a = *l;
            Value b = *r;
            emitter.Emit(comparison ? Compare_Opcode(op) : Arithmetic_Opcode(op, work.is_signed),
                         {Operand::Register(a.reg), Operand::Register(b.reg)});
            Release(b);

            if (comparison)
            {
                a.type = TypeInfo::Primitive(LexerIds::BOOLEAN);
                return Convert(a, Primitive_Layout(LexerIds::BOOLEAN));
            }

            TypeLayout result_layout = Layout_Of(result_type);
            if (!result_layout.Is_Scalar())
            {
                result_layout = work;
            }
            a.type = result_type;
            return Convert(a, result_layout);
        }

        std::optional<Value> ExpressionGen::Normalize_Boolean(Value value)
        {
            std::optional<Value> zero = Acquire_Value(value.type, value.layout);
            if (!zero)
            {
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::movi, {Operand::Register(zero->reg), Operand::Immediate(0)});
            __Fn.Emit().Emit(opcodes::cmpne, {Operand::Register(value.reg), Operand::Register(zero->reg)});
            Release(*zero);

            value.type = TypeInfo::Primitive(LexerIds::BOOLEAN);
            return Convert(value, Primitive_Layout(LexerIds::BOOLEAN));
        }

        std::optional<Value> ExpressionGen::Logical_Not(Value operand)
        {
            std::optional<Value> zero = Acquire_Value(operand.type, operand.layout);
            if (!zero)
            {
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::movi, {Operand::Register(zero->reg), Operand::Immediate(0)});
            __Fn.Emit().Emit(opcodes::cmpeq, {Operand::Register(operand.reg), Operand::Register(zero->reg)});
            Release(*zero);

            operand.type = TypeInfo::Primitive(LexerIds::BOOLEAN);
            return Convert(operand, Primitive_Layout(LexerIds::BOOLEAN));
        }

        std::optional<Value> ExpressionGen::Unary(const nodes::UnaryExpr& expr)
        {
            std::optional<Value> operand = Generate(*expr.operand);
            if (!operand)
            {
                return std::nullopt;
            }

            switch (expr.op)
            {
                case Op::OP_LOGICAL_NOT:
                    return Logical_Not(*operand);
                case Op::OP_SUB:
                    __Fn.Emit().Emit(opcodes::neg, {Operand::Register(operand->reg)});
                    return operand;
                case Op::OP_ADD:
                    return operand;
                case Op::OP_BITWISE_NOT:
                    __Fn.Emit().Emit(opcodes::not_, {Operand::Register(operand->reg)});
                    return operand;
                default:
                    __Fn.Ctx().Error("operador unário ainda não suportado");
                    Release(*operand);
                    return std::nullopt;
            }
        }

        bool ExpressionGen::Simple_Variable(const nodes::Expr& expr, std::string& name)
        {
            return Simple_Name(expr, name);
        }

        std::optional<Value> ExpressionGen::Assignment(const nodes::AssignmentExpr& expr)
        {
            std::string name;
            if (!Simple_Name(*expr.target, name))
            {
                __Fn.Ctx().Error("atribuição a expressão complexa ainda não suportada");
                return std::nullopt;
            }

            std::optional<Value> rhs = Generate(*expr.value);
            if (!rhs)
            {
                return std::nullopt;
            }
            Value result = std::move(*rhs);
            rhs->reg = Reg::None;
            rhs->owned = false;
            rhs->owns_managed_reference = false;

            if (expr.op != Op::OP_ASSIGN)
            {
                Op base = Base_Of_Compound(expr.op);
                if (base == Op::UNKNOWN)
                {
                    __Fn.Ctx().Error("operador de atribuição ainda não suportado");
                    return std::nullopt;
                }
                std::optional<Value> current = Load_Variable(name, expr);
                if (!current)
                {
                    return std::nullopt;
                }
                std::optional<Value> combined = Apply(base, *current, result, expr);
                if (!combined)
                {
                    return std::nullopt;
                }
                result = *combined;
            }

            bool managed_target = false;
            if (LocalVariable* local = __Fn.Locals().Find(name))
            {
                managed_target = local->type.is_promise || Is_Managed_Char_Array(local->type);
            }
            else
            {
                const Symbol* symbol = nullptr;
                if (Find_Global(name, &symbol) != nullptr && symbol != nullptr)
                {
                    TypeInfo type = __Fn.Ctx().types.From_Symbol(*symbol);
                    managed_target = type.is_promise || Is_Managed_Char_Array(type);
                }
            }

            if (!Store_Variable(name, result, expr))
            {
                Release(result);
                return std::nullopt;
            }
            if (managed_target)
            {
                Release(result);
                return Load_Variable(name, expr);
            }
            return result;
        }

        std::optional<Value> ExpressionGen::Postfix(const nodes::PostfixExpr& expr)
        {
            if (!expr.primary)
            {
                __Fn.Ctx().Error("expressão pós-fixa sem operando");
                return std::nullopt;
            }

            std::string first;
            if (!Simple_Name(*expr.primary, first))
            {
                if (expr.parts.empty())
                {
                    return Generate(*expr.primary);
                }
                __Fn.Ctx().Error("encadeamento sobre expressão ainda não suportado");
                return std::nullopt;
            }

            if (first == "yield" && expr.parts.size() == 2)
            {
                const auto* member = dynamic_cast<const nodes::MemberExpr*>(expr.parts[0].get());
                const auto* call = dynamic_cast<const nodes::CallExpr*>(expr.parts[1].get());
                if (member && member->name == "back" && call && call->args.empty())
                {
                    LocalVariable* binding = __Fn.Locals().Find_Generator_Binding();
                    if (binding == nullptr)
                    {
                        __Fn.Ctx().Error("'yield.back()' não possui um generator ativo");
                        return std::nullopt;
                    }
                    return Load_Variable(binding->name, expr);
                }
            }

            // Name path (a.b.c) optionally followed by a call.
            // Simple_Name joins a qualified name with "::"; the path needs one entry per segment.
            std::vector<std::string> path;
            for (std::size_t start = 0;;)
            {
                std::size_t sep = first.find("::", start);
                path.push_back(first.substr(start, sep == std::string::npos ? std::string::npos : sep - start));
                if (sep == std::string::npos)
                {
                    break;
                }
                start = sep + 2;
            }
            size_t i = 0;
            for (; i < expr.parts.size(); ++i)
            {
                const auto* member = dynamic_cast<const nodes::MemberExpr*>(expr.parts[i].get());
                if (member == nullptr)
                {
                    break;
                }
                path.push_back(member->name);
            }

            if (i == expr.parts.size())
            {
                if (path.size() == 1)
                {
                    return Load_Variable(first, expr);
                }
                __Fn.Ctx().Error("acesso a membro ainda não suportado: " + Join_Path(path));
                return std::nullopt;
            }

            const auto* call = dynamic_cast<const nodes::CallExpr*>(expr.parts[i].get());
            if (call == nullptr || i + 1 != expr.parts.size())
            {
                __Fn.Ctx().Error("encadeamento de chamadas ainda não suportado");
                return std::nullopt;
            }
            if (__Calls == nullptr)
            {
                __Fn.Ctx().Error("gerador de chamadas não associado");
                return std::nullopt;
            }

            std::vector<const nodes::Expr*> args;
            for (const auto& argument : call->args)
            {
                args.push_back(argument.get());
            }

            const Context& ctx = __Fn.Ctx();
            if (path.size() == 2)
            {
                TypeInfo receiver_type;
                if (LocalVariable* local = __Fn.Locals().Find(path[0]))
                {
                    receiver_type = local->type;
                }
                else
                {
                    const Symbol* variable = nullptr;
                    if (Find_Global(path[0], &variable) != nullptr)
                    {
                        receiver_type = ctx.types.From_Symbol(*variable);
                    }
                }

                if (receiver_type.is_atomic && receiver_type.atomic_value)
                {
                    const std::string& method = path[1];
                    TypeInfo inner = *receiver_type.atomic_value;
                    TypeLayout layout = Layout_Of(inner);
                    std::size_t expected = method == "load" ? 0 : 1;
                    if ((method != "load" && method != "store" &&
                         method != "fetch_add" && method != "fetch_sub") ||
                        args.size() != expected)
                    {
                        __Fn.Ctx().Error("método atomic<T> inexistente ou com quantidade de argumentos inválida");
                        return std::nullopt;
                    }

                    std::optional<Value> address = Address_Variable(path[0]);
                    if (!address)
                    {
                        return std::nullopt;
                    }
                    if (method == "load")
                    {
                        std::optional<Value> value = Acquire_Value(inner, layout);
                        if (!value)
                        {
                            Release(*address);
                            return std::nullopt;
                        }
                        __Fn.Emit().Emit(opcodes::atomic_loadr,
                                         {Operand::Register(value->reg), Operand::Register(address->reg)});
                        Release(*address);
                        return value;
                    }

                    std::optional<Value> argument = Generate(*args[0]);
                    if (!argument)
                    {
                        Release(*address);
                        return std::nullopt;
                    }
                    std::optional<Value> converted = Convert(*argument, layout);
                    if (!converted)
                    {
                        Release(*address);
                        return std::nullopt;
                    }
                    if (method == "store")
                    {
                        __Fn.Emit().Emit(opcodes::atomic_storer,
                                         {Operand::Register(address->reg), Operand::Register(converted->reg)});
                        Release(*address);
                        Release(*converted);
                        Value none;
                        none.type = TypeInfo::Primitive(LexerIds::VOID);
                        none.layout = Primitive_Layout(LexerIds::VOID);
                        return none;
                    }

                    std::optional<Value> result = Acquire_Value(inner, layout);
                    if (!result)
                    {
                        Release(*address);
                        Release(*converted);
                        return std::nullopt;
                    }
                    __Fn.Emit().Emit(method == "fetch_add" ? opcodes::atomic_addr : opcodes::atomic_subr,
                                     {Operand::Register(result->reg), Operand::Register(address->reg),
                                      Operand::Register(converted->reg)});
                    Release(*address);
                    Release(*converted);
                    return result;
                }
            }

            // Hello.size(): the length of a char[] is the u64 stored right before its bytes (.ro layout).
            if (path.size() == 2 && path[1] == "size" && args.empty())
            {
                std::optional<Value> pointer = Load_Variable(path[0], expr);
                if (!pointer)
                {
                    return std::nullopt;
                }
                if (pointer->type.arrays == 0)
                {
                    __Fn.Ctx().Error(path[0] + ".size() só existe em arrays");
                    return std::nullopt;
                }
                std::optional<Value> minus_eight = Immediate(-8, TypeInfo::Primitive(LexerIds::LONG));
                if (!minus_eight)
                {
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::addx, {Operand::Register(pointer->reg), Operand::Register(minus_eight->reg)});
                Release(*minus_eight);
                __Fn.Emit().Emit(opcodes::ldr, {Operand::Register(pointer->reg), Operand::Register(pointer->reg)});
                pointer->type = TypeInfo{};
                pointer->type.base = LexerIds::INT;
                pointer->type.is_unknown = false;
                pointer->layout = Primitive_Layout(LexerIds::INT);
                return pointer;
            }

            // obj.m(args) and this.m(args): a method of the class of a variable (or of 'this').
            if (path.size() == 2)
            {
                TypeInfo receiver_type;
                if (LocalVariable* local = __Fn.Locals().Find(path[0]))
                {
                    receiver_type = local->type;
                }
                else
                {
                    const Symbol* variable = nullptr;
                    if (Find_Global(path[0], &variable) != nullptr && variable != nullptr)
                    {
                        receiver_type = ctx.types.From_Symbol(*variable);
                    }
                }

                if (receiver_type.klass != nullptr && !receiver_type.is_atomic && receiver_type.pointers == 0 &&
                    receiver_type.arrays == 0)
                {
                    std::vector<Symbol*> members = ctx.resolver.Find_Members(*receiver_type.klass, path[1]);
                    const Symbol* method = Select_Overload(members, args.size());
                    if (method == nullptr)
                    {
                        __Fn.Ctx().Error("método inexistente ou aridade incompatível: " + Join_Path(path) +
                                         " (campos e propriedades ainda não são suportados pelo gerador)");
                        return std::nullopt;
                    }
                    if (method->is_static)
                    {
                        return __Calls->Call_Function(*method, args, expr);
                    }
                    std::optional<Value> receiver = Load_Variable(path[0], expr);
                    if (!receiver)
                    {
                        return std::nullopt;
                    }
                    return __Calls->Call_Function(*method, args, expr, &*receiver);
                }
            }

            std::vector<Symbol*> candidates;
            if (path.size() == 1)
            {
                // Members of the owning class first (including inherited), then the global scope.
                if (const Symbol* owner = __Fn.Owner())
                {
                    candidates = ctx.resolver.Find_Members(*owner, path[0]);
                }
                if (candidates.empty())
                {
                    candidates = ctx.resolver.Find(path[0], ctx.resolver.Global()).symbols;
                }
            }
            else
            {
                candidates = ctx.resolver.Resolve_Path(path, ctx.resolver.Global());
            }

            const Symbol* target = Select_Overload(candidates, args.size());
            if (target == nullptr)
            {
                __Fn.Ctx().Error("função não declarada ou aridade incompatível: " + Join_Path(path));
                return std::nullopt;
            }
            // A bare call to an instance method inside an instance method passes 'this' as receiver.
            if (target->owner != nullptr && !target->is_static)
            {
                if (__Fn.Locals().Find("this") == nullptr)
                {
                    __Fn.Ctx().Error("método de instância chamado sem receptor: " + Join_Path(path));
                    return std::nullopt;
                }
                std::optional<Value> self = Load_Variable("this", expr);
                if (!self)
                {
                    return std::nullopt;
                }
                return __Calls->Call_Function(*target, args, expr, &*self);
            }
            return __Calls->Call_Function(*target, args, expr);
        }

        std::optional<Value> ExpressionGen::Cast(const nodes::CastExpr& expr)
        {
            TypeInfo target = __Fn.Ctx().types.From_Type(*expr.target);
            std::optional<Value> operand = Generate(*expr.operand);
            if (!operand)
            {
                return std::nullopt;
            }
            if (Is_Union_Type(operand->type) && !Is_Union_Type(target))
            {
                return Union_Member(*operand, target);
            }
            if (Is_Union_Type(target) && !Is_Union_Type(operand->type))
            {
                return Box_Union(*operand, target);
            }
            std::optional<Value> converted = Convert(*operand, Layout_Of(target));
            if (!converted)
            {
                return std::nullopt;
            }
            converted->type = target;
            return converted;
        }
    }
}

namespace vysionc
{
    namespace bytegen
    {
        namespace
        {
            constexpr int64_t kUnionBlockBytes = 16;   // tag (8) + payload (8)
            constexpr int32_t kUnionTagOffset = 0;
            constexpr int32_t kUnionPayloadOffset = 8;
        }

        // Reads one 8-byte field of a union block. Does not release the union value.
        std::optional<Value> ExpressionGen::Union_Field(Value union_value, int32_t offset, const TypeInfo& type)
        {
            std::optional<Value> field = Acquire_Value(type, Primitive_Layout(LexerIds::ULONG));
            if (!field)
            {
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::getfield, {Operand::Register(field->reg), Operand::Register(union_value.reg),
                                                 Operand::Word(static_cast<uint32_t>(offset))});
            return field;
        }

        std::optional<Value> ExpressionGen::Typeid_Of(const TypeInfo& type)
        {
            std::optional<Value> id = Acquire_Value(TypeInfo::Primitive(LexerIds::ULONG), Primitive_Layout(LexerIds::ULONG));
            if (!id)
            {
                return std::nullopt;
            }
            uint32_t type_id = __Fn.Ctx().Type_Id(type);
            __Fn.Emit().Emit(opcodes::movi, {Operand::Register(id->reg), Operand::Immediate(type_id)});
            return id;
        }

        std::optional<Value> ExpressionGen::Union_Id(Value union_value)
        {
            std::optional<Value> tag = Union_Field(union_value, kUnionTagOffset, TypeInfo::Primitive(LexerIds::ULONG));
            Release(union_value);
            return tag;
        }

        // Stores a member value in a new union block. The member is chosen by exact type, or by the
        // only member that accepts the value implicitly.
        std::optional<Value> ExpressionGen::Box_Union(Value value, const TypeInfo& union_type)
        {
            Context& ctx = __Fn.Ctx();
            std::vector<TypeInfo> members = ctx.types.Union_Members(*union_type.klass);

            const TypeInfo* chosen = nullptr;
            for (const TypeInfo& member : members)
            {
                if (value.type.Same_As(member))
                {
                    chosen = &member;
                    break;
                }
            }
            if (chosen == nullptr)
            {
                const TypeInfo* implicit = nullptr;
                int matches = 0;
                for (const TypeInfo& member : members)
                {
                    if (ctx.types.Convert(value.type, member) == Conversion::Implicit)
                    {
                        implicit = &member;
                        ++matches;
                    }
                }
                chosen = matches == 1 ? implicit : nullptr;
            }
            if (chosen == nullptr)
            {
                ctx.Error("valor não pertence à union '" + union_type.klass->name + "'");
                Release(value);
                return std::nullopt;
            }

            TypeLayout member_layout = Layout_Of(*chosen);
            if (!member_layout.Is_Scalar() || member_layout.klass == ValueClass::Float || member_layout.size > 8)
            {
                ctx.Error("membro de union ainda não suportado pelo backend: " + ctx.types.To_String(*chosen));
                Release(value);
                return std::nullopt;
            }

            std::optional<Value> payload = Convert(value, member_layout);
            if (!payload)
            {
                return std::nullopt;
            }
            if (member_layout.size < 8)
            {
                payload = Convert(*payload, Primitive_Layout(LexerIds::LONG));
                if (!payload)
                {
                    return std::nullopt;
                }
            }

            std::optional<Reg> block = __Fn.Temps().Acquire(8, false);
            if (!block)
            {
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::obj_new, {Operand::Register(*block), Operand::Immediate(kUnionBlockBytes)});

            std::optional<Value> tag = Typeid_Of(*chosen);
            if (!tag)
            {
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::setfield, {Operand::Register(*block), Operand::Word(kUnionTagOffset),
                                                 Operand::Register(tag->reg)});
            __Fn.Emit().Emit(opcodes::setfield, {Operand::Register(*block), Operand::Word(kUnionPayloadOffset),
                                                 Operand::Register(payload->reg)});
            Release(*tag);
            Release(*payload);

            Value result;
            result.reg = *block;
            result.type = union_type;
            result.layout = Pointer_Layout();
            result.owned = true;
            result.owns_managed_reference = true;
            return result;
        }

        // cast<T>(union): the block's tag must name T; otherwise the program ends with code 1.
        // Registers are reused so that a cast needs at most three live temporaries at once.
        std::optional<Value> ExpressionGen::Union_Member(Value union_value, const TypeInfo& member)
        {
            Context& ctx = __Fn.Ctx();
            Emitter& emitter = __Fn.Emit();

            std::optional<Value> tag = Union_Field(union_value, kUnionTagOffset, TypeInfo::Primitive(LexerIds::ULONG));
            if (!tag)
            {
                Release(union_value);
                return std::nullopt;
            }
            std::optional<Value> expected = Typeid_Of(member);
            if (!expected)
            {
                Release(*tag);
                Release(union_value);
                return std::nullopt;
            }

            LabelId match = ctx.labels.Create("union.match");
            emitter.Emit(opcodes::cmpeq, {Operand::Register(tag->reg), Operand::Register(expected->reg)});
            emitter.Emit(opcodes::test, {Operand::Register(tag->reg)});
            Release(*tag);
            // The expected id is no longer needed: its register holds the exit code on the mismatch path.
            emitter.Emit(opcodes::jnz, {Operand::Label(match)});
            emitter.Emit(opcodes::movi, {Operand::Register(expected->reg), Operand::Immediate(1)});
            emitter.Emit(opcodes::exit, {Operand::Register(expected->reg)});
            Release(*expected);
            emitter.Bind(match);

            std::optional<Value> payload = Union_Field(union_value, kUnionPayloadOffset, TypeInfo::Primitive(LexerIds::ULONG));
            Release(union_value);
            if (!payload)
            {
                return std::nullopt;
            }
            std::optional<Value> result = Convert(*payload, Layout_Of(member));
            if (!result)
            {
                return std::nullopt;
            }
            result->type = member;
            return result;
        }
    }
}
