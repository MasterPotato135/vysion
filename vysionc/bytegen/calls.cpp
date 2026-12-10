#include <bytegen/calls.hpp>
#include <bytegen/instructions.hpp>
#include <bytegen/layout.hpp>

namespace vysionc
{
    namespace bytegen
    {
        namespace
        {
            constexpr uint32_t kSlotBytes = 8;
        }

        namespace
        {
            // Source-level type of a syscall parameter or result.
            TypeInfo Syscall_Type(builtins::Kind kind)
            {
                switch (kind)
                {
                    case builtins::Kind::Void:      return TypeInfo::Primitive(LexerIds::VOID);
                    case builtins::Kind::Int:       return TypeInfo::Primitive(LexerIds::INT);
                    case builtins::Kind::UInt:      return TypeInfo::Primitive(LexerIds::UINT);
                    case builtins::Kind::Long:      return TypeInfo::Primitive(LexerIds::LONG);
                    case builtins::Kind::Boolean:   return TypeInfo::Primitive(LexerIds::BOOLEAN);
                    case builtins::Kind::CharArray:
                    {
                        TypeInfo type = TypeInfo::Primitive(LexerIds::CHAR);
                        type.arrays = 1;
                        return type;
                    }
                    case builtins::Kind::Pointer:
                    {
                        TypeInfo type = TypeInfo::Primitive(LexerIds::VOID);
                        type.pointers = 1;
                        return type;
                    }
                }
                return TypeInfo::Unknown();
            }
        }

        CallGen::CallGen(FunctionState& fn, ExpressionGen& expr) : __Fn(fn), __Expr(expr)
        {
        }

        std::optional<Value> CallGen::Call_Function(const Symbol& target,
                                                    const std::vector<const nodes::Expr*>& args,
                                                    const nodes::node& /*origin*/,
                                                    const Value* receiver)
        {
            // Built-in syscalls (system.<name>) have no body: they become machine instructions.
            if (target.builtin != nullptr)
            {
                return Call_Syscall(*target.builtin, args);
            }

            Context& ctx = __Fn.Ctx();
            const nodes::FuncDecl* declaration = target.Function();
            if (declaration == nullptr)
            {
                ctx.Error("alvo de chamada não é uma função: " + target.name);
                return std::nullopt;
            }
            const bool open_ended = !declaration->params.empty() && declaration->params.back() &&
                                    declaration->params.back()->is_varg;
            if (!open_ended && args.size() > declaration->params.size())
            {
                ctx.Error("há mais argumentos do que parâmetros em " + target.name);
                return std::nullopt;
            }
            const bool is_method = target.owner != nullptr && !target.is_static;
            if (is_method && receiver == nullptr)
            {
                ctx.Error("método de instância exige um receptor: " + target.name);
                return std::nullopt;
            }
            if (!is_method && receiver != nullptr)
            {
                ctx.Error("receptor informado para função que não é de instância: " + target.name);
                return std::nullopt;
            }
            if (declaration->is_yield)
            {
                return Call_Generator_Function(target, *declaration, args, receiver);
            }
            if (!declaration->params.empty() && declaration->params.back() && declaration->params.back()->is_varg)
            {
                return Call_Varargs(target, *declaration, args);
            }
            if (declaration->is_async)
            {
                return Call_Async_Function(target, *declaration, args, receiver);
            }

            // Omitted arguments receive the parameter's default value.
            std::vector<const nodes::Expr*> all = args;
            std::vector<TypeLayout> expected;
            std::vector<TypeInfo> parameter_types;
            for (size_t i = 0; i < declaration->params.size(); ++i)
            {
                const nodes::item& parameter = *declaration->params[i];
                TypeInfo type = parameter.t ? ctx.types.From_Type(*parameter.t) : TypeInfo();
                expected.push_back(Layout_Of(type));
                parameter_types.push_back(type);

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

            std::vector<uint32_t> boxed_slots;
            std::optional<std::vector<Value>> evaluated =
                Evaluate_Arguments(all, expected, &parameter_types, &boxed_slots);
            if (!evaluated)
            {
                return std::nullopt;
            }
            // The receiver is already in a temporary, so it is kept live and pushed first.
            std::vector<Value> values;
            if (is_method)
            {
                values.push_back(*receiver);
            }
            values.insert(values.end(), evaluated->begin(), evaluated->end());

            std::vector<Reg> saved = Save_Temporaries(values);
            for (const Value& value : values)
            {
                __Fn.Emit().Emit(opcodes::push, {Operand::Register(value.reg)});
            }
            __Fn.Temps().Release_All();

            __Fn.Emit().Emit(opcodes::call, {Operand::Label(ctx.Function_Label(target))});
            // Union boxes passed as arguments are owned by this call: release them now that it returned.
            for (uint32_t slot : boxed_slots)
            {
                std::optional<Value> box = __Expr.Acquire_Value(TypeInfo::Primitive(LexerIds::ULONG),
                                                                Primitive_Layout(LexerIds::ULONG));
                if (!box)
                {
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::loadlocal, {Operand::Register(box->reg), Operand::Word(slot)});
                __Fn.Emit().Emit(opcodes::managed_release, {Operand::Register(box->reg)});
                __Expr.Release(*box);
            }
            if (!values.empty())
            {
                __Fn.Emit().Emit(opcodes::stackfree, {Operand::Word(static_cast<uint32_t>(values.size() * kSlotBytes))});
            }

            TypeInfo return_type = TypeInfo::Primitive(LexerIds::VOID);
            if (declaration->return_type)
            {
                return_type = ctx.types.From_Type(*declaration->return_type);
            }
            return Collect_Result(Layout_Of(return_type), return_type, saved, Column::Main);
        }

        std::optional<Value> CallGen::Call_Module_Function(const Value& module, const std::string& symbol_name,
                                                           const nodes::FuncDecl* declaration,
                                                           const std::vector<const nodes::Expr*>& args)
        {
            Context& ctx = __Fn.Ctx();
            std::vector<TypeLayout> expected;
            std::vector<TypeInfo> parameter_types;
            if(declaration)
            {
                if(args.size() != declaration->params.size())
                {
                    ctx.Error("quantidade de argumentos incompatível com a interface do módulo: " + symbol_name);
                    return std::nullopt;
                }
                for(const auto& parameter : declaration->params)
                {
                    if(!parameter || !parameter->t)
                    {
                        ctx.Error("parâmetro sem tipo na interface do módulo: " + symbol_name);
                        return std::nullopt;
                    }
                    TypeInfo type = ctx.types.From_Type(*parameter->t);
                    expected.push_back(Layout_Of(type));
                    parameter_types.push_back(type);
                }
            }

            std::vector<uint32_t> boxed_slots;
            std::optional<std::vector<Value>> evaluated =
                Evaluate_Arguments(args, expected, declaration ? &parameter_types : nullptr, &boxed_slots);
            if(!evaluated)
            {
                return std::nullopt;
            }
            std::optional<Value> name = __Expr.Module_Symbol_Name(symbol_name);
            TypeInfo pointer_type = TypeInfo::Primitive(LexerIds::VOID);
            pointer_type.pointers = 1;
            std::optional<Value> target = __Expr.Acquire_Value(pointer_type, Pointer_Layout());
            if(!name || !target)
            {
                if(name) __Expr.Release(*name);
                if(target) __Expr.Release(*target);
                for(Value& value : *evaluated) __Expr.Release(value);
                return std::nullopt;
            }

            std::vector<Reg> saved = Save_Temporaries(*evaluated);
            for(Value& value : *evaluated)
            {
                __Fn.Emit().Emit(opcodes::push, {Operand::Register(value.reg)});
                // The callee receives the value's ownership, as in a direct call.
                value.owns_managed_reference = false;
                __Expr.Release(value);
            }

            __Fn.Emit().Emit(opcodes::module_getproc,
                             {Operand::Register(target->reg), Operand::Register(module.reg),
                              Operand::Register(name->reg)});
            LabelId resolved = ctx.labels.Create("module.call.resolved");
            __Fn.Emit().Emit(opcodes::test, {Operand::Register(target->reg)});
            __Fn.Emit().Emit(opcodes::jnz, {Operand::Label(resolved)});
            __Fn.Emit().Emit(opcodes::movi, {Operand::Register(target->reg), Operand::Immediate(1)});
            __Fn.Emit().Emit(opcodes::exit, {Operand::Register(target->reg)});
            __Fn.Emit().Bind(resolved);
            __Fn.Emit().Emit(opcodes::callr, {Operand::Register(target->reg)});
            if(!args.empty())
            {
                __Fn.Emit().Emit(opcodes::stackfree,
                                 {Operand::Word(static_cast<uint32_t>(args.size() * kSlotBytes))});
            }

            for(uint32_t slot : boxed_slots)
            {
                std::optional<Value> box = __Expr.Acquire_Value(TypeInfo::Primitive(LexerIds::ULONG),
                                                                Primitive_Layout(LexerIds::ULONG));
                if(!box)
                {
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::loadlocal, {Operand::Register(box->reg), Operand::Word(slot)});
                __Fn.Emit().Emit(opcodes::managed_release, {Operand::Register(box->reg)});
                __Expr.Release(*box);
            }

            TypeInfo return_type = declaration && declaration->return_type
                                       ? ctx.types.From_Type(*declaration->return_type)
                                       : TypeInfo::Primitive(LexerIds::VOID);
            std::optional<Value> result = Collect_Result(Layout_Of(return_type), return_type, saved, Column::Main);
            if(name) __Expr.Release(*name);
            if(target) __Expr.Release(*target);
            return result;
        }

        std::optional<Value> CallGen::Call_Constructor(LabelId label, const nodes::ConstructorDecl* declaration,
                                               const std::vector<std::unique_ptr<nodes::Expr>>& args,
                                               const Value& receiver)
{
    Context& ctx = __Fn.Ctx();
    const size_t total = declaration ? declaration->params.size() : 0;
    if (args.size() > total)
    {
        ctx.Error("há mais argumentos do que parâmetros no construtor");
        return std::nullopt;
    }

    // Missing trailing arguments are filled from the parameter default values.
    std::vector<const nodes::Expr*> all;
    for (const auto& argument : args)
    {
        all.push_back(argument.get());
    }
    std::vector<TypeLayout> expected;
    for (size_t i = 0; i < total; ++i)
    {
        const nodes::item& parameter = *declaration->params[i];
        TypeInfo type = ctx.types.From_Type(*parameter.t);
        expected.push_back(Layout_Of(type));
        if (i >= args.size())
        {
            if (!parameter.default_value)
            {
                ctx.Error("argumento ausente para '" + parameter.name + "' no construtor");
                return std::nullopt;
            }
            all.push_back(parameter.default_value.get());
        }
    }

    std::optional<std::vector<Value>> evaluated = Evaluate_Arguments(all, expected);
    if (!evaluated)
    {
        return std::nullopt;
    }

    // The receiver (the new object) is argument 0; it is passed without transferring its reference.
    std::vector<Value> values;
    values.push_back(receiver);
    values.insert(values.end(), evaluated->begin(), evaluated->end());

    std::vector<Reg> saved = Save_Temporaries(values);
    for (const Value& value : values)
    {
        __Fn.Emit().Emit(opcodes::push, {Operand::Register(value.reg)});
    }
    __Fn.Temps().Release_All();
    __Fn.Emit().Emit(opcodes::call, {Operand::Label(label)});
    __Fn.Emit().Emit(opcodes::stackfree, {Operand::Word(values.size() * kSlotBytes)});

    TypeInfo void_type = TypeInfo::Primitive(LexerIds::VOID);
    return Collect_Result(Primitive_Layout(LexerIds::VOID), void_type, saved, Column::Main);
}

std::optional<Value> CallGen::Call_Generator_Function(const Symbol& target,
                                                              const nodes::FuncDecl& declaration,
                                                              const std::vector<const nodes::Expr*>& args,
                                                              const Value* receiver)
        {
            Context& ctx = __Fn.Ctx();
            if (args.size() > declaration.params.size())
            {
                ctx.Error("há mais argumentos do que parâmetros em " + target.name);
                return std::nullopt;
            }

            std::vector<const nodes::Expr*> all = args;
            std::vector<TypeLayout> expected;
            for (std::size_t i = 0; i < declaration.params.size(); ++i)
            {
                const nodes::item& parameter = *declaration.params[i];
                TypeInfo type = parameter.t ? ctx.types.From_Type(*parameter.t) : TypeInfo::Unknown();
                TypeLayout layout = Layout_Of(type);
                if (!layout.Is_Scalar() || layout.size > 8 ||
                    type.is_promise || type.is_generator || parameter.is_mut)
                {
                    ctx.Error("tipo do parâmetro '" + parameter.name + "' ainda não é suportado em funções yield");
                    return std::nullopt;
                }
                expected.push_back(layout);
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

            TypeInfo yielded = declaration.return_type
                                   ? ctx.types.From_Type(*declaration.return_type)
                                   : TypeInfo::Unknown();
            TypeLayout yielded_layout = Layout_Of(yielded);
            if (!yielded_layout.Is_Scalar() || yielded_layout.size > 8 ||
                yielded.is_promise || yielded.is_generator)
            {
                ctx.Error("tipo produzido por yield ainda não é suportado em " + target.name);
                return std::nullopt;
            }

            std::vector<Reg> saved = Save_Temporaries({});
            __Fn.Temps().Release_All();
            std::size_t pushed = 0;
            if(receiver)
            {
                __Fn.Emit().Emit(opcodes::managed_retain, {Operand::Register(receiver->reg)});
                __Fn.Emit().Emit(opcodes::push, {Operand::Register(receiver->reg)});
                ++pushed;
            }
            for (std::size_t i = 0; i < all.size(); ++i)
            {
                std::optional<Value> value = __Expr.Generate(*all[i]);
                if (value)
                {
                    value = __Expr.Convert(*value, expected[i]);
                }
                if (!value)
                {
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::push, {Operand::Register(value->reg)});
                ++pushed;
                __Expr.Release(*value);
            }

            for (Reg reg : saved)
            {
                __Fn.Temps().Reserve(reg);
            }
            TypeInfo generator_type = TypeInfo::Generator(yielded);
            std::optional<Value> generator = __Expr.Acquire_Value(generator_type, Pointer_Layout());
            if (!generator)
            {
                return std::nullopt;
            }
            generator->owns_managed_reference = true;
            __Fn.Emit().Emit(opcodes::generator_create,
                             {Operand::Register(generator->reg), Operand::Label(ctx.Function_Label(target)),
                              Operand::Word(static_cast<uint32_t>(pushed))});
            if (pushed != 0)
            {
                __Fn.Emit().Emit(opcodes::stackfree, {Operand::Word(static_cast<uint32_t>(pushed * kSlotBytes))});
            }
            for (auto it = saved.rbegin(); it != saved.rend(); ++it)
            {
                __Fn.Emit().Emit(opcodes::pop, {Operand::Register(*it)});
            }
            return generator;
        }

        std::optional<Value> CallGen::Call_Async_Function(const Symbol& target,
                                                          const nodes::FuncDecl& declaration,
                                                          const std::vector<const nodes::Expr*>& args,
                                                          const Value* receiver)
        {
            Context& ctx = __Fn.Ctx();
            std::vector<const nodes::Expr*> all = args;
            if (args.size() > declaration.params.size())
            {
                ctx.Error("há mais argumentos do que parâmetros em " + target.name);
                return std::nullopt;
            }
            for (std::size_t i = args.size(); i < declaration.params.size(); ++i)
            {
                const nodes::item& parameter = *declaration.params[i];
                if (!parameter.default_value || parameter.is_mut)
                {
                    ctx.Error("argumento ausente para '" + parameter.name + "' em " + target.name);
                    return std::nullopt;
                }
                all.push_back(parameter.default_value.get());
            }

            TypeInfo result_type = declaration.return_type
                                       ? ctx.types.From_Type(*declaration.return_type)
                                       : TypeInfo::Primitive(LexerIds::VOID);
            TypeLayout result_layout = Layout_Of(result_type);
            bool is_char_array = result_type.base == LexerIds::CHAR && result_type.arrays == 1 &&
                                 result_type.pointers == 0 && result_type.references == 0;
            if (!result_layout.Is_Void() &&
                !is_char_array &&
                (result_layout.klass != ValueClass::Integer || result_layout.size > 4))
            {
                ctx.Error("funções async no backend Windows x86-64 só podem retornar void, char[] ou valores "
                          "inteiros de até 32 bits");
                return std::nullopt;
            }

            std::vector<TypeInfo> mut_types;
            std::vector<uint32_t> mut_indices;
            std::vector<TypeLayout> argument_layouts;
            for (std::size_t i = 0; i < declaration.params.size(); ++i)
            {
                const nodes::item& parameter = *declaration.params[i];
                TypeInfo type = parameter.t ? ctx.types.From_Type(*parameter.t) : TypeInfo::Unknown();
                if (parameter.is_mut)
                {
                    if (!type.is_atomic || !type.atomic_value || !type.atomic_value->Is_Integral())
                    {
                        ctx.Error("parâmetro mut '" + parameter.name +
                                  "' de função async deve ser atomic<T> com T inteiro");
                        return std::nullopt;
                    }
                    mut_types.push_back(*type.atomic_value);
                    mut_indices.push_back(static_cast<uint32_t>(i) + (receiver ? 1u : 0u));
                    argument_layouts.push_back(Pointer_Layout());
                }
                else
                {
                    TypeLayout layout = Layout_Of(type);
                    if (!layout.Is_Scalar() || layout.size > 8)
                    {
                        ctx.Error("tipo do parâmetro '" + parameter.name +
                                  "' ainda não é suportado em funções async");
                        return std::nullopt;
                    }
                    argument_layouts.push_back(layout);
                }
            }

            std::vector<Reg> saved = Save_Temporaries({});
            __Fn.Temps().Release_All();

            std::size_t pushed = 0;
            if(receiver)
            {
                __Fn.Emit().Emit(opcodes::managed_retain, {Operand::Register(receiver->reg)});
                __Fn.Emit().Emit(opcodes::push, {Operand::Register(receiver->reg)});
                ++pushed;
            }

            for (std::size_t i = 0; i < all.size(); ++i)
            {
                const nodes::item& parameter = *declaration.params[i];
                std::optional<Value> value;
                if (parameter.is_mut)
                {
                    std::string name;
                    if (!__Expr.Simple_Variable(*all[i], name))
                    {
                        ctx.Error("argumento mut '" + parameter.name + "' de " + target.name +
                                  " precisa ser uma variável atomic<T>");
                        return std::nullopt;
                    }
                    value = __Expr.Address_Variable(name);
                }
                else
                {
                    value = __Expr.Generate(*all[i]);
                    if (value)
                    {
                        value = __Expr.Convert(*value, argument_layouts[i]);
                    }
                }
                if (!value)
                {
                    return std::nullopt;
                }
                if (parameter.t)
                {
                    TypeInfo parameter_type = ctx.types.From_Type(*parameter.t);
                    if (parameter_type.is_promise || Is_Managed_Array(parameter_type))
                    {
                        value->owns_managed_reference = false;
                    }
                }
                __Fn.Emit().Emit(opcodes::push, {Operand::Register(value->reg)});
                __Expr.Release(*value);
                ++pushed;
            }

            TypeInfo promise_type = TypeInfo::Promise(result_type);
            promise_type.async_mut_items = mut_types;
            promise_type.async_mut_indices = mut_indices;
            promise_type.async_result_void = result_layout.Is_Void();
            for (Reg reg : saved)
            {
                __Fn.Temps().Reserve(reg);
            }
            std::optional<Value> promise = __Expr.Acquire_Value(promise_type, Pointer_Layout());
            if (!promise)
            {
                return std::nullopt;
            }
            promise->owns_managed_reference = true;

            Emitter& emitter = __Fn.Emit();
            emitter.Emit(opcodes::task_create,
                         {Operand::Register(promise->reg), Operand::Label(ctx.Function_Label(target)),
                          Operand::Word(static_cast<uint32_t>(pushed))});
            emitter.Emit(opcodes::task_start, {Operand::Register(promise->reg)});

            if (pushed != 0)
            {
                emitter.Emit(opcodes::stackfree,
                             {Operand::Word(static_cast<uint32_t>(pushed * kSlotBytes))});
            }
            for (auto it = saved.rbegin(); it != saved.rend(); ++it)
            {
                emitter.Emit(opcodes::pop, {Operand::Register(*it)});
            }
            return promise;
        }

        std::optional<Value> CallGen::Call_Syscall(const builtins::Syscall& syscall,
                                                   const std::vector<const nodes::Expr*>& args)
        {
            const std::string name = std::string(builtins::kSystemNamespace) + "." + syscall.name;
            if (syscall.op == opcodes::sys_console_input)
            {
                if (!args.empty())
                {
                    __Fn.Ctx().Error("número de argumentos inválido em " + name);
                    return std::nullopt;
                }

                TypeInfo result_type = Syscall_Type(syscall.result.type);
                TypeInfo task_type = TypeInfo::Promise(result_type);
                std::optional<Value> task = __Expr.Acquire_Value(task_type, Pointer_Layout());
                if (!task)
                {
                    __Fn.Ctx().Error("sem registrador para iniciar leitura assíncrona do console");
                    return std::nullopt;
                }
                task->owns_managed_reference = true;
                __Fn.Emit().Emit(opcodes::task_input_create, {Operand::Register(task->reg)});
                __Fn.Emit().Emit(opcodes::task_start, {Operand::Register(task->reg)});

                if (syscall.result.is_promise)
                {
                    return task;
                }

                std::optional<Value> result = __Expr.Acquire_Value(result_type, Pointer_Layout());
                if (!result)
                {
                    __Expr.Release(*task);
                    __Fn.Ctx().Error("sem registrador para aguardar leitura síncrona do console");
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::task_await_ptr,
                                 {Operand::Register(task->reg), Operand::Register(result->reg)});
                __Fn.Emit().Emit(opcodes::managed_retain, {Operand::Register(result->reg)});
                result->owns_managed_reference = true;
                __Expr.Release(*task);
                return result;
            }

            if (syscall.result.is_promise)
            {
                __Fn.Ctx().Error("promise retornada por syscall ainda não é suportada pelo backend Windows x86-64: " +
                                 name);
                return std::nullopt;
            }
            if (args.size() != syscall.count)
            {
                __Fn.Ctx().Error("número de argumentos inválido em " + name);
                return std::nullopt;
            }

            // Inputs are passed in their registers. A mut argument is an output register: the
            // argument must name a variable, which receives the register value after the call.
            std::vector<const nodes::Expr*> inputs;
            std::vector<size_t> input_index;
            std::vector<size_t> outputs;
            std::vector<std::string> output_names;
            for (size_t i = 0; i < args.size(); ++i)
            {
                const builtins::Parameter& parameter = syscall.params[i];
                if (!parameter.is_mut)
                {
                    inputs.push_back(args[i]);
                    input_index.push_back(i);
                    continue;
                }
                if (std::string(parameter.reg) == "flag")
                {
                    __Fn.Ctx().Error(name + " devolve '" + parameter.name + "' pelo registrador de flags, "
                                     "que ainda não tem leitura no backend x86-64");
                    return std::nullopt;
                }
                std::string variable;
                if (!__Expr.Simple_Variable(*args[i], variable))
                {
                    __Fn.Ctx().Error("argumento mut '" + std::string(parameter.name) + "' de " + name +
                                     " precisa ser uma variável");
                    return std::nullopt;
                }
                outputs.push_back(i);
                output_names.push_back(variable);
            }

            // Syscall registers are 64-bit, so every input is evaluated as an unsigned long. Each input is
            // pushed right after it is evaluated: the pool of temporaries is small, so keeping every input
            // live at once runs out of registers. The stack layout is the same as before: live outer
            // temporaries first, then the inputs.
            std::vector<TypeLayout> expected(inputs.size(), Primitive_Layout(LexerIds::ULONG));
            std::vector<Reg> saved = Save_Temporaries({});
            for (size_t i = 0; i < inputs.size(); ++i)
            {
                std::optional<std::vector<Value>> one = Evaluate_Arguments({inputs[i]}, {expected[i]});
                if (!one)
                {
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::push, {Operand::Register((*one)[0].reg)});
                __Fn.Temps().Release_All();
            }

            for (size_t k = inputs.size(); k-- > 0;)
            {
                Reg destination = Reg::None;
                if (!Parse_Register(syscall.params[input_index[k]].reg, destination))
                {
                    __Fn.Ctx().Error("registrador inválido na definição de " + name);
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::pop, {Operand::Register(destination)});
            }

            __Fn.Emit().Emit(syscall.op);

            // Read the outputs right after the syscall, while the saved registers are still reserved.
            for (Reg reg : saved)
            {
                __Fn.Temps().Reserve(reg);
            }
            auto capture = [&](const builtins::Kind kind, const char* register_name) -> std::optional<Value>
            {
                TypeInfo type = Syscall_Type(kind);
                TypeLayout layout = Layout_Of(type);
                Reg source = Reg::None;
                if (!Parse_Register(register_name, source))
                {
                    __Fn.Ctx().Error("registrador inválido na definição de " + name);
                    return std::nullopt;
                }
                Reg from = Register_For_Size(Column_Of(source), layout.size, layout.is_signed);
                std::optional<Reg> destination = __Fn.Temps().Acquire(layout.size, layout.is_signed);
                if (!destination)
                {
                    __Fn.Ctx().Error("sem registrador temporário para o resultado de " + name);
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::mov, {Operand::Register(*destination), Operand::Register(from)});
                Value value;
                value.type = type;
                value.layout = layout;
                value.reg = *destination;
                value.owned = true;
                return value;
            };

            std::optional<Value> result;
            if (syscall.result.type != builtins::Kind::Void)
            {
                result = capture(syscall.result.type, "max");
                if (!result)
                {
                    return std::nullopt;
                }
            }
            std::vector<Value> mut_values;
            for (size_t k = 0; k < outputs.size(); ++k)
            {
                const builtins::Parameter& parameter = syscall.params[outputs[k]];
                std::optional<Value> value = capture(parameter.type, parameter.reg);
                if (!value)
                {
                    return std::nullopt;
                }
                mut_values.push_back(*value);
            }

            for (auto it = saved.rbegin(); it != saved.rend(); ++it)
            {
                __Fn.Emit().Emit(opcodes::pop, {Operand::Register(*it)});
            }

            for (size_t k = 0; k < outputs.size(); ++k)
            {
                if (!__Expr.Store_Variable(output_names[k], mut_values[k], *args[outputs[k]]))
                {
                    return std::nullopt;
                }
            }

            if (result)
            {
                return result;
            }
            Value none;
            none.reg = Reg::None;
            return none;
        }

        std::optional<std::vector<Value>> CallGen::Evaluate_Arguments(const std::vector<const nodes::Expr*>& args,
                                                                      const std::vector<TypeLayout>& expected,
                                                                      const std::vector<TypeInfo>* types,
                                                                      std::vector<uint32_t>* boxed_slots)
        {
            std::vector<Value> values;
            for (size_t i = 0; i < args.size(); ++i)
            {
                std::optional<Value> value = __Expr.Generate(*args[i]);
                if (!value)
                {
                    return std::nullopt;
                }
                if (types != nullptr && i < types->size() && Is_Union_Type((*types)[i]) &&
                    !Is_Union_Type(value->type))
                {
                    std::optional<Value> boxed = __Expr.Box_Union(*value, (*types)[i]);
                    if (!boxed)
                    {
                        return std::nullopt;
                    }
                    if (boxed_slots != nullptr)
                    {
                        // The box must outlive the call: keep its reference in the frame until it is released.
                        uint32_t slot = __Fn.Frame().Allocate(8, 8);
                        __Fn.Emit().Emit(opcodes::storelocal, {Operand::Word(slot), Operand::Register(boxed->reg)});
                        boxed_slots->push_back(slot);
                    }
                    values.push_back(*boxed);
                    continue;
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

        // Pushes the live temporaries that are not arguments. In the end, all values
        // stay on the stack and are restored in Collect_Result, in reverse order.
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

        // After the call, the return value is in main. It is copied to a new temporary
        // (never one of the saved registers) before the saved registers are restored.
        std::optional<Value> CallGen::Collect_Result(const TypeLayout& result, const TypeInfo& result_type,
                                                     const std::vector<Reg>& saved, Column column)
        {
            Emitter& emitter = __Fn.Emit();
            for (Reg reg : saved)
            {
                __Fn.Temps().Reserve(reg);
            }

            Value value;
            value.type = result_type;
            value.layout = result;
            value.owns_managed_reference = result_type.is_promise || Is_Managed_Array(result_type) ||
                                           Is_Managed_Instance(result_type);

            if (result.Is_Void() || result.size == 0)
            {
                for (auto it = saved.rbegin(); it != saved.rend(); ++it)
                {
                    emitter.Emit(opcodes::pop, {Operand::Register(*it)});
                }
                value.reg = Reg::None;
                return value;
            }

            Reg return_reg = Register_For_Size(column, result.size, result.is_signed);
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
                // No free temporary (all taken by saved values): the result stays in main.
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

namespace vysionc
{
    namespace bytegen
    {
        // Heap block of a vargs call: [count (8)][(type id (8), value (8)) x count]. Values are kept as 8-byte words.
        // The block is allocated first, because the count is known from the call; each extra argument is
        // written into it as soon as it is evaluated, so only a few temporaries are alive at any time.
        std::optional<Value> CallGen::Pack_Varargs(const std::vector<const nodes::Expr*>& extras,
                                                   const std::vector<TypeInfo>* expected_types)
        {
            const uint64_t count = extras.size();
            std::optional<Reg> block = __Fn.Temps().Acquire(8, false);
            if (!block)
            {
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::obj_new, {Operand::Register(*block), Operand::Immediate(static_cast<int64_t>(8 + 16 * count))});

            std::optional<Value> size = __Expr.Acquire_Value(TypeInfo::Primitive(LexerIds::ULONG),
                                                             Primitive_Layout(LexerIds::ULONG));
            if (!size)
            {
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::movi, {Operand::Register(size->reg), Operand::Immediate(static_cast<int64_t>(count))});
            __Fn.Emit().Emit(opcodes::setfield, {Operand::Register(*block), Operand::Word(0), Operand::Register(size->reg)});
            __Expr.Release(*size);

            for (size_t i = 0; i < extras.size(); ++i)
            {
                std::optional<Value> value = __Expr.Generate(*extras[i]);
                if (!value)
                {
                    return std::nullopt;
                }
                if (expected_types != nullptr)
                {
                    if (i >= expected_types->size())
                    {
                        __Fn.Ctx().Error("metadados de formato tipado inconsistentes");
                        __Expr.Release(*value);
                        return std::nullopt;
                    }
                    TypeInfo expected = (*expected_types)[i];
                    std::optional<Value> converted = __Expr.Convert(*value, Layout_Of(expected));
                    if (!converted)
                        return std::nullopt;
                    value = std::move(converted);
                    value->type = expected;
                }
                std::optional<Value> tag = __Expr.Typeid_Of(value->type);
                if (!tag)
                {
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::setfield, {Operand::Register(*block),
                                                     Operand::Word(static_cast<uint32_t>(8 + 16 * i)),
                                                     Operand::Register(tag->reg)});
                __Expr.Release(*tag);

                std::optional<Value> payload = __Expr.Convert(*value, Primitive_Layout(LexerIds::LONG));
                if (!payload)
                {
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::setfield, {Operand::Register(*block),
                                                     Operand::Word(static_cast<uint32_t>(16 + 16 * i)),
                                                     Operand::Register(payload->reg)});
                __Expr.Release(*payload);
            }

            Value result;
            result.reg = *block;
            result.type = TypeInfo::Primitive(LexerIds::ULONG);
            result.layout = Pointer_Layout();
            result.owned = true;
            result.owns_managed_reference = true;
            return result;
        }

        // Arguments are pushed as soon as they are evaluated, so no fixed argument stays in a register while the
        // rest of the call is generated. Live temporaries of the enclosing expression are saved first.
        std::optional<Value> CallGen::Call_Varargs(const Symbol& target, const nodes::FuncDecl& declaration,
                                                   const std::vector<const nodes::Expr*>& args)
        {
            Context& ctx = __Fn.Ctx();
            const size_t fixed = declaration.params.size() - 1;
            if (args.size() < fixed)
            {
                ctx.Error("argumentos ausentes para os parâmetros fixos de " + target.name);
                return std::nullopt;
            }

            std::vector<Reg> saved = Save_Temporaries({});
            size_t pushed = 0;
            for (size_t i = 0; i < fixed; ++i)
            {
                const nodes::item& parameter = *declaration.params[i];
                TypeInfo type = parameter.t ? ctx.types.From_Type(*parameter.t) : TypeInfo();
                std::optional<Value> value = __Expr.Generate(*args[i]);
                if (!value)
                {
                    return std::nullopt;
                }
                std::optional<Value> converted = __Expr.Convert(*value, Layout_Of(type));
                if (!converted)
                {
                    return std::nullopt;
                }
                __Fn.Emit().Emit(opcodes::push, {Operand::Register(converted->reg)});
                __Expr.Release(*converted);
                ++pushed;
            }

            std::vector<const nodes::Expr*> extra_args(args.begin() + static_cast<std::ptrdiff_t>(fixed), args.end());
            std::vector<TypeInfo> format_types;
            const std::vector<TypeInfo>* expected_format_types = nullptr;
            const nodes::item& varg = *declaration.params.back();
            if (varg.t && varg.t->base == LexerIds::FORMAT)
            {
                const nodes::TypedefDecl* schema = nullptr;
                if (fixed > 0 && declaration.params[0] && declaration.params[0]->t &&
                    declaration.params[0]->t->name && !declaration.params[0]->t->name->Names.empty())
                    schema = ctx.resolver.Find_Format(declaration.params[0]->t->name->Names.back());
                const nodes::Expr* format_expr = args.empty() ? nullptr : args[0];
                const nodes::ValueExpr* format_literal = dynamic_cast<const nodes::StringLiteral*>(format_expr);
                if (!format_literal) format_literal = dynamic_cast<const nodes::FormatLiteral*>(format_expr);
                if (!format_literal)
                    if (const auto* primary = dynamic_cast<const nodes::PrimaryExpr*>(format_expr))
                    {
                        format_literal = dynamic_cast<const nodes::StringLiteral*>(primary->value.get());
                        if (!format_literal)
                            format_literal = dynamic_cast<const nodes::FormatLiteral*>(primary->value.get());
                    }
                if (!schema || !format_literal)
                {
                    ctx.Error("bytegen não conseguiu obter as regras e a string literal de format tipado");
                    return std::nullopt;
                }
                std::string text = format_literal->value;
                if (text.size() >= 2 && text.front() == '"' && text.back() == '"')
                    text = text.substr(1, text.size() - 2);
                for (std::size_t cursor = 0; cursor < text.size();)
                {
                    if (text[cursor] != '%')
                    {
                        ++cursor;
                        continue;
                    }
                    const nodes::TypedefDecl::Rule* found = nullptr;
                    std::string found_key;
                    for (const auto& rule : schema->format_rules)
                    {
                        std::string key = rule.specifier;
                        if (key.size() >= 2 && key.front() == '"' && key.back() == '"')
                            key = key.substr(1, key.size() - 2);
                        if (key.size() > found_key.size() && text.compare(cursor, key.size(), key) == 0)
                        {
                            found = &rule;
                            found_key = std::move(key);
                        }
                    }
                    if (!found || !found->type)
                    {
                        ctx.Error("especificador sem tipo no format tipado durante a geração de código");
                        return std::nullopt;
                    }
                    format_types.push_back(ctx.types.From_Type(*found->type));
                    cursor += found_key.size();
                }
                if (format_types.size() != extra_args.size())
                {
                    ctx.Error("quantidade de argumentos incompatível com o format tipado durante a geração");
                    return std::nullopt;
                }
                expected_format_types = &format_types;
            }
            else if(varg.t)
            {
                format_types.assign(extra_args.size(), ctx.types.From_Type(*varg.t));
                expected_format_types = &format_types;
            }
            std::optional<Value> pack = Pack_Varargs(extra_args, expected_format_types);
            if (!pack)
            {
                return std::nullopt;
            }
            // The block must outlive the call: keep it in the frame so it can be released after the call.
            uint32_t pack_slot = __Fn.Frame().Allocate(8, 8);
            __Fn.Emit().Emit(opcodes::storelocal, {Operand::Word(pack_slot), Operand::Register(pack->reg)});
            __Fn.Emit().Emit(opcodes::push, {Operand::Register(pack->reg)});
            ++pushed;
            __Expr.Release(*pack);
            __Fn.Temps().Release_All();

            __Fn.Emit().Emit(opcodes::call, {Operand::Label(ctx.Function_Label(target))});

            std::optional<Value> box = __Expr.Acquire_Value(TypeInfo::Primitive(LexerIds::ULONG),
                                                            Primitive_Layout(LexerIds::ULONG));
            if (!box)
            {
                return std::nullopt;
            }
            __Fn.Emit().Emit(opcodes::loadlocal, {Operand::Register(box->reg), Operand::Word(pack_slot)});
            __Fn.Emit().Emit(opcodes::managed_release, {Operand::Register(box->reg)});
            __Expr.Release(*box);

            __Fn.Emit().Emit(opcodes::stackfree, {Operand::Word(static_cast<uint32_t>(pushed * kSlotBytes))});

            TypeInfo return_type = TypeInfo::Primitive(LexerIds::VOID);
            if (declaration.return_type)
            {
                return_type = ctx.types.From_Type(*declaration.return_type);
            }
            return Collect_Result(Layout_Of(return_type), return_type, saved, Column::Main);
        }
    }
}
