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

        bool FunctionState::Is_Async() const
        {
            return __Is_Async;
        }

        void FunctionState::Set_Async(bool is_async)
        {
            __Is_Async = is_async;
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
            bool ok = Emit_Parameters(fn, function, symbol);

            ExpressionGen expressions(fn);
            CallGen calls(fn, expressions);
            expressions.Attach(calls);
            StatementGen statements(fn, expressions);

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
            emitter.Emit(opcodes::leave);
            emitter.Emit(function.is_async ? opcodes::async_ret : opcodes::ret);
            emitter.Patch_Word(enter_at, 0, fn.Frame().Frame_Size());
            return ok;
        }

        bool FunctionGen::Emit_Parameters(FunctionState& fn, const nodes::FuncDecl& function, const Symbol& symbol)
        {
            // Instance method: argument 0 is the receiver pointer, declared as the local 'this'.
            const bool has_receiver = symbol.owner != nullptr && !symbol.is_static;
            const uint32_t shift = has_receiver ? 1 : 0;
            if (has_receiver)
            {
                if (function.is_async)
                {
                    __Context.Error("métodos async de instância ainda não suportados: " + function.name);
                    return false;
                }
                TypeLayout self_layout = Pointer_Layout();
                Reg self_reg = Register_For_Layout(self_layout, Column::Second);
                if (self_reg == Reg::None)
                {
                    __Context.Error("receptor de método de instância sem registrador: " + function.name);
                    return false;
                }
                TypeInfo self_type = TypeInfo::Class(symbol.owner);
                uint32_t self_offset = fn.Frame().Allocate(self_layout.size, self_layout.align);
                fn.Locals().Declare("this", self_offset, self_layout, self_type);
                __Context.emitter.Emit(opcodes::arg, {Operand::Register(self_reg), Operand::Word(0)});
                __Context.emitter.Emit(opcodes::storelocal, {Operand::Word(self_offset), Operand::Register(self_reg)});
                fn.Locals().Find("this")->is_initialized = true;
            }

            for (size_t i = 0; i < function.params.size(); ++i)
            {
                const nodes::item& parameter = *function.params[i];
                TypeInfo type = parameter.t ? __Context.types.From_Type(*parameter.t) : TypeInfo();
                TypeLayout layout = Layout_Of(type);

                bool mut_atomic = function.is_async && parameter.is_mut &&
                                  type.is_atomic && type.atomic_value;
                if (function.is_async && parameter.is_mut && !mut_atomic)
                {
                    __Context.Error("parâmetro mut async precisa usar atomic<T>: " + parameter.name);
                    return false;
                }
                TypeLayout argument_layout = mut_atomic ? Pointer_Layout() : layout;
                Reg reg = Register_For_Layout(argument_layout,
                                              function.is_async ? Column::Next : Column::Second);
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
                if (function.is_async)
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
    }
}
