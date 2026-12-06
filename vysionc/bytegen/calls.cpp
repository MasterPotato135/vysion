#include <bytegen/calls.hpp>
#include <bytegen/instructions.hpp>
#include <bytegen/layout.hpp>

namespace vysionc
{
    namespace bytegen
    {
        namespace
        {
            constexpr uint32_t kSyscallArgumentLimit = 4;
            constexpr uint32_t kSlotBytes = 8;
        }

        CallGen::CallGen(FunctionState& fn, ExpressionGen& expr) : __Fn(fn), __Expr(expr)
        {
        }

        std::optional<Value> CallGen::Call_Function(const Symbol& target,
                                                    const std::vector<const nodes::Expr*>& args,
                                                    const nodes::node& /*origin*/)
        {
            Context& ctx = __Fn.Ctx();
            const nodes::FuncDecl* declaration = target.Function();
            if (declaration == nullptr)
            {
                ctx.Error("alvo de chamada não é uma função: " + target.name);
                return std::nullopt;
            }
            if (args.size() > declaration->params.size())
            {
                ctx.Error("há mais argumentos do que parâmetros em " + target.name);
                return std::nullopt;
            }

            // Argumentos omitidos recebem o valor padrão do parâmetro.
            std::vector<const nodes::Expr*> all = args;
            std::vector<TypeLayout> expected;
            for (size_t i = 0; i < declaration->params.size(); ++i)
            {
                const nodes::item& parameter = *declaration->params[i];
                TypeInfo type = parameter.t ? ctx.types.From_Type(*parameter.t) : TypeInfo();
                expected.push_back(Layout_Of(type));

                if (i >= args.size())
                {
                    if (!parameter.default_value)
                    {
                        ctx.Error("argumento ausente para '" + parameter.name + "' em " + target.name);
                        return std::nullopt;
                    }
                    all.push_back(parameter.default_value.get());
                }
            }

            std::optional<std::vector<Value>> values = Evaluate_Arguments(all, expected);
            if (!values)
            {
                return std::nullopt;
            }

            std::vector<Reg> saved = Save_Temporaries(*values);
            for (const Value& value : *values)
            {
                __Fn.Emit().Emit(opcodes::push, {Operand::Register(value.reg)});
            }
            __Fn.Temps().Release_All();

            __Fn.Emit().Emit(opcodes::call, {Operand::Label(ctx.Function_Label(target))});
            if (!all.empty())
            {
                __Fn.Emit().Emit(opcodes::stackfree, {Operand::Word(static_cast<uint32_t>(all.size() * kSlotBytes))});
            }

            TypeInfo return_type = TypeInfo::Primitive(LexerIds::VOID);
            if (declaration->return_type)
            {
                return_type = ctx.types.From_Type(*declaration->return_type);
            }
            return Collect_Result(Layout_Of(return_type), return_type, saved);
        }

        std::optional<Value> CallGen::Call_Syscall(opcodes op, const std::vector<const nodes::Expr*>& args,
                                                   const TypeLayout& result, const TypeInfo& result_type)
        {
            if (args.size() > kSyscallArgumentLimit)
            {
                __Fn.Ctx().Error("syscall com mais de 4 argumentos");
                return std::nullopt;
            }

            // Syscalls recebem argumentos de 64 bits sem sinal nos registradores da convenção.
            std::vector<TypeLayout> expected(args.size(), Primitive_Layout(LexerIds::ULONG));
            std::optional<std::vector<Value>> values = Evaluate_Arguments(args, expected);
            if (!values)
            {
                return std::nullopt;
            }

            std::vector<Reg> saved = Save_Temporaries(*values);
            for (const Value& value : *values)
            {
                __Fn.Emit().Emit(opcodes::push, {Operand::Register(value.reg)});
            }
            __Fn.Temps().Release_All();

            // Desempilha na ordem inversa para cada argumento cair no seu registrador.
            for (size_t i = values->size(); i-- > 0;)
            {
                __Fn.Emit().Emit(opcodes::pop, {Operand::Register(Argument_Register(static_cast<uint32_t>(i)))});
            }

            __Fn.Emit().Emit(op);
            return Collect_Result(result, result_type, saved);
        }

        std::optional<std::vector<Value>> CallGen::Evaluate_Arguments(const std::vector<const nodes::Expr*>& args,
                                                                      const std::vector<TypeLayout>& expected)
        {
            std::vector<Value> values;
            for (size_t i = 0; i < args.size(); ++i)
            {
                std::optional<Value> value = __Expr.Generate(*args[i]);
                if (!value)
                {
                    return std::nullopt;
                }
                if (i < expected.size())
                {
                    std::optional<Value> converted = __Expr.Convert(*value, expected[i]);
                    if (!converted)
                    {
                        return std::nullopt;
                    }
                    values.push_back(*converted);
                }
                else
                {
                    values.push_back(*value);
                }
            }
            return values;
        }

        // Empilha os temporários vivos que não são argumentos. Ao final, todos os valores
        // ficam na pilha e são restaurados em Collect_Result, na ordem inversa.
        std::vector<Reg> CallGen::Save_Temporaries(const std::vector<Value>& arguments)
        {
            std::vector<Reg> saved;
            for (Reg live : __Fn.Temps().Live())
            {
                bool is_argument = false;
                for (const Value& value : arguments)
                {
                    if (value.reg == live)
                    {
                        is_argument = true;
                        break;
                    }
                }
                if (!is_argument)
                {
                    saved.push_back(live);
                }
            }

            for (Reg reg : saved)
            {
                __Fn.Emit().Emit(opcodes::push, {Operand::Register(reg)});
            }
            return saved;
        }

        // Após a chamada, o retorno está em main. Ele é copiado para um novo temporário
        // (que nunca coincide com um salvo) antes de os salvos serem restaurados.
        std::optional<Value> CallGen::Collect_Result(const TypeLayout& result, const TypeInfo& result_type,
                                                     const std::vector<Reg>& saved)
        {
            Emitter& emitter = __Fn.Emit();
            for (Reg reg : saved)
            {
                __Fn.Temps().Reserve(reg);
            }

            Value value;
            value.type = result_type;
            value.layout = result;

            if (result.Is_Void() || result.size == 0)
            {
                for (auto it = saved.rbegin(); it != saved.rend(); ++it)
                {
                    emitter.Emit(opcodes::pop, {Operand::Register(*it)});
                }
                value.reg = Reg::None;
                return value;
            }

            Reg return_reg = Return_Register(result.size, result.is_signed);
            if (return_reg == Reg::None)
            {
                __Fn.Ctx().Error("tamanho de retorno sem registrador correspondente");
                return std::nullopt;
            }

            std::optional<Reg> destination = __Fn.Temps().Acquire(result.size, result.is_signed);
            if (destination)
            {
                emitter.Emit(opcodes::mov, {Operand::Register(*destination), Operand::Register(return_reg)});
                value.reg = *destination;
                value.owned = true;
            }
            else
            {
                // Sem temporário livre (todos ocupados pelos salvos): o resultado fica em main.
                value.reg = return_reg;
                value.owned = false;
            }

            for (auto it = saved.rbegin(); it != saved.rend(); ++it)
            {
                emitter.Emit(opcodes::pop, {Operand::Register(*it)});
            }
            return value;
        }
    }
}
