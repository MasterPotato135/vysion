#include <cstring>
#include <set>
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
                    bool open_ended = !declaration->params.empty() && declaration->params.back() &&
                                      declaration->params.back()->is_varg;
                    for (const auto& param : declaration->params)
                    {
                        // vargs takes any number of extra arguments and never requires one.
                        if (!param->default_value && !param->is_varg)
                        {
                            ++required;
                        }
                    }
                    if (argc >= required && (argc <= total || open_ended))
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
            if (const auto* required = dynamic_cast<const nodes::RequireExpr*>(&expr))
            {
                if (!required->path)
                {
                    __Fn.Ctx().Error("require sem caminho");
                    return std::nullopt;
                }
                std::optional<Value> path;
                if (const auto* name = dynamic_cast<const nodes::ValueExpr*>(required->path.get()))
                {
                    if (LocalVariable* local = __Fn.Locals().Find(name->value);
                        local && local->type.is_const && !local->constant_string_literal.empty())
                    {
                        std::string path_text = local->constant_string_literal;
                        const std::size_t end = path_text.size() >= 2 && path_text.back() == '"'
                                                    ? path_text.size() - 1 : path_text.size();
                        if (end >= 4 && path_text[end - 4] == '.' &&
                            (path_text.compare(end - 3, 3, "vms") == 0 || path_text.compare(end - 3, 3, "vsm") == 0))
                            path_text.replace(end - 3, 3, "dll");
                        path = String_Literal(path_text);
                    }
                }
                if (!path) path = Generate(*required->path);
                if (!path) return std::nullopt;
                TypeInfo module_type;
                module_type.base = LexerIds::VOID;
                module_type.is_unknown = false;
                module_type.is_module = true;
                std::optional<Value> module = Acquire_Value(module_type, Pointer_Layout());
                if (!module)
                {
                    Release(*path);
                    __Fn.Ctx().Error("sem registrador para require(path)");
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::module_load,
                                 {Operand::Register(module->reg), Operand::Register(path->reg)});
                Release(*path);
                return module;
            }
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
            if (const auto* pull = dynamic_cast<const nodes::PullExpr*>(&expr))
            {
                return Pull(*pull);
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
                if(typeid_expr->expr)
                {
                    const auto* postfix = dynamic_cast<const nodes::PostfixExpr*>(typeid_expr->expr.get());
                    std::string name;
                    const FunctionState::VargsSlots* vargs = __Fn.Vargs();
                    if(postfix && postfix->parts.size() == 1 && postfix->primary &&
                       Simple_Name(*postfix->primary, name) && vargs && vargs->name == name)
                    {
                        if(const auto* index = dynamic_cast<const nodes::IndexExpr*>(postfix->parts[0].get()))
                        {
                            return Vargs_Index(name, *index->index, true);
                        }
                    }
                    std::optional<Value> value = Generate(*typeid_expr->expr);
                    if(!value)
                    {
                        return std::nullopt;
                    }
                    TypeInfo type = value->type;
                    Release(*value);
                    return Typeid_Of(type);
                }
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
                if(created->is_array)
                {
                    return New_Array(*created);
                }
                if(!created->type)
                {
                    __Fn.Ctx().Error("new sem tipo");
                    return std::nullopt;
                }
                TypeInfo created_type = __Fn.Ctx().types.From_Type(*created->type);
                if(created_type.klass)
                {
                    return New_Object(*created);
                }
                return New_Literal(*created);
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

        // Splits a qualified name such as 'a::b::c' into its segments.
        static std::vector<std::string> Split_Qualified(const std::string& name)
        {
            std::vector<std::string> parts;
            for (std::size_t start = 0;;)
            {
                std::size_t sep = name.find("::", start);
                parts.push_back(name.substr(start, sep == std::string::npos ? std::string::npos : sep - start));
                if (sep == std::string::npos)
                {
                    break;
                }
                start = sep + 2;
            }
            return parts;
        }

        // True when 'klass' or one of its bases declares a member named 'name'. A user-declared member
        // shadows the __id() intrinsic, so the intrinsic is only emitted when this returns false.
        static bool Declares_Member(const Symbol& klass, const std::string& name, std::set<const Symbol*>& visiting)
        {
            if (!visiting.insert(&klass).second)
            {
                return false;
            }
            if (klass.body && !klass.body->Find_Local(name).empty())
            {
                return true;
            }
            for (const Symbol* base : klass.bases)
            {
                if (base != nullptr && Declares_Member(*base, name, visiting))
                {
                    return true;
                }
            }
            return false;
        }

        // Appends the instance fields of 'klass' after the fields of its base classes, so a derived
        // class keeps the offsets of its bases. 'visiting' holds the classes on the current inheritance
        // path and stops cyclic inheritance from recursing forever.
        static bool Append_Instance_Fields(Context& ctx, const Symbol& klass, std::vector<InstanceField>& fields,
                                           uint32_t& size, std::set<const Symbol*>& visiting)
        {
            if (!visiting.insert(&klass).second)
            {
                return true;
            }

            for (const Symbol* base : klass.bases)
            {
                if (base != nullptr && !Append_Instance_Fields(ctx, *base, fields, size, visiting))
                {
                    visiting.erase(&klass);
                    return false;
                }
            }

            const nodes::ClassDecl* decl = klass.Class();
            if (decl == nullptr || !decl->body)
            {
                visiting.erase(&klass);
                return true;
            }

            // Field offsets are assigned in declaration order, each aligned to its own alignment.
            // Class bodies hold CLASS_MEMBER wrappers; the field itself is the wrapper's inner node.
            for (const auto& outer : decl->body->members)
            {
                if (!outer || outer->id != vysionc::AstIds::CLASS_MEMBER)
                {
                    continue;
                }
                const auto& wrapper = static_cast<const nodes::ClassMember&>(*outer);
                if (!wrapper.member || (wrapper.member->id != vysionc::AstIds::FIELD_DECL &&
                                        wrapper.member->id != vysionc::AstIds::PROPERTY_DECL))
                {
                    continue;
                }
                const auto& field = static_cast<const nodes::FieldDecl&>(*wrapper.member);
                if (field.is_static)
                {
                    continue;
                }
                if (!field.type)
                {
                    ctx.Error("campo sem tipo: " + field.name);
                    visiting.erase(&klass);
                    return false;
                }
                TypeLayout layout = Layout_Of(ctx.types.From_Type(*field.type));
                if (layout.size == 0 || layout.align == 0)
                {
                    ctx.Error("tipo de campo ainda não suportado: " + field.name);
                    visiting.erase(&klass);
                    return false;
                }
                uint32_t offset = (size + layout.align - 1) / layout.align * layout.align;
                InstanceField entry;
                entry.field = &field;
                entry.offset = offset;
                entry.layout = layout;
                entry.owner = &klass;
                fields.push_back(entry);
                size = offset + layout.size;
            }

            visiting.erase(&klass);
            return true;
        }

        // Every class instance starts with an 8-byte header holding its runtime type id (see Typeid_Of).
        // Field offsets begin after it, so base and derived classes keep consistent offsets.
        constexpr uint32_t kInstanceHeaderBytes = 8;

        bool Instance_Layout(Context& ctx, const Symbol& klass, std::vector<InstanceField>& fields, uint32_t& size)
        {
            size = kInstanceHeaderBytes;
            fields.clear();
            std::set<const Symbol*> visiting;
            if (!Append_Instance_Fields(ctx, klass, fields, size, visiting))
            {
                return false;
            }
            size = (size + 7) / 8 * 8;
            return true;
        }

        // Finds an instance field by name, searching the class first and then its bases.
        // The most derived declaration wins, so the search walks the layout from the end.
        static bool Find_Instance_Field(Context& ctx, const Symbol& klass, const std::string& name, InstanceField& out)
        {
            std::vector<InstanceField> fields;
            uint32_t size = 0;
            if (!Instance_Layout(ctx, klass, fields, size))
            {
                return false;
            }
            for (auto it = fields.rbegin(); it != fields.rend(); ++it)
            {
                if (it->field != nullptr && it->field->name == name)
                {
                    out = *it;
                    return true;
                }
            }
            return false;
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

        std::optional<Value> ExpressionGen::New_Array(const nodes::NewExpr& expr)
        {
            Context& ctx = __Fn.Ctx();
            if(!expr.type)
            {
                ctx.Error("new array sem tipo de elemento");
                return std::nullopt;
            }
            TypeInfo declared_type = ctx.types.From_Type(*expr.type);
            const bool declared_array = !expr.is_array && declared_type.arrays == 1;
            TypeInfo element_type = declared_type;
            if(declared_array)
            {
                --element_type.arrays;
            }
            if(element_type.is_unknown || element_type.Is_Void() || element_type.arrays != 0 ||
               element_type.pointers != 0 || element_type.references != 0 || element_type.is_atomic)
            {
                ctx.Error("tipo de elemento ainda nÃ£o suportado em construtor de array");
                return std::nullopt;
            }
            TypeLayout element_layout = Layout_Of(element_type);
            if(!element_layout.Is_Scalar() || element_layout.size == 0 || element_layout.size > 8)
            {
                ctx.Error("construtor de array exige elemento escalar de atÃ© 8 bytes");
                return std::nullopt;
            }

            const nodes::StringLiteral* literal = dynamic_cast<const nodes::StringLiteral*>(expr.init.get());
            if(!literal && declared_array && expr.args.size() == 1)
            {
                literal = dynamic_cast<const nodes::StringLiteral*>(expr.args.front().get());
            }
            if(expr.init && (!literal || element_type.base != LexerIds::CHAR))
            {
                ctx.Error("inicializador de array gerado ainda exige literal string e elemento char");
                return std::nullopt;
            }
            std::string decoded;
            if(literal)
            {
                std::string text = literal->value;
                if(text.size() >= 2 && text.front() == '"' && text.back() == '"')
                    text = text.substr(1, text.size() - 2);
                decoded = Unescape(text);
            }

            std::optional<Value> count;
            if(expr.is_auto_size || (declared_array && literal && !expr.size))
            {
                if(!literal)
                {
                    ctx.Error("new T[auto] exige um literal string para gerar o tamanho do array");
                    return std::nullopt;
                }
                count = Immediate(static_cast<int64_t>(decoded.size()), TypeInfo::Primitive(LexerIds::ULONG));
            }
            else if(expr.size)
            {
                count = Generate(*expr.size);
                if(count && count->layout.is_signed)
                {
                    std::optional<Value> check = Acquire_Value(TypeInfo::Primitive(LexerIds::BOOLEAN),
                                                               Primitive_Layout(LexerIds::BOOLEAN));
                    std::optional<Value> zero = Immediate(0, count->type);
                    if(!check || !zero)
                    {
                        if(check) Release(*check);
                        if(zero) Release(*zero);
                        Release(*count);
                        return std::nullopt;
                    }
                    __Fn.Emit().Emit(opcodes::mov, {Operand::Register(check->reg), Operand::Register(count->reg)});
                    __Fn.Emit().Emit(opcodes::cmplt, {Operand::Register(check->reg), Operand::Register(zero->reg)});
                    __Fn.Emit().Emit(opcodes::test, {Operand::Register(check->reg)});
                    LabelId valid_size = ctx.labels.Create("array.size.nonnegative");
                    __Fn.Emit().Emit(opcodes::jz, {Operand::Label(valid_size)});
                    __Fn.Emit().Emit(opcodes::movi, {Operand::Register(check->reg), Operand::Immediate(1)});
                    __Fn.Emit().Emit(opcodes::exit, {Operand::Register(check->reg)});
                    __Fn.Emit().Bind(valid_size);
                    Release(*zero);
                    Release(*check);
                }
                if(count)
                    count = Convert(std::move(*count), Primitive_Layout(LexerIds::ULONG));
            }
            else if(declared_array && expr.args.empty())
            {
                count = Immediate(0, TypeInfo::Primitive(LexerIds::ULONG));
            }
            else
            {
                ctx.Error("construtor new T[] sem tamanho");
                return std::nullopt;
            }
            if(!count)
                return std::nullopt;

            if(literal && !expr.is_auto_size && expr.size)
            {
                int64_t requested = 0;
                if(Constant_Integer(*expr.size, requested) && requested < static_cast<int64_t>(decoded.size()))
                {
                    Release(*count);
                    ctx.Error("o tamanho do array nÃ£o comporta o literal inicializador");
                    return std::nullopt;
                }
            }

            std::optional<Value> source;
            if(literal)
            {
                source = String_Literal(literal->value);
                if(!source)
                {
                    Release(*count);
                    return std::nullopt;
                }
            }
            else
            {
                source = Immediate(0, TypeInfo::Primitive(LexerIds::ULONG));
                if(!source)
                {
                    Release(*count);
                    return std::nullopt;
                }
            }

            std::optional<Value> result = Acquire_Value(TypeInfo::Primitive(LexerIds::ULONG), Pointer_Layout());
            if(!result)
            {
                Release(*count);
                Release(*source);
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::newarr,
                             {Operand::Register(result->reg), Operand::Type(element_layout.size),
                              Operand::Register(count->reg), Operand::Register(source->reg),
                              Operand::Word(literal ? static_cast<uint32_t>(decoded.size() + 1) : 0)});
            Release(*count);
            Release(*source);

            TypeInfo array_type = element_type;
            ++array_type.arrays;
            result->type = array_type;
            result->layout = Pointer_Layout();
            result->owns_managed_reference = true;
            return result;
        }

        std::optional<Value> ExpressionGen::New_Literal(const nodes::NewExpr& expr)
        {
            Context& ctx = __Fn.Ctx();
            if(!expr.type)
            {
                ctx.Error("new literal sem tipo");
                return std::nullopt;
            }

            TypeInfo type = ctx.types.From_Type(*expr.type);
            if(type.arrays == 1 && type.base == LexerIds::CHAR && !type.klass)
            {
                return New_Array(expr);
            }
            if(type.is_unknown || type.arrays != 0 || type.pointers != 0 || type.references != 0 ||
               (!type.Is_Integral() && !type.Is_Boolean()))
            {
                ctx.Error("new com inicializador só é suportado para tipos escalares inteiros e booleanos");
                return std::nullopt;
            }
            if(expr.args.size() > 1)
            {
                ctx.Error("new de tipo literal aceita no máximo um valor inicial");
                return std::nullopt;
            }

            TypeLayout layout = Layout_Of(type);
            if(expr.args.empty())
            {
                return Immediate(0, type);
            }

            std::optional<Value> initial = Generate(*expr.args.front());
            if(!initial)
            {
                return std::nullopt;
            }
            std::optional<Value> converted = Convert(*initial, layout);
            if(!converted)
            {
                return std::nullopt;
            }
            converted->type = type;
            converted->layout = layout;
            return converted;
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

            bool implicit_copy = false;
            const nodes::Expr* copy_argument = nullptr;
            if(expr.args.size() == 1)
            {
                std::string argument_name;
                TypeInfo argument_type;
                if(Simple_Name(*expr.args.front(), argument_name))
                {
                    if(LocalVariable* local = __Fn.Locals().Find(argument_name))
                    {
                        argument_type = local->type;
                    }
                    else
                    {
                        const Symbol* argument_symbol = nullptr;
                        if(Find_Global(argument_name, &argument_symbol) && argument_symbol)
                        {
                            argument_type = ctx.types.From_Symbol(*argument_symbol);
                        }
                    }
                }
                else if(const auto* nested_new = dynamic_cast<const nodes::NewExpr*>(expr.args.front().get()))
                {
                    if(nested_new->type)
                    {
                        argument_type = ctx.types.From_Type(*nested_new->type);
                    }
                }
                if(argument_type.klass == type.klass && argument_type.pointers == 0 && argument_type.arrays == 0)
                {
                    implicit_copy = true;
                    copy_argument = expr.args.front().get();
                }
            }

            const Symbol* constructor = implicit_copy ? nullptr : Select_Constructor(constructors, expr.args.size());
            if(implicit_copy)
            {
                for(const Symbol* candidate : constructors)
                {
                    if(!candidate || !candidate->declaration)
                    {
                        continue;
                    }
                    const auto* declaration = static_cast<const nodes::ConstructorDecl*>(candidate->declaration);
                    if(declaration->params.size() == 1 && declaration->params[0] && declaration->params[0]->t)
                    {
                        TypeInfo parameter_type = ctx.types.From_Type(*declaration->params[0]->t);
                        if(parameter_type.klass == type.klass && parameter_type.pointers == 0 && parameter_type.arrays == 0)
                        {
                            constructor = candidate;
                            break;
                        }
                    }
                }
            }
            if (!constructors.empty() && constructor == nullptr && !implicit_copy)
            {
                ctx.Error("nenhum construtor de '" + type.klass->name + "' aceita " +
                          std::to_string(expr.args.size()) + " argumento(s)");
                return std::nullopt;
            }
            if (constructors.empty() && !expr.args.empty() && !implicit_copy)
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

            // Header: the runtime type id of the allocated class, before any constructor runs.
            std::optional<Value> class_id = Typeid_Of(type);
            if (!class_id)
            {
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::setfield, {Operand::Register(*reg), Operand::Word(0),
                                                 Operand::Register(class_id->reg)});
            Release(*class_id);

            if(implicit_copy && constructor == nullptr && copy_argument)
            {
                std::optional<Value> source = Generate(*copy_argument);
                if(!source)
                {
                    return std::nullopt;
                }
                if(size > kInstanceHeaderBytes)
                {
                    TypeInfo pointer_type = TypeInfo::Primitive(LexerIds::VOID);
                    pointer_type.pointers = 1;
                    std::optional<Value> destination_address = Acquire_Value(pointer_type, Pointer_Layout());
                    std::optional<Value> source_address = Acquire_Value(pointer_type, Pointer_Layout());
                    std::optional<Value> copy_size = Immediate(size - kInstanceHeaderBytes,
                                                                TypeInfo::Primitive(LexerIds::ULONG));
                    if(!destination_address || !source_address || !copy_size)
                    {
                        if(destination_address) Release(*destination_address);
                        if(source_address) Release(*source_address);
                        if(copy_size) Release(*copy_size);
                        Release(*source);
                        return std::nullopt;
                    }
                    __Fn.Emit().Emit(opcodes::lea, {Operand::Register(destination_address->reg),
                                                    Operand::Register(*reg), Operand::Word(kInstanceHeaderBytes)});
                    __Fn.Emit().Emit(opcodes::lea, {Operand::Register(source_address->reg),
                                                    Operand::Register(source->reg), Operand::Word(kInstanceHeaderBytes)});
                    __Fn.Emit().Emit(opcodes::memcpy, {Operand::Register(destination_address->reg),
                                                       Operand::Register(source_address->reg),
                                                       Operand::Register(copy_size->reg)});
                    Release(*destination_address);
                    Release(*source_address);
                    Release(*copy_size);
                }
                for(const InstanceField& field : fields)
                {
                    if(!field.field || !field.field->type)
                    {
                        continue;
                    }
                    TypeInfo field_type = ctx.types.From_Type(*field.field->type);
                    if(!field_type.is_promise && !Is_Managed_Array(field_type) && !Is_Managed_Instance(field_type))
                    {
                        continue;
                    }
                    std::optional<Value> copied_reference = Acquire_Value(field_type, Pointer_Layout());
                    if(!copied_reference)
                    {
                        Release(*source);
                        return std::nullopt;
                    }
                    __Fn.Emit().Emit(opcodes::getfield, {Operand::Register(copied_reference->reg),
                                                         Operand::Register(source->reg), Operand::Word(field.offset)});
                    __Fn.Emit().Emit(field_type.is_promise ? opcodes::task_retain : opcodes::managed_retain,
                                     {Operand::Register(copied_reference->reg)});
                    Release(*copied_reference);
                }
                Release(*source);
            }

            // The new object carries one owned reference, which is transferred to the local that stores it.
            Value result;
            result.reg = *reg;
            result.type = type;
            result.layout = Pointer_Layout();
            result.owned = true;
            result.owns_managed_reference = true;

            if (constructor != nullptr || (has_initializers && !implicit_copy))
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
            if (!layout.Is_Scalar())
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
            // Storing, returning or passing a float uses its bits, so it leaves the IEEE domain first.
            if (value.ieee)
            {
                std::optional<Value> plain = From_Ieee(value);
                if (!plain)
                {
                    return std::nullopt;
                }
                value = *plain;
            }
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

        std::optional<Value> ExpressionGen::Load_Variable(const std::string& name, const nodes::node& origin)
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
                // The bytecode keeps volatile reads explicit; the linker currently
                // lowers every loadlocal directly and has no pass that may fold it.
                __Fn.Emit().Emit(opcodes::loadlocal,
                                 {Operand::Register(value->reg), Operand::Word(local->frame_offset)});
                if (local->type.is_promise)
                {
                    __Fn.Emit().Emit(opcodes::task_retain, {Operand::Register(value->reg)});
                    value->owns_managed_reference = true;
                }
                else if (Is_Managed_Array(local->type) || Is_Managed_Instance(local->type))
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
                else if (Is_Managed_Array(type))
                {
                    __Fn.Emit().Emit(opcodes::managed_retain, {Operand::Register(value->reg)});
                    value->owns_managed_reference = true;
                }
                return value;
            }

            // Not a local or global: the name may be an instance field, qualified (obj::field) or implicit.
            std::vector<std::string> path = Split_Qualified(name);
            Value receiver;
            InstanceField field;
            Member_Lookup lookup = Resolve_Instance_Field(path, origin, receiver, field);
            if (lookup == Member_Lookup::Failed)
            {
                return std::nullopt;
            }
            if (lookup == Member_Lookup::Found)
            {
                std::optional<Value> value = Read_Field(receiver, field);
                Release(receiver);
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
                else if ((Is_Managed_Array(local->type) || local->owns_instance) && local->is_initialized)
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
                // Keep the store in the instruction stream even for volatile locals.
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
                if (Is_Managed_Array(type))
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

        // Resolves 'root::field::...' against instance fields. The root is a variable that holds a class
        // instance, or, when no variable has that name, a field of the current 'this'. The first phase only
        // reads types, so NotApplicable returns before any instruction is emitted.
        // Phase 1 of field resolution: reads types only and emits no code. Returns Found with the field
        // chain in 'plan', or Not_Applicable when the path does not name an instance field.
        ExpressionGen::Member_Lookup ExpressionGen::Plan_Instance_Field(const std::vector<std::string>& path,
                                                                       Field_Path& plan)
        {
            Context& ctx = __Fn.Ctx();
            if (path.empty())
            {
                return Member_Lookup::Not_Applicable;
            }

            // A local or global variable shadows any field with the same name.
            std::string root;
            const Symbol* owner = nullptr;
            size_t first_step = 0;
            TypeInfo root_type;
            bool is_variable = false;
            if (LocalVariable* local = __Fn.Locals().Find(path[0]))
            {
                root_type = local->type;
                is_variable = true;
            }
            else
            {
                const Symbol* symbol = nullptr;
                if (Find_Global(path[0], &symbol) != nullptr && symbol != nullptr)
                {
                    root_type = ctx.types.From_Symbol(*symbol);
                    is_variable = true;
                }
            }

            if (is_variable)
            {
                if (root_type.is_atomic || !Is_Managed_Instance(root_type))
                {
                    return Member_Lookup::Not_Applicable;
                }
                root = path[0];
                owner = root_type.klass;
                first_step = 1;
            }
            else
            {
                const LocalVariable* self = __Fn.Locals().Find("this");
                if (self == nullptr || !Is_Managed_Instance(self->type))
                {
                    return Member_Lookup::Not_Applicable;
                }
                root = "this";
                owner = self->type.klass;
                first_step = 0;
            }

            std::vector<InstanceField>& steps = plan.steps;
            const Symbol* current = owner;
            for (size_t k = first_step; k < path.size(); ++k)
            {
                if (current == nullptr)
                {
                    return Member_Lookup::Not_Applicable;
                }
                InstanceField entry;
                if (!Find_Instance_Field(ctx, *current, path[k], entry))
                {
                    return Member_Lookup::Not_Applicable;
                }
                steps.push_back(entry);
                if (k + 1 < path.size())
                {
                    TypeInfo inner = ctx.types.From_Type(*entry.field->type);
                    if (inner.is_atomic || !Is_Managed_Instance(inner))
                    {
                        return Member_Lookup::Not_Applicable;
                    }
                    current = inner.klass;
                }
            }
            if (steps.empty())
            {
                return Member_Lookup::Not_Applicable;
            }
            plan.root = root;
            return Member_Lookup::Found;
        }

        // Phase 2 of field resolution: emits the loads for a plan produced by Plan_Instance_Field.
        ExpressionGen::Member_Lookup ExpressionGen::Resolve_Instance_Field(const std::vector<std::string>& path,
                                                                          const nodes::node& origin, Value& receiver,
                                                                          InstanceField& field)
        {
            Context& ctx = __Fn.Ctx();
            Field_Path plan;
            if (Plan_Instance_Field(path, plan) != Member_Lookup::Found)
            {
                return Member_Lookup::Not_Applicable;
            }
            const std::string& root = plan.root;
            const std::vector<InstanceField>& steps = plan.steps;

            // Load the root object and follow every intermediate field. Each object reached this way
            // is retained while it is held in a register, so the reference is always balanced. and follow every intermediate field. Each object reached this
            // way is retained while it is held in a register, so the reference is always balanced.
            std::optional<Value> cursor = Load_Variable(root, origin);
            if (!cursor)
            {
                return Member_Lookup::Failed;
            }
            for (size_t k = 0; k + 1 < steps.size(); ++k)
            {
                TypeInfo inner = ctx.types.From_Type(*steps[k].field->type);
                std::optional<Value> next_object = Acquire_Value(inner, Pointer_Layout());
                if (!next_object)
                {
                    Release(*cursor);
                    return Member_Lookup::Failed;
                }
                __Fn.Emit().Emit(opcodes::getfield, {Operand::Register(next_object->reg),
                                                     Operand::Register(cursor->reg),
                                                     Operand::Word(steps[k].offset)});
                __Fn.Emit().Emit(opcodes::managed_retain, {Operand::Register(next_object->reg)});
                next_object->owns_managed_reference = true;
                Release(*cursor);
                cursor = std::move(*next_object);
            }

            receiver = std::move(*cursor);
            field = steps.back();
            return Member_Lookup::Found;
        }

        // Loads a field of 'receiver'. Managed values are retained, as local loads retain theirs.
        std::optional<Value> ExpressionGen::Read_Field(const Value& receiver, const InstanceField& field)
        {
            Context& ctx = __Fn.Ctx();
            TypeInfo type = ctx.types.From_Type(*field.field->type);
            const bool atomic = type.is_atomic && type.atomic_value;
            TypeInfo value_type = atomic ? *type.atomic_value : type;
            TypeLayout value_layout = atomic ? Layout_Of(value_type) : field.layout;
            std::optional<Value> value = Acquire_Value(value_type, value_layout);
            if (!value)
            {
                return std::nullopt;
            }
            if (atomic)
            {
                std::optional<Value> address = Acquire_Value(TypeInfo::Primitive(LexerIds::VOID), Pointer_Layout());
                std::optional<Value> offset = Immediate(field.offset, TypeInfo::Primitive(LexerIds::LONG));
                if (!address || !offset)
                {
                    if (address) Release(*address);
                    if (offset) Release(*offset);
                    Release(*value);
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::mov, {Operand::Register(address->reg), Operand::Register(receiver.reg)});
                __Fn.Emit().Emit(opcodes::addx, {Operand::Register(address->reg), Operand::Register(offset->reg)});
                __Fn.Emit().Emit(opcodes::atomic_loadr,
                                 {Operand::Register(value->reg), Operand::Register(address->reg)});
                Release(*address);
                Release(*offset);
            }
            else
            {
                __Fn.Emit().Emit(opcodes::getfield, {Operand::Register(value->reg), Operand::Register(receiver.reg),
                                                     Operand::Word(field.offset)});
            }
            if (type.is_promise)
            {
                __Fn.Emit().Emit(opcodes::task_retain, {Operand::Register(value->reg)});
                value->owns_managed_reference = true;
            }
            else if (Is_Managed_Array(type) || Is_Managed_Instance(type))
            {
                __Fn.Emit().Emit(opcodes::managed_retain, {Operand::Register(value->reg)});
                value->owns_managed_reference = true;
            }
            return value;
        }

        // Stores 'value' into a field. The object takes over the reference carried by 'value', and the
        // reference it held before is released first. Fields are zeroed when the object is allocated, and
        // releasing a null reference is a no-op, so the first store needs no special case.
        bool ExpressionGen::Write_Field(const Value& receiver, const InstanceField& field, Value& value)
        {
            Context& ctx = __Fn.Ctx();
            TypeInfo type = ctx.types.From_Type(*field.field->type);
            const bool atomic = type.is_atomic && type.atomic_value;
            TypeInfo value_type = atomic ? *type.atomic_value : type;
            TypeLayout value_layout = atomic ? Layout_Of(value_type) : field.layout;
            std::optional<Value> converted = Convert(value, value_layout);
            if (!converted)
            {
                return false;
            }
            value = *converted;

            if (!atomic && (type.is_promise || Is_Managed_Array(type) || Is_Managed_Instance(type)))
            {
                std::optional<Value> previous = Acquire_Value(type, field.layout);
                if (!previous)
                {
                    return false;
                }
                __Fn.Emit().Emit(opcodes::getfield, {Operand::Register(previous->reg),
                                                     Operand::Register(receiver.reg), Operand::Word(field.offset)});
                __Fn.Emit().Emit(type.is_promise ? opcodes::task_release : opcodes::managed_release,
                                 {Operand::Register(previous->reg)});
                Release(*previous);
            }

            if (atomic)
            {
                std::optional<Value> address = Acquire_Value(TypeInfo::Primitive(LexerIds::VOID), Pointer_Layout());
                std::optional<Value> offset = Immediate(field.offset, TypeInfo::Primitive(LexerIds::LONG));
                if (!address || !offset)
                {
                    if (address) Release(*address);
                    if (offset) Release(*offset);
                    return false;
                }
                __Fn.Emit().Emit(opcodes::mov, {Operand::Register(address->reg), Operand::Register(receiver.reg)});
                __Fn.Emit().Emit(opcodes::addx, {Operand::Register(address->reg), Operand::Register(offset->reg)});
                __Fn.Emit().Emit(opcodes::atomic_storer,
                                 {Operand::Register(address->reg), Operand::Register(value.reg)});
                Release(*address);
                Release(*offset);
            }
            else
            {
                __Fn.Emit().Emit(opcodes::setfield, {Operand::Register(receiver.reg), Operand::Word(field.offset),
                                                     Operand::Register(value.reg)});
            }
            value.owns_managed_reference = false;
            return true;
        }
        // Reads a member chain such as 'this.field' or 'obj.field.inner'. Returns false when the expression
        // is not a plain identifier followed only by member accesses.
        bool ExpressionGen::Member_Chain(const nodes::Expr& expr, std::vector<std::string>& chain)
        {
            const auto* postfix = dynamic_cast<const nodes::PostfixExpr*>(&expr);
            if (postfix == nullptr || postfix->parts.empty() || !postfix->primary)
            {
                return false;
            }
            std::string first;
            if (!Simple_Name(*postfix->primary, first))
            {
                return false;
            }
            chain = Split_Qualified(first);
            for (const auto& part : postfix->parts)
            {
                const auto* member = dynamic_cast<const nodes::MemberExpr*>(part.get());
                if (member == nullptr)
                {
                    return false;
                }
                chain.push_back(member->name);
            }
            return true;
        }

        // Assignment to 'root::field::...'. The right-hand side is evaluated first, as for variables.
        std::optional<Value> ExpressionGen::Member_Assignment(const nodes::AssignmentExpr& expr,
                                                              const std::vector<std::string>& path)
        {
            Context& ctx = __Fn.Ctx();
            std::optional<Value> rhs = Generate(*expr.value);
            if (!rhs)
            {
                return std::nullopt;
            }
            Value result = std::move(*rhs);

            Value receiver;
            InstanceField field;
            Member_Lookup lookup = Resolve_Instance_Field(path, expr, receiver, field);
            if (lookup != Member_Lookup::Found)
            {
                Release(result);
                if (lookup == Member_Lookup::Not_Applicable)
                {
                    ctx.Error("atribuição a membro ainda não suportada: " + Join_Path(path));
                }
                return std::nullopt;
            }

            if (expr.op != Op::OP_ASSIGN)
            {
                Op base = Base_Of_Compound(expr.op);
                if (base == Op::UNKNOWN)
                {
                    ctx.Error("operador de atribuição ainda não suportado");
                    Release(receiver);
                    Release(result);
                    return std::nullopt;
                }
                std::optional<Value> current = Read_Field(receiver, field);
                if (!current)
                {
                    Release(receiver);
                    Release(result);
                    return std::nullopt;
                }
                std::optional<Value> combined = Apply(base, *current, result, expr);
                if (!combined)
                {
                    Release(receiver);
                    Release(result);
                    return std::nullopt;
                }
                result = *combined;
            }

            TypeInfo field_type = ctx.types.From_Type(*field.field->type);
            const bool managed = field_type.is_promise || Is_Managed_Array(field_type) ||
                                 Is_Managed_Instance(field_type);
            if (!Write_Field(receiver, field, result))
            {
                Release(receiver);
                Release(result);
                return std::nullopt;
            }

            if (managed)
            {
                // Like variable assignment, a managed target yields the reference that was stored.
                std::optional<Value> reloaded = Read_Field(receiver, field);
                Release(receiver);
                Release(result);
                return reloaded;
            }
            Release(receiver);
            return result;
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
            if (dynamic_cast<const nodes::FloatLiteral*>(&literal))
            {
                return Float_Literal(literal.value);
            }
            if (dynamic_cast<const nodes::FormatLiteral*>(&literal))
            {
                return String_Literal(literal.value);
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

        bool ExpressionGen::Variable_Operator(const std::string& name, LexerIds op, const Symbol** method)
        {
            Context& ctx = __Fn.Ctx();
            TypeInfo type;
            if (LocalVariable* local = __Fn.Locals().Find(name))
            {
                type = local->type;
            }
            else
            {
                const Symbol* variable = nullptr;
                if (Find_Global(name, &variable) != nullptr && variable != nullptr)
                {
                    type = ctx.types.From_Symbol(*variable);
                }
            }

            if (type.klass == nullptr || type.is_atomic || type.pointers != 0 || type.arrays != 0)
            {
                return false;
            }

            for (Symbol* candidate : ctx.resolver.Find_Members(*type.klass, Operator_Method_Name(op)))
            {
                const nodes::FuncDecl* declaration = candidate->Function();
                if (declaration != nullptr && !declaration->is_static && declaration->operator_op == op &&
                    declaration->params.size() == 1)
                {
                    *method = candidate;
                    return true;
                }
            }
            return false;
        }

        std::optional<Value> ExpressionGen::Binary(const nodes::Binary& expr)
        {
            // 'a OP b' where 'a' is a class variable with an operator member: a call to that member.
            if (expr.operands.size() == 2 && expr.ops.size() == 1)
            {
                std::string name;
                const Symbol* method = nullptr;
                if (Simple_Name(*expr.operands[0], name) && Variable_Operator(name, expr.ops[0], &method))
                {
                    std::optional<Value> receiver = Load_Variable(name, expr);
                    if (!receiver)
                    {
                        return std::nullopt;
                    }
                    std::vector<const nodes::Expr*> args{expr.operands[1].get()};
                    return __Calls->Call_Function(*method, args, expr, &*receiver);
                }
            }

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
            if (left.layout.klass == ValueClass::Float || right.layout.klass == ValueClass::Float)
            {
                if (comparison)
                {
                    return Float_Compare(op, left, right);
                }
                return Float_Apply(op, left, right, result_type);
            }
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
            if(const auto* target = dynamic_cast<const nodes::PostfixExpr*>(expr.target.get());
               target && target->parts.size() == 1)
            {
                const auto* index = dynamic_cast<const nodes::IndexExpr*>(target->parts[0].get());
                if(index && index->index && target->primary)
                {
                    return Array_Assignment(expr, *target, *index);
                }
            }

            std::string name;
            if (!Simple_Name(*expr.target, name))
            {
                // A chain such as 'this.field' is parsed as a postfix expression with member parts.
                std::vector<std::string> chain;
                if (!Member_Chain(*expr.target, chain))
                {
                    __Fn.Ctx().Error("atribuição a expressão complexa ainda não suportada");
                    return std::nullopt;
                }
                return Member_Assignment(expr, chain);
            }

            // A qualified name such as 'obj::field' is a member target. A simple name is one only when
            // it is not a local or global variable and names an instance field of 'this'.
            std::vector<std::string> path = Split_Qualified(name);
            if (path.size() > 1)
            {
                return Member_Assignment(expr, path);
            }
            Field_Path plan;
            if (Plan_Instance_Field(path, plan) == Member_Lookup::Found)
            {
                return Member_Assignment(expr, path);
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
                // 'a op= b' on a class variable: a call to its compound operator member.
                const Symbol* method = nullptr;
                if (Variable_Operator(name, expr.op, &method))
                {
                    std::optional<Value> receiver = Load_Variable(name, expr);
                    if (!receiver)
                    {
                        return std::nullopt;
                    }
                    std::vector<const nodes::Expr*> args{expr.value.get()};
                    return __Calls->Call_Function(*method, args, expr, &*receiver);
                }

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
                managed_target = local->type.is_promise || Is_Managed_Array(local->type);
            }
            else
            {
                const Symbol* symbol = nullptr;
                if (Find_Global(name, &symbol) != nullptr && symbol != nullptr)
                {
                    TypeInfo type = __Fn.Ctx().types.From_Symbol(*symbol);
                    managed_target = type.is_promise || Is_Managed_Array(type);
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

        std::optional<Value> ExpressionGen::Module_Symbol_Name(const std::string& name)
        {
            return String_Literal("\"" + name + "\"");
        }

        std::optional<Value> ExpressionGen::Postfix(const nodes::PostfixExpr& expr)
        {
            if (!expr.primary)
            {
                __Fn.Ctx().Error("expressão pós-fixa sem operando");
                return std::nullopt;
            }

            if(expr.parts.size() == 1)
            {
                const auto* index = dynamic_cast<const nodes::IndexExpr*>(expr.parts[0].get());
                if(index && index->index)
                {
                    std::string name;
                    const FunctionState::VargsSlots* vargs = __Fn.Vargs();
                    if(Simple_Name(*expr.primary, name) && vargs && vargs->name == name)
                    {
                        return Vargs_Index(name, *index->index, false);
                    }
                    std::optional<Value> array = Generate(*expr.primary);
                    if(!array)
                    {
                        return std::nullopt;
                    }
                    return Array_Index(std::move(*array), *index->index);
                }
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


            if(expr.parts.size() == 1)
            {
                const auto* index = dynamic_cast<const nodes::IndexExpr*>(expr.parts[0].get());
                const FunctionState::VargsSlots* vargs = __Fn.Vargs();
                if(index && index->index && vargs && vargs->name == first)
                {
                    return Vargs_Index(first, *index->index, false);
                }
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
                Value receiver;
                InstanceField field;
                Member_Lookup lookup = Resolve_Instance_Field(path, expr, receiver, field);
                if (lookup == Member_Lookup::Failed)
                {
                    return std::nullopt;
                }
                if (lookup == Member_Lookup::Found)
                {
                    std::optional<Value> value = Read_Field(receiver, field);
                    Release(receiver);
                    return value;
                }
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

            if(path.size() == 2 && __Calls != nullptr)
            {
                std::optional<Value> module = Load_Variable(path[0], expr);
                if(module && module->type.is_module)
                {
                    if(path[1] == "has")
                    {
                        if(call->args.size() != 1)
                        {
                            __Fn.Ctx().Error("module_t.has exige um nome de simbolo");
                            Release(*module);
                            return std::nullopt;
                        }
                        std::optional<Value> name = Generate(*call->args[0]);
                        std::optional<Value> found = Acquire_Value(TypeInfo::Primitive(LexerIds::BOOLEAN),
                                                                   Primitive_Layout(LexerIds::BOOLEAN));
                        if(!name || !found)
                        {
                            if(name) Release(*name);
                            if(found) Release(*found);
                            Release(*module);
                            return std::nullopt;
                        }
                        __Fn.Emit().Emit(opcodes::module_has,
                                         {Operand::Register(found->reg), Operand::Register(module->reg),
                                          Operand::Register(name->reg)});
                        Release(*name);
                        Release(*module);
                        return found;
                    }

                    const nodes::FuncDecl* declaration = nullptr;
                    if(module->type.module_api)
                    {
                        for(Symbol* candidate : __Fn.Ctx().resolver.Find_Members(*module->type.module_api, path[1]))
                        {
                            if(candidate && candidate->Is_Function() && candidate->is_static &&
                               candidate->Function())
                            {
                                declaration = candidate->Function();
                                break;
                            }
                        }
                    }
                    std::vector<const nodes::Expr*> arguments;
                    arguments.reserve(call->args.size());
                    for(const auto& argument : call->args)
                    {
                        arguments.push_back(argument.get());
                    }
                    std::optional<Value> result =
                        __Calls->Call_Module_Function(*module, path[1], declaration, arguments);
                    Release(*module);
                    return result;
                }
                if(module) Release(*module);
            }
            // obj.__id() on a local or 'this': reads the type id from the object header (offset 0).
            if (path.size() == 2 && path[1] == "__id" && call->args.empty())
            {
                const LocalVariable* receiver_local = __Fn.Locals().Find(path[0]);
                std::set<const Symbol*> visiting;
                if (receiver_local != nullptr && Is_Managed_Instance(receiver_local->type) &&
                    !Declares_Member(*receiver_local->type.klass, "__id", visiting))
                {
                    std::optional<Value> receiver = Load_Variable(path[0], expr);
                    if (!receiver)
                    {
                        return std::nullopt;
                    }
                    std::optional<Value> id = Acquire_Value(TypeInfo::Primitive(LexerIds::ULONG),
                                                            Primitive_Layout(LexerIds::ULONG));
                    if (!id)
                    {
                        return std::nullopt;
                    }
                    __Fn.Emit().Emit(opcodes::getfield, {Operand::Register(id->reg),
                                                         Operand::Register(receiver->reg), Operand::Word(0)});
                    Release(*receiver);
                    return id;
                }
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

            if(path.size() == 3)
            {
                std::vector<std::string> field_path{path[0], path[1]};
                Field_Path plan;
                if(Plan_Instance_Field(field_path, plan) == Member_Lookup::Found && !plan.steps.empty())
                {
                    const InstanceField& planned_field = plan.steps.back();
                    TypeInfo atomic_type = planned_field.field && planned_field.field->type
                                               ? ctx.types.From_Type(*planned_field.field->type)
                                               : TypeInfo::Unknown();
                    if(atomic_type.is_atomic && atomic_type.atomic_value)
                    {
                        Value receiver;
                        InstanceField field;
                        if(Resolve_Instance_Field(field_path, expr, receiver, field) != Member_Lookup::Found)
                        {
                            return std::nullopt;
                        }
                        const std::string& method = path[2];
                        TypeInfo inner = *atomic_type.atomic_value;
                        TypeLayout layout = Layout_Of(inner);
                        const std::size_t expected = method == "load" ? 0 : 1;
                        if((method != "load" && method != "store" && method != "fetch_add" &&
                            method != "fetch_sub") || args.size() != expected)
                        {
                            Release(receiver);
                            __Fn.Ctx().Error("metodo atomic<T> inexistente ou quantidade de argumentos invalida");
                            return std::nullopt;
                        }

                        std::optional<Value> address = Acquire_Value(TypeInfo::Primitive(LexerIds::VOID),
                                                                     Pointer_Layout());
                        std::optional<Value> offset = Immediate(field.offset, TypeInfo::Primitive(LexerIds::LONG));
                        if(!address || !offset)
                        {
                            if(address) Release(*address);
                            if(offset) Release(*offset);
                            Release(receiver);
                            return std::nullopt;
                        }
                        __Fn.Emit().Emit(opcodes::mov, {Operand::Register(address->reg),
                                                        Operand::Register(receiver.reg)});
                        __Fn.Emit().Emit(opcodes::addx, {Operand::Register(address->reg),
                                                         Operand::Register(offset->reg)});
                        Release(*offset);
                        Release(receiver);

                        if(method == "load")
                        {
                            std::optional<Value> value = Acquire_Value(inner, layout);
                            if(!value)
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
                        if(!argument)
                        {
                            Release(*address);
                            return std::nullopt;
                        }
                        std::optional<Value> converted = Convert(*argument, layout);
                        if(!converted)
                        {
                            Release(*address);
                            return std::nullopt;
                        }
                        if(method == "store")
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
                        if(!result)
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

        bool ExpressionGen::Array_Element_Offset(const Value& array, const nodes::Expr& index_expr,
                                                  Value& offset)
        {
            Context& ctx = __Fn.Ctx();
            if(array.type.arrays == 0 || array.type.pointers != 0 || array.type.references != 0)
            {
                ctx.Error("indexação exige um array");
                return false;
            }

            TypeInfo element_type = array.type;
            --element_type.arrays;
            TypeLayout element_layout = Layout_Of(element_type);
            if(!element_layout.Is_Scalar() || element_layout.size == 0 || element_layout.size > 8)
            {
                ctx.Error("indexação gerada exige elementos escalares de até 8 bytes");
                return false;
            }

            std::optional<Value> index = Generate(index_expr);
            if(!index)
            {
                return false;
            }
            if(!index->type.Is_Integral())
            {
                ctx.Error("índice de array precisa ter tipo inteiro");
                Release(*index);
                return false;
            }

            Emitter& emitter = __Fn.Emit();
            Value unsigned_index = std::move(*index);
            if(Bytes_Of(unsigned_index.reg) != 8)
            {
                Reg widened = Register_For_Size(Column_Of(unsigned_index.reg), 8, false);
                emitter.Emit(unsigned_index.layout.is_signed ? opcodes::sext : opcodes::zext,
                             {Operand::Register(widened), Operand::Register(unsigned_index.reg)});
                unsigned_index.reg = widened;
            }
            unsigned_index.layout = Primitive_Layout(LexerIds::ULONG);

            if(element_layout.size != 1)
            {
                for(uint32_t scale = 1; scale < element_layout.size; scale *= 2)
                {
                    emitter.Emit(opcodes::addx,
                                 {Operand::Register(unsigned_index.reg), Operand::Register(unsigned_index.reg)});
                }
            }
            offset = std::move(unsigned_index);
            return true;
        }

        std::optional<Value> ExpressionGen::Array_Index(Value array, const nodes::Expr& index)
        {
            TypeInfo element_type = array.type;
            if(element_type.arrays == 0)
            {
                __Fn.Ctx().Error("indexação exige um array");
                Release(array);
                return std::nullopt;
            }
            --element_type.arrays;
            TypeLayout element_layout = Layout_Of(element_type);
            Value offset;
            if(!Array_Element_Offset(array, index, offset))
            {
                Release(array);
                return std::nullopt;
            }
            std::optional<Value> result = Acquire_Value(element_type, element_layout);
            if(!result)
            {
                Release(array);
                Release(offset);
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::arrget, {Operand::Register(result->reg), Operand::Register(array.reg),
                                               Operand::Register(offset.reg)});
            Release(array);
            Release(offset);
            return result;
        }

        std::optional<Value> ExpressionGen::Array_Assignment(const nodes::AssignmentExpr& expr,
                                                             const nodes::PostfixExpr& target,
                                                             const nodes::IndexExpr& index)
        {
            if(expr.op == Op::OP_ASSIGN)
            {
                std::optional<Value> value = Generate(*expr.value);
                if(!value)
                {
                    return std::nullopt;
                }
                std::optional<Value> array = Generate(*target.primary);
                if(!array)
                {
                    Release(*value);
                    return std::nullopt;
                }
                TypeInfo element_type = array->type;
                if(element_type.arrays == 0)
                {
                    __Fn.Ctx().Error("indexação exige um array");
                    Release(*array);
                    Release(*value);
                    return std::nullopt;
                }
                --element_type.arrays;
                TypeLayout element_layout = Layout_Of(element_type);
                Value offset;
                if(!Array_Element_Offset(*array, *index.index, offset))
                {
                    Release(*array);
                    Release(*value);
                    return std::nullopt;
                }
                value = Convert(std::move(*value), element_layout);
                if(!value)
                {
                    Release(*array);
                    Release(offset);
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::arrset, {Operand::Register(array->reg), Operand::Register(offset.reg),
                                                   Operand::Register(value->reg)});
                Release(*array);
                Release(offset);
                return value;
            }

            Context& ctx = __Fn.Ctx();
            std::optional<Value> array = Generate(*target.primary);
            if(!array)
            {
                return std::nullopt;
            }
            TypeInfo element_type = array->type;
            if(element_type.arrays == 0)
            {
                ctx.Error("indexação exige um array");
                Release(*array);
                return std::nullopt;
            }
            --element_type.arrays;
            TypeLayout element_layout = Layout_Of(element_type);
            Value offset;
            if(!Array_Element_Offset(*array, *index.index, offset))
            {
                Release(*array);
                return std::nullopt;
            }

            if(element_type.klass != nullptr && !element_type.is_atomic)
            {
                const Symbol* method = nullptr;
                for(const Symbol* candidate : ctx.resolver.Find_Members(
                        *element_type.klass, Operator_Method_Name(expr.op)))
                {
                    const nodes::FuncDecl* declaration = candidate->Function();
                    if(declaration != nullptr && !declaration->is_static && declaration->operator_op == expr.op &&
                       declaration->params.size() == 1)
                    {
                        method = candidate;
                        break;
                    }
                }
                if(method == nullptr)
                {
                    ctx.Error("tipo do elemento não possui overload para a atribuição composta");
                    Release(*array);
                    Release(offset);
                    return std::nullopt;
                }
                Reg receiver_reg = Register_For_Size(Column::Main, element_layout.size, element_layout.is_signed);
                if(receiver_reg == Reg::None)
                {
                    ctx.Error("tamanho de elemento sem registrador correspondente");
                    Release(*array);
                    Release(offset);
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::arrget, {Operand::Register(receiver_reg), Operand::Register(array->reg),
                                                   Operand::Register(offset.reg)});
                Value receiver;
                receiver.reg = receiver_reg;
                receiver.type = element_type;
                receiver.layout = element_layout;
                std::vector<const nodes::Expr*> args{expr.value.get()};
                std::optional<Value> result = __Calls->Call_Function(*method, args, expr, &receiver);
                Release(*array);
                Release(offset);
                return result;
            }

            std::optional<Value> right = Generate(*expr.value);
            if(!right)
            {
                Release(*array);
                Release(offset);
                return std::nullopt;
            }
            Reg current_reg = Register_For_Size(Column::Main, element_layout.size, element_layout.is_signed);
            if(current_reg == Reg::None)
            {
                ctx.Error("tamanho de elemento sem registrador correspondente");
                Release(*array);
                Release(offset);
                Release(*right);
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::arrget, {Operand::Register(current_reg), Operand::Register(array->reg),
                                               Operand::Register(offset.reg)});
            Value current;
            current.reg = current_reg;
            current.type = element_type;
            current.layout = element_layout;
            std::optional<Value> value = Apply(Base_Of_Compound(expr.op), std::move(current),
                                               std::move(*right), expr);
            if(!value)
            {
                Release(*array);
                Release(offset);
                return std::nullopt;
            }
            value = Convert(std::move(*value), element_layout);
            if(!value)
            {
                Release(*array);
                Release(offset);
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::arrset, {Operand::Register(array->reg), Operand::Register(offset.reg),
                                               Operand::Register(value->reg)});
            Release(*array);
            Release(offset);
            return value;
        }

        std::optional<Value> ExpressionGen::Cast(const nodes::CastExpr& expr)
        {
            TypeInfo target = __Fn.Ctx().types.From_Type(*expr.target);
            std::optional<Value> operand = Generate(*expr.operand);
            if (!operand)
            {
                return std::nullopt;
            }
            if (expr.kind == LexerIds::REINTERPRET)
            {
                return Reinterpret(*operand, target);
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
                    // Floats only enter a union by reinterpret: an int is never silently converted into a float.
                    if (Layout_Of(member).klass == ValueClass::Float)
                    {
                        continue;
                    }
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
            if (!member_layout.Is_Scalar() || member_layout.size > 8)
            {
                ctx.Error("membro de union ainda não suportado pelo backend: " + ctx.types.To_String(*chosen));
                Release(value);
                return std::nullopt;
            }

            std::optional<Value> payload;
            if (member_layout.klass == ValueClass::Float)
            {
                // The float's bit pattern is stored as an integer of the same width.
                TypeInfo bits = TypeInfo::Primitive(member_layout.size == 4 ? LexerIds::INT : LexerIds::LONG);
                payload = Reinterpret(value, bits);
            }
            else
            {
                payload = Convert(value, member_layout);
            }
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
            TypeLayout target = Layout_Of(member);
            if (target.klass == ValueClass::Float)
            {
                std::optional<Value> bits = Convert(*payload, Primitive_Layout(target.size == 4 ? LexerIds::INT : LexerIds::LONG));
                if (!bits)
                {
                    return std::nullopt;
                }
                return Reinterpret(*bits, member);
            }
            std::optional<Value> result = Convert(*payload, target);
            if (!result)
            {
                return std::nullopt;
            }
            result->type = member;
            return result;
        }

        std::optional<Value> ExpressionGen::Reinterpret(Value value, const TypeInfo& target)
        {
            if (value.ieee)
            {
                std::optional<Value> plain = From_Ieee(value);
                if (!plain)
                {
                    return std::nullopt;
                }
                value = *plain;
            }
            TypeLayout layout = Layout_Of(target);
            if (!layout.Is_Scalar() || value.layout.size != layout.size)
            {
                __Fn.Ctx().Error("reinterpret exige valores do mesmo tamanho em bits");
                Release(value);
                return std::nullopt;
            }
            std::optional<Reg> dst = __Fn.Temps().Acquire(layout.size, layout.is_signed);
            if (!dst)
            {
                Release(value);
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::reinterpret, {Operand::Register(*dst), Operand::Register(value.reg)});
            Release(value);

            Value result;
            result.reg = *dst;
            result.type = target;
            result.layout = layout;
            result.owned = true;
            return result;
        }
    }
}

namespace vysionc
{
    namespace bytegen
    {
        // Integer domain -> IEEE domain. The bits are copied unchanged (reinterpret).
        std::optional<Value> ExpressionGen::To_Ieee(Value value)
        {
            if (value.ieee)
            {
                return value;
            }
            // The bits do not change, so the transfer happens in the same register: no extra temporary is needed.
            __Fn.Emit().Emit(opcodes::reinterpret, {Operand::Register(value.reg), Operand::Register(value.reg)});
            value.ieee = true;
            __Fn.Ctx().float_stats.transfers++;
            return value;
        }

        // IEEE domain -> integer domain. The bits are copied unchanged (reinterpret).
        std::optional<Value> ExpressionGen::From_Ieee(Value value)
        {
            if (!value.ieee)
            {
                return value;
            }
            __Fn.Emit().Emit(opcodes::reinterpret, {Operand::Register(value.reg), Operand::Register(value.reg)});
            value.ieee = false;
            __Fn.Ctx().float_stats.transfers++;
            return value;
        }

        // Floating comparison: emits fcmp with the condition as its fourth operand. The result is a boolean.
        std::optional<Value> ExpressionGen::Float_Compare(LexerIds op, Value left, Value right)
        {
            Context& ctx = __Fn.Ctx();
            FloatCompare cond = FloatCompare::Equal;
            switch (op)
            {
                case LexerIds::OP_EQUAL: cond = FloatCompare::Equal; break;
                case LexerIds::OP_NOT_EQUAL: cond = FloatCompare::NotEqual; break;
                case LexerIds::OP_LESS: cond = FloatCompare::Less; break;
                case LexerIds::OP_LESS_EQUAL: cond = FloatCompare::LessEqual; break;
                case LexerIds::OP_GREATER: cond = FloatCompare::Greater; break;
                case LexerIds::OP_GREATER_EQUAL: cond = FloatCompare::GreaterEqual; break;
                default:
                    ctx.Error("comparação de ponto flutuante não suportada");
                    Release(left);
                    Release(right);
                    return std::nullopt;
            }
            if (left.layout.size != right.layout.size)
            {
                ctx.Error("comparação float entre tamanhos diferentes ainda não suportada (conversão numérica)");
                Release(left);
                Release(right);
                return std::nullopt;
            }

            TypeInfo boolean = TypeInfo::Primitive(LexerIds::BOOLEAN);
            std::optional<Value> result = Acquire_Value(boolean, Primitive_Layout(LexerIds::BOOLEAN));
            if (!result)
            {
                Release(left);
                Release(right);
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::fcmp, {Operand::Register(result->reg), Operand::Register(left.reg),
                                              Operand::Register(right.reg),
                                              Operand::Word(static_cast<uint32_t>(cond))});
            Release(left);
            Release(right);
            return result;
        }

        std::optional<Value> ExpressionGen::Float_Apply(LexerIds op, Value left, Value right, const TypeInfo& result_type)
        {
            opcodes code;
            switch (op)
            {
                case LexerIds::OP_ADD: code = opcodes::fadd; break;
                case LexerIds::OP_SUB: code = opcodes::fsub; break;
                case LexerIds::OP_MUL: code = opcodes::fmul; break;
                case LexerIds::OP_DIV: code = opcodes::fdiv; break;
                default:
                    __Fn.Ctx().Error("operador float ainda não suportado pelo backend");
                    Release(left);
                    Release(right);
                    return std::nullopt;
            }
            if (left.layout.size != right.layout.size)
            {
                __Fn.Ctx().Error("operação float entre tamanhos diferentes ainda não suportada (conversão numérica)");
                Release(left);
                Release(right);
                return std::nullopt;
            }

            std::optional<Value> a = To_Ieee(left);
            if (!a)
            {
                Release(right);
                return std::nullopt;
            }
            std::optional<Value> b = To_Ieee(right);
            if (!b)
            {
                Release(*a);
                return std::nullopt;
            }
            __Fn.Emit().Emit(code, {Operand::Register(a->reg), Operand::Register(b->reg)});
            Release(*b);
            __Fn.Ctx().float_stats.operations++;

            a->type = result_type;
            a->layout = Layout_Of(result_type);
            a->ieee = true;
            return a;
        }

        // A float literal is its IEEE bit pattern, held in an integer register.
        std::optional<Value> ExpressionGen::Float_Literal(const std::string& text)
        {
            double number = std::stod(text);
            uint64_t bits = 0;
            std::memcpy(&bits, &number, sizeof bits);
            TypeInfo type = TypeInfo::Primitive(LexerIds::DOUBLE);
            std::optional<Value> value = Acquire_Value(type, Layout_Of(type));
            if (!value)
            {
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::movi, {Operand::Register(value->reg), Operand::Immediate(static_cast<int64_t>(bits))});
            return value;
        }
    }
}

namespace vysionc
{
    namespace bytegen
    {
        // Reads the current entry of the vargs pack as T. A missing entry or a type id that does not match ends the program.
        std::optional<Value> ExpressionGen::Pull(const nodes::PullExpr& expr)
        {
            Context& ctx = __Fn.Ctx();
            const FunctionState::VargsSlots* vargs = __Fn.Vargs();
            if (vargs == nullptr || vargs->name != expr.target || !expr.type)
            {
                ctx.Error("pull<T>() fora de um parâmetro vargs: " + expr.target);
                return std::nullopt;
            }
            TypeInfo type = ctx.types.From_Type(*expr.type);
            TypeInfo word = TypeInfo::Primitive(LexerIds::ULONG);
            TypeLayout word_layout = Primitive_Layout(LexerIds::ULONG);
            Emitter& emitter = __Fn.Emit();

            // Bounds: index < count, where count is the first word of the pack. The count is read into the
            // pack's own register, so the check needs two temporaries.
            std::optional<Value> index = Acquire_Value(word, word_layout);
            std::optional<Value> pack = Acquire_Value(word, word_layout);
            if (!index || !pack)
            {
                return std::nullopt;
            }
            emitter.Emit(opcodes::loadlocal, {Operand::Register(index->reg), Operand::Word(vargs->index)});
            emitter.Emit(opcodes::loadlocal, {Operand::Register(pack->reg), Operand::Word(vargs->pack)});
            emitter.Emit(opcodes::getfield, {Operand::Register(pack->reg), Operand::Register(pack->reg), Operand::Word(0)});
            LabelId in_range = ctx.labels.Create("pull.in_range");
            emitter.Emit(opcodes::cmplt, {Operand::Register(index->reg), Operand::Register(pack->reg)});
            emitter.Emit(opcodes::test, {Operand::Register(index->reg)});
            emitter.Emit(opcodes::jnz, {Operand::Label(in_range)});
            emitter.Emit(opcodes::movi, {Operand::Register(pack->reg), Operand::Immediate(1)});
            emitter.Emit(opcodes::exit, {Operand::Register(pack->reg)});
            emitter.Bind(in_range);
            Release(*index);
            Release(*pack);

            // Type check: the entry's type id must be the id of T.
            std::optional<Value> cursor = Acquire_Value(word, word_layout);
            std::optional<Value> tag = Acquire_Value(word, word_layout);
            if (!cursor || !tag)
            {
                return std::nullopt;
            }
            emitter.Emit(opcodes::loadlocal, {Operand::Register(cursor->reg), Operand::Word(vargs->cursor)});
            emitter.Emit(opcodes::getfield, {Operand::Register(tag->reg), Operand::Register(cursor->reg), Operand::Word(0)});
            std::optional<Value> expected = Typeid_Of(type);
            if (!expected)
            {
                return std::nullopt;
            }
            LabelId matches = ctx.labels.Create("pull.matches");
            emitter.Emit(opcodes::cmpeq, {Operand::Register(tag->reg), Operand::Register(expected->reg)});
            emitter.Emit(opcodes::test, {Operand::Register(tag->reg)});
            emitter.Emit(opcodes::jnz, {Operand::Label(matches)});
            emitter.Emit(opcodes::movi, {Operand::Register(expected->reg), Operand::Immediate(1)});
            emitter.Emit(opcodes::exit, {Operand::Register(expected->reg)});
            emitter.Bind(matches);
            Release(*tag);
            Release(*expected);

            // Value word, then advance: cursor += 16 (one entry), index += 1 (reloaded from its slot).
            std::optional<Value> raw = Acquire_Value(word, word_layout);
            std::optional<Value> step = Acquire_Value(word, word_layout);
            if (!raw || !step)
            {
                return std::nullopt;
            }
            emitter.Emit(opcodes::getfield, {Operand::Register(raw->reg), Operand::Register(cursor->reg), Operand::Word(8)});
            emitter.Emit(opcodes::movi, {Operand::Register(step->reg), Operand::Immediate(16)});
            emitter.Emit(opcodes::addx, {Operand::Register(cursor->reg), Operand::Register(step->reg)});
            emitter.Emit(opcodes::storelocal, {Operand::Word(vargs->cursor), Operand::Register(cursor->reg)});
            Release(*cursor);
            emitter.Emit(opcodes::loadlocal, {Operand::Register(step->reg), Operand::Word(vargs->index)});
            emitter.Emit(opcodes::inc, {Operand::Register(step->reg)});
            emitter.Emit(opcodes::storelocal, {Operand::Word(vargs->index), Operand::Register(step->reg)});
            Release(*step);

            // Bits -> T. A float is read back through its integer bit pattern (reinterpret).
            TypeLayout target = Layout_Of(type);
            if (target.klass == ValueClass::Float)
            {
                std::optional<Value> bits = Convert(*raw, Primitive_Layout(target.size == 4 ? LexerIds::INT : LexerIds::LONG));
                if (!bits)
                {
                    return std::nullopt;
                }
                return Reinterpret(*bits, type);
            }
            std::optional<Value> result = Convert(*raw, target);
            if (!result)
            {
                return std::nullopt;
            }
            result->type = type;
            return result;
        }

        std::optional<Value> ExpressionGen::Vargs_Index(const std::string& target, const nodes::Expr& index_expr,
                                                        bool type_id_only)
        {
            Context& ctx = __Fn.Ctx();
            const FunctionState::VargsSlots* vargs = __Fn.Vargs();
            if(!vargs || vargs->name != target)
            {
                ctx.Error("indexacao por [] exige um parametro vargs: " + target);
                return std::nullopt;
            }

            TypeInfo word = TypeInfo::Primitive(LexerIds::ULONG);
            TypeLayout word_layout = Primitive_Layout(LexerIds::ULONG);
            std::optional<Value> index = Generate(index_expr);
            if(!index)
            {
                return std::nullopt;
            }
            std::optional<Value> converted_index = Convert(*index, word_layout);
            if(!converted_index)
            {
                return std::nullopt;
            }
            index = std::move(converted_index);

            std::optional<Value> pack = Acquire_Value(word, word_layout);
            std::optional<Value> count = Acquire_Value(word, word_layout);
            if(!pack || !count)
            {
                if(pack) Release(*pack);
                if(count) Release(*count);
                Release(*index);
                return std::nullopt;
            }
            Emitter& emitter = __Fn.Emit();
            emitter.Emit(opcodes::loadlocal, {Operand::Register(pack->reg), Operand::Word(vargs->pack)});
            emitter.Emit(opcodes::getfield, {Operand::Register(count->reg), Operand::Register(pack->reg),
                                             Operand::Word(0)});
            LabelId in_range = ctx.labels.Create("vargs.index.in_range");
            emitter.Emit(opcodes::cmplt, {Operand::Register(index->reg), Operand::Register(count->reg)});
            emitter.Emit(opcodes::test, {Operand::Register(index->reg)});
            emitter.Emit(opcodes::jnz, {Operand::Label(in_range)});
            emitter.Emit(opcodes::movi, {Operand::Register(index->reg), Operand::Immediate(1)});
            emitter.Emit(opcodes::exit, {Operand::Register(index->reg)});
            emitter.Bind(in_range);
            Release(*count);

            // Pack layout: count (8), then [type id (8), payload (8)] per entry.
            emitter.Emit(opcodes::multix, {Operand::Register(index->reg), Operand::Immediate(16)});
            emitter.Emit(opcodes::addix, {Operand::Register(index->reg), Operand::Immediate(8)});
            emitter.Emit(opcodes::addx, {Operand::Register(pack->reg), Operand::Register(index->reg)});
            Release(*index);

            std::optional<Value> tag = Acquire_Value(word, word_layout);
            std::optional<Value> payload = Acquire_Value(word, word_layout);
            if(!tag || !payload)
            {
                if(tag) Release(*tag);
                if(payload) Release(*payload);
                Release(*pack);
                return std::nullopt;
            }
            emitter.Emit(opcodes::getfield, {Operand::Register(tag->reg), Operand::Register(pack->reg),
                                             Operand::Word(0)});
            emitter.Emit(opcodes::getfield, {Operand::Register(payload->reg), Operand::Register(pack->reg),
                                             Operand::Word(8)});
            Release(*pack);

            if(type_id_only)
            {
                Release(*payload);
                tag->type = word;
                return tag;
            }
            if(vargs->typed && vargs->element_type.base != LexerIds::FORMAT &&
               !vargs->element_type.is_unknown)
            {
                std::optional<Value> expected = Typeid_Of(vargs->element_type);
                if(!expected)
                {
                    Release(*payload);
                    return std::nullopt;
                }
                LabelId matches = ctx.labels.Create("vargs.index.type_matches");
                emitter.Emit(opcodes::cmpeq, {Operand::Register(expected->reg), Operand::Register(tag->reg)});
                emitter.Emit(opcodes::test, {Operand::Register(expected->reg)});
                emitter.Emit(opcodes::jnz, {Operand::Label(matches)});
                emitter.Emit(opcodes::movi, {Operand::Register(expected->reg), Operand::Immediate(1)});
                emitter.Emit(opcodes::exit, {Operand::Register(expected->reg)});
                emitter.Bind(matches);
                Release(*tag);
                Release(*expected);
                std::optional<Value> value = Convert(*payload, Layout_Of(vargs->element_type));
                if(!value)
                {
                    return std::nullopt;
                }
                value->type = vargs->element_type;
                return value;
            }
            Release(*tag);
            payload->type = word;
            payload->layout = word_layout;
            return payload;
        }
    }
}
