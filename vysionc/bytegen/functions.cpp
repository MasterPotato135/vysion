#include <bytegen/calls.hpp>
#include <bytegen/expressions.hpp>
#include <bytegen/functions.hpp>
#include <bytegen/layout.hpp>
#include <bytegen/statements.hpp>
#include <utility>

namespace vysionc
{
    namespace bytegen
    {
        FunctionState::FunctionState(Context& context, std::string name, LabelId exit_label,
                                     TypeLayout return_layout)
            : __Context(context),
              __Name(std::move(name)),
              __Exit_Label(exit_label),
              __Return_Layout(return_layout)
        {
        }

        Context& FunctionState::Ctx()
        {
            return __Context;
        }

        Emitter& FunctionState::Emit()
        {
            return __Context.emitter;
        }

        TempRegisters& FunctionState::Temps()
        {
            return __Temps;
        }

        FrameAllocator& FunctionState::Frame()
        {
            return __Frame;
        }

        LocalScopes& FunctionState::Locals()
        {
            return __Locals;
        }

        std::vector<LoopLabels>& FunctionState::Loops()
        {
            return __Loops;
        }

        LabelId FunctionState::Exit_Label() const
        {
            return __Exit_Label;
        }

        const TypeLayout& FunctionState::Return_Layout() const
        {
            return __Return_Layout;
        }

        const std::string& FunctionState::Name() const
        {
            return __Name;
        }

        void FunctionState::Set_Vargs(const VargsSlots& slots)
        {
            __Vargs = slots;
        }

        const FunctionState::VargsSlots* FunctionState::Vargs() const
        {
            return __Vargs ? &*__Vargs : nullptr;
        }

        bool FunctionState::Is_Async() const
        {
            return __Is_Async;
        }

        void FunctionState::Set_Async(bool is_async)
        {
            __Is_Async = is_async;
        }

        bool FunctionState::Is_Generator() const
        {
            return __Is_Generator;
        }

        void FunctionState::Set_Generator(uint32_t context_offset, const TypeLayout& yield_layout)
        {
            __Is_Generator = true;
            __Generator_Context_Offset = context_offset;
            __Generator_Yield_Layout = yield_layout;
        }

        uint32_t FunctionState::Generator_Context_Offset() const
        {
            return __Generator_Context_Offset;
        }

        const TypeLayout& FunctionState::Generator_Yield_Layout() const
        {
            return __Generator_Yield_Layout;
        }

        const Symbol* FunctionState::Owner() const
        {
            return __Owner;
        }

        void FunctionState::Set_Owner(const Symbol* owner)
        {
            __Owner = owner;
        }

        FunctionGen::FunctionGen(Context& context) : __Context(context)
        {
        }

        // Frame layout: [parameters and locals] with the final size passed to enter.
        // Sequence: enter, argument capture, body, exit: leave, ret.
        bool FunctionGen::Emit(const Symbol& symbol, const nodes::FuncDecl& function)
        {
            LabelId entry = __Context.Function_Label(symbol);
            SymbolInfo& info = __Context.symbols.Get_Or_Create(&symbol);
            if (info.emitted)
            {
                __Context.Error("função gerada mais de uma vez: " + info.mangled);
                return false;
            }
            info.emitted = true;

            TypeLayout return_layout = Primitive_Layout(LexerIds::VOID);
            TypeInfo return_type = TypeInfo::Primitive(LexerIds::VOID);
            if (function.return_type)
            {
                return_type = __Context.types.From_Type(*function.return_type);
                return_layout = Layout_Of(return_type);
            }
            TypeLayout generator_yield_layout = return_layout;
            if (function.is_yield)
            {
                if (!generator_yield_layout.Is_Scalar() || generator_yield_layout.size > 8)
                {
                    __Context.Error("funções yield no backend Windows x86-64 exigem valores inteiros escalares "
                                    "de até 64 bits ou ponteiros: " + function.name);
                    return false;
                }
                return_layout = Primitive_Layout(LexerIds::VOID);
            }
            if (!return_layout.Is_Void() && !return_layout.Is_Scalar())
            {
                __Context.Error("tipo de retorno ainda não suportado em " + function.name);
                return false;
            }
            bool async_char_array = function.is_async && return_type.base == LexerIds::CHAR &&
                                    return_type.arrays == 1 && return_type.pointers == 0 &&
                                    return_type.references == 0;
            if (function.is_async && !return_layout.Is_Void() &&
                !(return_layout.klass == ValueClass::Integer && return_layout.size <= 4) &&
                !async_char_array)
            {
                __Context.Error("funções async no backend Windows x86-64 só podem retornar void, inteiros de até "
                                "32 bits ou char[]");
                return false;
            }

            Emitter& emitter = __Context.emitter;
            LabelId exit = __Context.labels.Create(info.mangled + ".exit");

            emitter.Bind(entry);
            uint32_t enter_at = emitter.Emit(opcodes::enter, {Operand::Word(0)});

            FunctionState fn(__Context, info.mangled, exit, return_layout);
            fn.Set_Owner(symbol.owner);
            fn.Set_Async(function.is_async);
            fn.Locals().Push();
            uint32_t async_context_offset = 0;
            if (function.is_async)
            {
                async_context_offset = fn.Frame().Allocate(8, 8);
                emitter.Emit(opcodes::async_context, {Operand::Word(async_context_offset)});
            }
            else if (function.is_yield)
            {
                async_context_offset = fn.Frame().Allocate(8, 8);
                fn.Set_Generator(async_context_offset, generator_yield_layout);
                emitter.Emit(opcodes::generator_context, {Operand::Word(async_context_offset)});
            }
            bool ok = Emit_Parameters(fn, function.params, function.is_async, function.is_yield, function.name,
                                  symbol.is_static ? nullptr : symbol.owner);

            ExpressionGen expressions(fn);
            CallGen calls(fn, expressions);
            expressions.Attach(calls);
            StatementGen statements(fn, expressions);

            if (ok && function.is_yield)
            {
                std::optional<Value> cancelled =
                    expressions.Acquire_Value(TypeInfo::Primitive(LexerIds::BOOLEAN),
                                              Primitive_Layout(LexerIds::BOOLEAN));
                if (!cancelled)
                {
                    ok = false;
                }
                else
                {
                    LabelId run_body = __Context.labels.Create(info.mangled + ".generator.run");
                    emitter.Emit(opcodes::generator_cancelled,
                                 {Operand::Register(cancelled->reg), Operand::Word(async_context_offset)});
                    emitter.Emit(opcodes::test, {Operand::Register(cancelled->reg)});
                    emitter.Emit(opcodes::jz, {Operand::Label(run_body)});
                    expressions.Release(*cancelled);
                    ok = statements.Emit_Cleanup(0) && ok;
                    emitter.Emit(opcodes::jmp, {Operand::Label(exit)});
                    emitter.Bind(run_body);
                }
            }

            if (ok && function.body)
            {
                ok = statements.Emit_Block(*function.body);
            }

            ok = statements.Emit_Cleanup(0) && ok;
            fn.Locals().Pop();
            emitter.Bind(exit);
            if (async_char_array)
            {
                emitter.Emit(opcodes::async_result,
                             {Operand::Word(async_context_offset), Operand::Register(Return_Register(8, false))});
            }
            if (function.is_async && return_layout.Is_Void())
            {
                emitter.Emit(opcodes::movi,
                             {Operand::Register(Return_Register(4, false)), Operand::Immediate(0)});
            }
            if (function.is_async)
            {
                emitter.Emit(opcodes::task_worker_release, {Operand::Word(async_context_offset)});
            }
            if (function.is_yield)
            {
                emitter.Emit(opcodes::generator_done, {Operand::Word(async_context_offset)});
            }
            emitter.Emit(opcodes::leave);
            emitter.Emit(function.is_async ? opcodes::async_ret : opcodes::ret);
            emitter.Patch_Word(enter_at, 0, fn.Frame().Frame_Size());
            return ok;
        }

        bool FunctionGen::Emit_Parameters(FunctionState& fn, const std::vector<std::unique_ptr<nodes::item>>& params,
                                          bool is_async, bool is_yield, const std::string& name,
                                          const Symbol* receiver_owner)
        {
            // Instance method: argument 0 is the receiver pointer, declared as the local 'this'.
            const bool has_receiver = receiver_owner != nullptr;
            const uint32_t shift = has_receiver ? 1 : 0;
            if (has_receiver)
            {
                TypeLayout self_layout = Pointer_Layout();
                Reg self_reg = Register_For_Layout(self_layout, Column::Second);
                if (self_reg == Reg::None)
                {
                    __Context.Error("receptor de método de instância sem registrador: " + name);
                    return false;
                }
                TypeInfo self_type = TypeInfo::Class(receiver_owner);
                uint32_t self_offset = fn.Frame().Allocate(self_layout.size, self_layout.align);
                fn.Locals().Declare("this", self_offset, self_layout, self_type);
                if(is_yield)
                {
                    __Context.emitter.Emit(opcodes::generator_arg,
                                           {Operand::Register(self_reg), Operand::Word(0)});
                }
                else if(is_async)
                {
                    __Context.emitter.Emit(opcodes::async_arg,
                                           {Operand::Register(self_reg), Operand::Word(0)});
                }
                else
                {
                    __Context.emitter.Emit(opcodes::arg, {Operand::Register(self_reg), Operand::Word(0)});
                }
                __Context.emitter.Emit(opcodes::storelocal, {Operand::Word(self_offset), Operand::Register(self_reg)});
                fn.Locals().Find("this")->is_initialized = true;
                fn.Locals().Find("this")->owns_instance = is_async || is_yield;
            }

            for (size_t i = 0; i < params.size(); ++i)
            {
                const nodes::item& parameter = *params[i];
                if (parameter.is_varg)
                {
                    // vargs arrive as one pack pointer: [count (8)][(type id, value) x count], see Pack_Varargs.
                    // The cursor starts at the first entry, after the count.
                    if (is_async || is_yield)
                    {
                        __Context.Error("vargs em funções async/yield ainda não suportados: " + name);
                        return false;
                    }
                    TypeLayout pointer = Pointer_Layout();
                    Reg arg_reg = Register_For_Layout(pointer, Column::Second);
                    Reg work = Register_For_Layout(pointer, Column::Next);
                    FunctionState::VargsSlots slots;
                    slots.name = parameter.name;
                    slots.typed = parameter.t != nullptr;
                    slots.element_type = parameter.t ? __Context.types.From_Type(*parameter.t) : TypeInfo::Unknown();
                    slots.pack = fn.Frame().Allocate(8, 8);
                    slots.cursor = fn.Frame().Allocate(8, 8);
                    slots.index = fn.Frame().Allocate(8, 8);
                    __Context.emitter.Emit(opcodes::arg, {Operand::Register(arg_reg), Operand::Word(static_cast<uint32_t>(i) + shift)});
                    __Context.emitter.Emit(opcodes::storelocal, {Operand::Word(slots.pack), Operand::Register(arg_reg)});
                    __Context.emitter.Emit(opcodes::loadlocal, {Operand::Register(work), Operand::Word(slots.pack)});
                    __Context.emitter.Emit(opcodes::movi, {Operand::Register(arg_reg), Operand::Immediate(8)});
                    __Context.emitter.Emit(opcodes::addx, {Operand::Register(work), Operand::Register(arg_reg)});
                    __Context.emitter.Emit(opcodes::storelocal, {Operand::Word(slots.cursor), Operand::Register(work)});
                    __Context.emitter.Emit(opcodes::movi, {Operand::Register(work), Operand::Immediate(0)});
                    __Context.emitter.Emit(opcodes::storelocal, {Operand::Word(slots.index), Operand::Register(work)});
                    fn.Set_Vargs(slots);
                    continue;
                }
                TypeInfo type = parameter.t ? __Context.types.From_Type(*parameter.t) : TypeInfo();
                TypeLayout layout = Layout_Of(type);

                bool mut_atomic = is_async && parameter.is_mut &&
                                  type.is_atomic && type.atomic_value;
                if (is_yield && (parameter.is_mut || !layout.Is_Scalar() || layout.size > 8))
                {
                    __Context.Error("parâmetro yield ainda não suportado: " + parameter.name);
                    return false;
                }
                if (is_async && parameter.is_mut && !mut_atomic)
                {
                    __Context.Error("parâmetro mut async precisa usar atomic<T>: " + parameter.name);
                    return false;
                }
                TypeLayout argument_layout = mut_atomic ? Pointer_Layout() : layout;
                Reg reg = Register_For_Layout(argument_layout,
                                              is_async || is_yield ? Column::Next : Column::Second);
                if (reg == Reg::None)
                {
                    __Context.Error("tipo de parâmetro ainda não suportado: " + parameter.name);
                    return false;
                }

                uint32_t slot_size = mut_atomic ? Pointer_Layout().size : layout.size;
                uint32_t slot_align = mut_atomic ? Pointer_Layout().align : layout.align;
                uint32_t offset = fn.Frame().Allocate(slot_size, slot_align);
                LocalVariable& local = fn.Locals().Declare(parameter.name, offset, layout, type);
                local.is_reference = mut_atomic;
                if (is_yield)
                {
                    __Context.emitter.Emit(opcodes::generator_arg,
                                           {Operand::Register(reg), Operand::Word(static_cast<uint32_t>(i) + shift)});
                }
                else if (is_async)
                {
                    __Context.emitter.Emit(opcodes::async_arg,
                                           {Operand::Register(reg), Operand::Word(static_cast<uint32_t>(i) + shift)});
                }
                else
                {
                    __Context.emitter.Emit(opcodes::arg,
                                           {Operand::Register(reg), Operand::Word(static_cast<uint32_t>(i) + shift)});
                }
                __Context.emitter.Emit(opcodes::storelocal,
                                       {Operand::Word(offset), Operand::Register(reg)});
                local.is_initialized = true;
            }
            return true;
        }

        // Shared prologue/epilogue for constructors: receiver first, then the declared parameters.
        bool FunctionGen::Emit_Instance_Routine(LabelId entry, const std::string& mangled, const Symbol& klass,
                                                const std::vector<std::unique_ptr<nodes::item>>& params,
                                                const nodes::Block* body)
        {
            Emitter& emitter = __Context.emitter;
            LabelId exit = __Context.labels.Create(mangled + ".exit");

            emitter.Bind(entry);
            uint32_t enter_at = emitter.Emit(opcodes::enter, {Operand::Word(0)});

            FunctionState fn(__Context, mangled, exit, Primitive_Layout(LexerIds::VOID));
            fn.Set_Owner(&klass);
            fn.Locals().Push();
            bool ok = Emit_Parameters(fn, params, false, false, mangled, &klass);

            ExpressionGen expressions(fn);
            CallGen calls(fn, expressions);
            expressions.Attach(calls);
            StatementGen statements(fn, expressions);

            if (ok)
            {
                ok = Emit_Field_Initializers(fn, expressions, klass);
            }
            if (ok && body)
            {
                ok = statements.Emit_Block(*body);
            }

            ok = statements.Emit_Cleanup(0) && ok;
            fn.Locals().Pop();
            emitter.Bind(exit);
            emitter.Emit(opcodes::leave);
            emitter.Emit(opcodes::ret);
            emitter.Patch_Word(enter_at, 0, fn.Frame().Frame_Size());
            return ok;
        }

        // Field initializers run on the receiver before the constructor body. Inherited initializers run
        // first, through the field-initializer routine of the base class, which chains to its own base.
        bool FunctionGen::Emit_Field_Initializers(FunctionState& fn, ExpressionGen& expressions, const Symbol& klass)
        {
            std::vector<InstanceField> fields;
            uint32_t size = 0;
            if (!Instance_Layout(__Context, klass, fields, size))
            {
                return false;
            }
            bool any = false;
            for (const InstanceField& entry : fields)
            {
                if (entry.field->init)
                {
                    any = true;
                }
            }
            if (!any)
            {
                return true;
            }

            const LocalVariable* self_local = fn.Locals().Find("this");
            if (self_local == nullptr)
            {
                __Context.Error("inicializador de campo fora de construtor: " + klass.name);
                return false;
            }

            // Single inheritance: exactly one base may own initializers, and its routine runs them all.
            const Symbol* inherited = nullptr;
            for (const Symbol* base : klass.bases)
            {
                if (base == nullptr)
                {
                    continue;
                }
                std::vector<InstanceField> base_fields;
                uint32_t base_size = 0;
                if (!Instance_Layout(__Context, *base, base_fields, base_size))
                {
                    return false;
                }
                for (const InstanceField& entry : base_fields)
                {
                    if (entry.field->init)
                    {
                        if (inherited != nullptr && inherited != base)
                        {
                            __Context.Error("inicializadores herdados de mais de uma base ainda não suportados: " +
                                            klass.name);
                            return false;
                        }
                        inherited = base;
                        break;
                    }
                }
            }
            if (inherited != nullptr)
            {
                // The receiver is the only argument of the base routine (argument 0).
                std::optional<Value> self = expressions.Acquire_Value(TypeInfo::Class(&klass), Pointer_Layout());
                if (!self)
                {
                    return false;
                }
                __Context.emitter.Emit(opcodes::loadlocal,
                                       {Operand::Register(self->reg), Operand::Word(self_local->frame_offset)});
                __Context.emitter.Emit(opcodes::push, {Operand::Register(self->reg)});
                expressions.Release(*self);
                __Context.emitter.Emit(opcodes::call, {Operand::Label(Implicit_Constructor_Label(__Context, *inherited))});
                __Context.emitter.Emit(opcodes::stackfree, {Operand::Word(8)});
            }

            std::optional<Value> self = expressions.Acquire_Value(TypeInfo::Class(&klass), Pointer_Layout());
            if (!self)
            {
                return false;
            }
            __Context.emitter.Emit(opcodes::loadlocal,
                                   {Operand::Register(self->reg), Operand::Word(self_local->frame_offset)});

            bool ok = true;
            for (const InstanceField& entry : fields)
            {
                if (!entry.field->init || entry.owner != &klass)
                {
                    continue;
                }
                std::optional<Value> initial = expressions.Generate(*entry.field->init);
                if (!initial)
                {
                    ok = false;
                    break;
                }
                std::optional<Value> converted = expressions.Convert(*initial, entry.layout);
                if (!converted)
                {
                    ok = false;
                    break;
                }
                Value value = *converted;
                __Context.emitter.Emit(opcodes::setfield,
                                       {Operand::Register(self->reg), Operand::Word(entry.offset),
                                        Operand::Register(value.reg)});
                // The object now holds the value's reference, so the temporary must not release it.
                value.owns_managed_reference = false;
                expressions.Release(value);
            }
            expressions.Release(*self);
            return ok;
        }

        bool FunctionGen::Emit_Constructor(const Symbol& constructor, const Symbol& klass,
                                           const nodes::ConstructorDecl& declaration)
        {
            LabelId entry = __Context.Function_Label(constructor);
            SymbolInfo& info = __Context.symbols.Get_Or_Create(&constructor);
            if (info.emitted)
            {
                __Context.Error("construtor gerado mais de uma vez: " + klass.name);
                return false;
            }
            info.emitted = true;
            return Emit_Instance_Routine(entry, info.mangled, klass, declaration.params, declaration.body.get());
        }

        // Generated only when a class has field initializers and no declared constructor.
        bool FunctionGen::Emit_Implicit_Constructor(const Symbol& klass)
        {
            std::vector<InstanceField> fields;
            uint32_t size = 0;
            if (!Instance_Layout(__Context, klass, fields, size))
            {
                return false;
            }
            bool any = false;
            for (const InstanceField& entry : fields)
            {
                if (entry.field->init)
                {
                    any = true;
                }
            }
            if (!any)
            {
                return true;
            }
            LabelId entry = Implicit_Constructor_Label(__Context, klass);
            static const std::vector<std::unique_ptr<nodes::item>> no_params;
            return Emit_Instance_Routine(entry, klass.name + ".<implicit-constructor>", klass, no_params, nullptr);
        }

        LabelId Implicit_Constructor_Label(Context& ctx, const Symbol& klass)
        {
            SymbolInfo& info = ctx.symbols.Get_Or_Create(&klass);
            if (info.ctor_label == kInvalidLabel)
            {
                info.ctor_label = ctx.labels.Create(klass.name + ".<implicit-constructor>");
            }
            return info.ctor_label;
        }
    }
}
