#include <bytegen/instructions.hpp>
#include <bytegen/layout.hpp>
#include <bytegen/statements.hpp>
#include <utility>

namespace vysionc
{
    namespace bytegen
    {
        StatementGen::StatementGen(FunctionState& fn, ExpressionGen& expr) : __Fn(fn), __Expr(expr)
        {
        }

        bool StatementGen::Emit_Block(const nodes::Block& block)
        {
            const size_t scope_depth = __Fn.Locals().Depth();
            __Fn.Locals().Push();
            uint32_t mark = __Fn.Frame().Mark();

            bool ok = true;
            for (const auto& statement : block.statements)
            {
                if (!statement || !Emit_Statement(*statement))
                {
                    ok = false;
                }
            }

            ok = Emit_Cleanup(scope_depth) && ok;
            __Fn.Locals().Pop();
            __Fn.Frame().Restore(mark);
            return ok;
        }

        bool StatementGen::Emit_Cleanup(size_t from_depth)
        {
            for (const LocalVariable* local : __Fn.Locals().In_Destruction_Order(from_depth))
            {
                if (!local->is_initialized)
                {
                    continue;
                }

                if (local->is_generator_binding)
                {
                    std::optional<Value> handle =
                        __Expr.Acquire_Value(TypeInfo::Primitive(LexerIds::VOID), Pointer_Layout());
                    if (!handle)
                    {
                        return false;
                    }
                    __Fn.Emit().Emit(opcodes::loadlocal,
                                     {Operand::Register(handle->reg), Operand::Word(local->generator_handle_offset)});
                    __Fn.Emit().Emit(opcodes::iter_free, {Operand::Register(handle->reg)});
                    __Expr.Release(*handle);
                    continue;
                }

                if (!local->type.is_promise && !Is_Managed_Array(local->type) && !local->owns_instance)
                {
                    continue;
                }
                std::optional<Value> value = __Expr.Acquire_Value(local->type, local->layout);
                if (!value)
                {
                    return false;
                }
                __Fn.Emit().Emit(opcodes::loadlocal,
                                 {Operand::Register(value->reg), Operand::Word(local->frame_offset)});
                __Fn.Emit().Emit(local->type.is_promise ? opcodes::task_release : opcodes::managed_release,
                                 {Operand::Register(value->reg)});
                __Expr.Release(*value);
            }
            return true;
        }

        bool StatementGen::Emit_Statement(const nodes::node& statement)
        {
            if (const auto* block = dynamic_cast<const nodes::Block*>(&statement))
            {
                return Emit_Block(*block);
            }
            if (const auto* branch = dynamic_cast<const nodes::IfConstStatement*>(&statement))
            {
                return Emit_If_Const(*branch);
            }
            if (const auto* branch = dynamic_cast<const nodes::IfStatement*>(&statement))
            {
                return Emit_If(*branch);
            }
            if (const auto* loop = dynamic_cast<const nodes::WhileStatement*>(&statement))
            {
                return Emit_While(*loop);
            }
            if (const auto* loop = dynamic_cast<const nodes::ForStatement*>(&statement))
            {
                return Emit_For(*loop);
            }
            if (const auto* loop = dynamic_cast<const nodes::YieldWhenStatement*>(&statement))
            {
                return Emit_Yield_When(*loop);
            }
            if (const auto* yielded = dynamic_cast<const nodes::YieldStatement*>(&statement))
            {
                return Emit_Yield(*yielded);
            }
            if (const auto* ret = dynamic_cast<const nodes::ReturnStatement*>(&statement))
            {
                return Emit_Return(*ret);
            }
            if (const auto* tuple = dynamic_cast<const nodes::LetTupleStatement*>(&statement))
            {
                return Emit_Let_Tuple(*tuple);
            }
            if (dynamic_cast<const nodes::BreakStatement*>(&statement))
            {
                return Emit_Jump(true, statement);
            }
            if (dynamic_cast<const nodes::ContinueStatement*>(&statement))
            {
                return Emit_Jump(false, statement);
            }
            if (const auto* expression = dynamic_cast<const nodes::ExprStatement*>(&statement))
            {
                if (!expression->value)
                {
                    return true;
                }
                if (const auto* variable = dynamic_cast<const nodes::VarDecl*>(expression->value.get()))
                {
                    return Emit_Local(*variable);
                }
                return Emit_Expression(*expression->value);
            }
            if (const auto* variable = dynamic_cast<const nodes::VarDecl*>(&statement))
            {
                return Emit_Local(*variable);
            }

            __Fn.Ctx().Error("comando ainda não suportado pelo gerador de bytecode");
            return false;
        }

        bool StatementGen::Emit_If(const nodes::IfStatement& statement)
        {
            Emitter& emitter = __Fn.Emit();
            LabelId end = __Fn.Ctx().labels.Create("if.end");
            bool ok = true;

            for (size_t i = 0; i < statement.conds.size(); ++i)
            {
                LabelId next = __Fn.Ctx().labels.Create("if.next");
                if (!statement.conds[i] || !Branch_If_False(*statement.conds[i], next))
                {
                    return false;
                }
                if (i < statement.bodies.size() && statement.bodies[i])
                {
                    ok = Emit_Block(*statement.bodies[i]) && ok;
                }
                emitter.Emit(opcodes::jmp, {Operand::Label(end)});
                emitter.Bind(next);
            }

            if (statement.else_body)
            {
                ok = Emit_Block(*statement.else_body) && ok;
            }
            emitter.Bind(end);
            return ok;
        }

        // if const: the condition was evaluated by sema, so only the selected branch is generated.
        // The other branches produce no code at all.
        bool StatementGen::Emit_If_Const(const nodes::IfConstStatement& statement)
        {
            const std::size_t selected = statement.selected_branch;
            if (selected == static_cast<std::size_t>(-1))
            {
                __Fn.Ctx().Error("if const sem ramo resolvido em tempo de compilação");
                return false;
            }
            if (selected < statement.bodies.size())
            {
                return statement.bodies[selected] ? Emit_Block(*statement.bodies[selected]) : true;
            }
            if (selected == statement.conds.size() && statement.else_body)
            {
                return Emit_Block(*statement.else_body);
            }
            return true;
        }

        bool StatementGen::Emit_While(const nodes::WhileStatement& statement)
        {
            Emitter& emitter = __Fn.Emit();
            LabelId head = __Fn.Ctx().labels.Create("while.head");
            LabelId end = __Fn.Ctx().labels.Create("while.end");

            emitter.Bind(head);
            if (!statement.cond || !Branch_If_False(*statement.cond, end))
            {
                return false;
            }

            __Fn.Loops().push_back(LoopLabels{head, end, __Fn.Locals().Depth()});
            bool ok = statement.body ? Emit_Block(*statement.body) : true;
            __Fn.Loops().pop_back();

            emitter.Emit(opcodes::jmp, {Operand::Label(head)});
            emitter.Bind(end);
            return ok;
        }

        // Counted loop: for(X in N). The counter and the limit live in frame slots.
        // The named variable (for(T v in N)) refers to the counter.
        bool StatementGen::Emit_For(const nodes::ForStatement& statement)
        {
            if (!statement.iterable)
            {
                __Fn.Ctx().Error("laço for sem valor iterável");
                return false;
            }

            std::optional<Value> count = __Expr.Generate(*statement.iterable);
            if (!count)
            {
                return false;
            }
            TypeInfo type = count->type;
            if(type.arrays > 0 && type.pointers == 0 && type.references == 0)
            {
                TypeInfo element_type = type;
                --element_type.arrays;
                return Emit_Array_For(statement, std::move(*count), std::move(element_type));
            }
            if (!type.Is_Integral() || type.arrays > 0 || type.pointers > 0)
            {
                __Fn.Ctx().Error("for requires an integer count or an array");
                __Expr.Release(*count);
                return false;
            }

            TypeLayout layout = count->layout;
            Emitter& emitter = __Fn.Emit();
            Context& ctx = __Fn.Ctx();

            uint32_t limit = __Fn.Frame().Allocate(layout.size, layout.align);
            emitter.Emit(opcodes::storelocal, {Operand::Word(limit), Operand::Register(count->reg)});
            __Expr.Release(*count);

            std::optional<Value> zero = __Expr.Immediate(0, type);
            if (!zero)
            {
                return false;
            }
            uint32_t index = __Fn.Frame().Allocate(layout.size, layout.align);
            emitter.Emit(opcodes::storelocal, {Operand::Word(index), Operand::Register(zero->reg)});
            __Expr.Release(*zero);

            __Fn.Locals().Push();
            if (!statement.var_name.empty())
            {
                __Fn.Locals().Declare(statement.var_name, index, layout, type);
            }
            const size_t loop_scope_depth = __Fn.Locals().Depth();

            LabelId head = ctx.labels.Create("for.head");
            LabelId next = ctx.labels.Create("for.next");
            LabelId end = ctx.labels.Create("for.end");

            emitter.Bind(head);
            std::optional<Value> current = __Expr.Acquire_Value(type, layout);
            std::optional<Value> bound = __Expr.Acquire_Value(type, layout);
            if (!current || !bound)
            {
                return false;
            }
            emitter.Emit(opcodes::loadlocal, {Operand::Register(current->reg), Operand::Word(index)});
            emitter.Emit(opcodes::loadlocal, {Operand::Register(bound->reg), Operand::Word(limit)});
            emitter.Emit(opcodes::cmplt, {Operand::Register(current->reg), Operand::Register(bound->reg)});
            emitter.Emit(opcodes::test, {Operand::Register(current->reg)});
            emitter.Emit(opcodes::jz, {Operand::Label(end)});
            __Expr.Release(*current);
            __Expr.Release(*bound);

            __Fn.Loops().push_back(LoopLabels{next, end, loop_scope_depth});
            bool ok = statement.body ? Emit_Block(*statement.body) : true;
            __Fn.Loops().pop_back();

            emitter.Bind(next);
            std::optional<Value> step = __Expr.Acquire_Value(type, layout);
            if (!step)
            {
                return false;
            }
            emitter.Emit(opcodes::loadlocal, {Operand::Register(step->reg), Operand::Word(index)});
            emitter.Emit(opcodes::inc, {Operand::Register(step->reg)});
            emitter.Emit(opcodes::storelocal, {Operand::Word(index), Operand::Register(step->reg)});
            __Expr.Release(*step);

            emitter.Emit(opcodes::jmp, {Operand::Label(head)});
            emitter.Bind(end);
            __Fn.Locals().Pop();
            return ok;
        }

        bool StatementGen::Emit_Array_For(const nodes::ForStatement& statement, Value array, TypeInfo element_type)
        {
            Context& ctx = __Fn.Ctx();
            TypeLayout element_layout = Layout_Of(element_type);
            if(!element_layout.Is_Scalar() || element_layout.size == 0 || element_layout.size > 8)
            {
                ctx.Error("array iteration requires scalar elements up to 8 bytes");
                __Expr.Release(array);
                return false;
            }

            TypeInfo variable_type = element_type;
            if(statement.var_type)
            {
                variable_type = ctx.types.From_Type(*statement.var_type);
                if(variable_type.is_unknown || variable_type.arrays != 0 || variable_type.pointers != 0 ||
                   variable_type.references != 0)
                {
                    ctx.Error("for variable type must be a scalar element type");
                    __Expr.Release(array);
                    return false;
                }
            }
            TypeLayout variable_layout = Layout_Of(variable_type);

            Emitter& emitter = __Fn.Emit();
            const uint32_t array_slot = __Fn.Frame().Allocate(8, 8);
            const uint32_t length_slot = __Fn.Frame().Allocate(8, 8);
            const uint32_t index_slot = __Fn.Frame().Allocate(8, 8);

            emitter.Emit(opcodes::managed_retain, {Operand::Register(array.reg)});
            emitter.Emit(opcodes::storelocal, {Operand::Word(array_slot), Operand::Register(array.reg)});
            std::optional<Value> length = __Expr.Acquire_Value(TypeInfo::Primitive(LexerIds::ULONG),
                                                               Primitive_Layout(LexerIds::ULONG));
            if(!length)
            {
                __Expr.Release(array);
                return false;
            }
            emitter.Emit(opcodes::getfield, {Operand::Register(length->reg), Operand::Register(array.reg),
                                             Operand::Word(static_cast<uint32_t>(-8))});
            emitter.Emit(opcodes::storelocal, {Operand::Word(length_slot), Operand::Register(length->reg)});
            __Expr.Release(*length);
            __Expr.Release(array);

            std::optional<Value> zero = __Expr.Immediate(0, TypeInfo::Primitive(LexerIds::ULONG));
            if(!zero)
            {
                return false;
            }
            emitter.Emit(opcodes::storelocal, {Operand::Word(index_slot), Operand::Register(zero->reg)});
            __Expr.Release(*zero);

            __Fn.Locals().Push();
            uint32_t value_slot = 0;
            if(!statement.var_name.empty())
            {
                value_slot = __Fn.Frame().Allocate(variable_layout.size, variable_layout.align);
                __Fn.Locals().Declare(statement.var_name, value_slot, variable_layout, variable_type);
            }
            const size_t loop_scope_depth = __Fn.Locals().Depth();

            LabelId head = ctx.labels.Create("for.array.head");
            LabelId next = ctx.labels.Create("for.array.next");
            LabelId end = ctx.labels.Create("for.array.end");
            emitter.Bind(head);

            std::optional<Value> current_index = __Expr.Acquire_Value(TypeInfo::Primitive(LexerIds::ULONG),
                                                                      Primitive_Layout(LexerIds::ULONG));
            std::optional<Value> length_value = __Expr.Acquire_Value(TypeInfo::Primitive(LexerIds::ULONG),
                                                                     Primitive_Layout(LexerIds::ULONG));
            if(!current_index || !length_value)
            {
                if(current_index) __Expr.Release(*current_index);
                if(length_value) __Expr.Release(*length_value);
                __Fn.Locals().Pop();
                return false;
            }
            emitter.Emit(opcodes::loadlocal, {Operand::Register(current_index->reg), Operand::Word(index_slot)});
            emitter.Emit(opcodes::loadlocal, {Operand::Register(length_value->reg), Operand::Word(length_slot)});
            emitter.Emit(opcodes::cmplt, {Operand::Register(current_index->reg),
                                         Operand::Register(length_value->reg)});
            emitter.Emit(opcodes::test, {Operand::Register(current_index->reg)});
            emitter.Emit(opcodes::jz, {Operand::Label(end)});
            __Expr.Release(*current_index);
            __Expr.Release(*length_value);

            if(!statement.var_name.empty())
            {
                TypeInfo pointer_type = TypeInfo::Primitive(LexerIds::VOID);
                pointer_type.pointers = 1;
                std::optional<Value> base = __Expr.Acquire_Value(pointer_type, Pointer_Layout());
                std::optional<Value> offset = __Expr.Acquire_Value(TypeInfo::Primitive(LexerIds::ULONG),
                                                                   Primitive_Layout(LexerIds::ULONG));
                Reg loaded_reg = Register_For_Size(Column::Main, element_layout.size, element_layout.is_signed);
                if(!base || !offset || loaded_reg == Reg::None)
                {
                    if(base) __Expr.Release(*base);
                    if(offset) __Expr.Release(*offset);
                    __Fn.Locals().Pop();
                    return false;
                }
                emitter.Emit(opcodes::loadlocal, {Operand::Register(base->reg), Operand::Word(array_slot)});
                emitter.Emit(opcodes::loadlocal, {Operand::Register(offset->reg), Operand::Word(index_slot)});
                for(uint32_t scale = 1; scale < element_layout.size; scale *= 2)
                {
                    emitter.Emit(opcodes::addx,
                                 {Operand::Register(offset->reg), Operand::Register(offset->reg)});
                }
                emitter.Emit(opcodes::arrget, {Operand::Register(loaded_reg), Operand::Register(base->reg),
                                               Operand::Register(offset->reg)});
                __Expr.Release(*base);
                __Expr.Release(*offset);

                Value loaded;
                loaded.reg = loaded_reg;
                loaded.type = element_type;
                loaded.layout = element_layout;
                std::optional<Value> converted = __Expr.Convert(std::move(loaded), variable_layout);
                if(!converted)
                {
                    __Fn.Locals().Pop();
                    return false;
                }
                converted->type = variable_type;
                emitter.Emit(opcodes::storelocal, {Operand::Word(value_slot), Operand::Register(converted->reg)});
                __Expr.Release(*converted);
            }

            __Fn.Loops().push_back(LoopLabels{next, end, loop_scope_depth});
            bool ok = statement.body ? Emit_Block(*statement.body) : true;
            __Fn.Loops().pop_back();

            emitter.Bind(next);
            std::optional<Value> step = __Expr.Acquire_Value(TypeInfo::Primitive(LexerIds::ULONG),
                                                             Primitive_Layout(LexerIds::ULONG));
            if(!step)
            {
                __Fn.Locals().Pop();
                return false;
            }
            emitter.Emit(opcodes::loadlocal, {Operand::Register(step->reg), Operand::Word(index_slot)});
            emitter.Emit(opcodes::inc, {Operand::Register(step->reg)});
            emitter.Emit(opcodes::storelocal, {Operand::Word(index_slot), Operand::Register(step->reg)});
            __Expr.Release(*step);
            emitter.Emit(opcodes::jmp, {Operand::Label(head)});
            emitter.Bind(end);

            TypeInfo pointer_type = TypeInfo::Primitive(LexerIds::VOID);
            pointer_type.pointers = 1;
            std::optional<Value> array_handle = __Expr.Acquire_Value(pointer_type, Pointer_Layout());
            if(!array_handle)
            {
                __Fn.Locals().Pop();
                return false;
            }
            emitter.Emit(opcodes::loadlocal, {Operand::Register(array_handle->reg), Operand::Word(array_slot)});
            emitter.Emit(opcodes::managed_release, {Operand::Register(array_handle->reg)});
            __Expr.Release(*array_handle);
            __Fn.Locals().Pop();
            return ok;
        }

        bool StatementGen::Emit_Yield_When(const nodes::YieldWhenStatement& statement)
        {
            LocalVariable* binding = __Fn.Locals().Find_Generator_Binding();
            if (binding == nullptr)
            {
                __Fn.Ctx().Error("when yield.update() sem generator ativo");
                return false;
            }

            Emitter& emitter = __Fn.Emit();
            const size_t loop_scope_depth = __Fn.Locals().Depth();
            LabelId head = __Fn.Ctx().labels.Create("yield.update.head");
            LabelId end = __Fn.Ctx().labels.Create("yield.update.end");
            emitter.Bind(head);

            std::optional<Value> handle =
                __Expr.Acquire_Value(TypeInfo::Primitive(LexerIds::VOID), Pointer_Layout());
            std::optional<Value> available =
                __Expr.Acquire_Value(TypeInfo::Primitive(LexerIds::BOOLEAN),
                                     Primitive_Layout(LexerIds::BOOLEAN));
            if (!handle || !available)
            {
                return false;
            }
            emitter.Emit(opcodes::loadlocal,
                         {Operand::Register(handle->reg), Operand::Word(binding->generator_handle_offset)});
            emitter.Emit(opcodes::iter_next, {Operand::Register(available->reg), Operand::Register(handle->reg)});
            emitter.Emit(opcodes::test, {Operand::Register(available->reg)});
            emitter.Emit(opcodes::jz, {Operand::Label(end)});
            __Expr.Release(*available);

            std::optional<Value> current = __Expr.Acquire_Value(binding->type, binding->layout);
            if (!current)
            {
                return false;
            }
            emitter.Emit(opcodes::iter_value, {Operand::Register(current->reg), Operand::Register(handle->reg)});
            emitter.Emit(opcodes::storelocal,
                         {Operand::Word(binding->frame_offset), Operand::Register(current->reg)});
            __Expr.Release(*current);
            __Expr.Release(*handle);

            __Fn.Loops().push_back(LoopLabels{head, end, loop_scope_depth});
            bool ok = statement.body ? Emit_Block(*statement.body) : true;
            __Fn.Loops().pop_back();
            emitter.Emit(opcodes::jmp, {Operand::Label(head)});
            emitter.Bind(end);
            return ok;
        }

        bool StatementGen::Emit_Yield(const nodes::YieldStatement& statement)
        {
            if (!__Fn.Is_Generator() || !statement.value)
            {
                __Fn.Ctx().Error("instrução yield fora de uma função generator");
                return false;
            }
            std::optional<Value> value = __Expr.Generate(*statement.value);
            if (!value)
            {
                return false;
            }
            value = __Expr.Convert(*value, __Fn.Generator_Yield_Layout());
            if (!value)
            {
                return false;
            }

            std::optional<Value> cancelled =
                __Expr.Acquire_Value(TypeInfo::Primitive(LexerIds::BOOLEAN),
                                     Primitive_Layout(LexerIds::BOOLEAN));
            if (!cancelled)
            {
                __Expr.Release(*value);
                return false;
            }

            Emitter& emitter = __Fn.Emit();
            LabelId resumed = __Fn.Ctx().labels.Create("yield.resume");
            emitter.Emit(opcodes::generator_yield,
                         {Operand::Register(cancelled->reg), Operand::Register(value->reg),
                          Operand::Word(__Fn.Generator_Context_Offset())});
            emitter.Emit(opcodes::test, {Operand::Register(cancelled->reg)});
            emitter.Emit(opcodes::jz, {Operand::Label(resumed)});
            __Expr.Release(*cancelled);
            __Expr.Release(*value);
            bool ok = Emit_Cleanup(0);
            emitter.Emit(opcodes::jmp, {Operand::Label(__Fn.Exit_Label())});
            emitter.Bind(resumed);
            return ok;
        }

        bool StatementGen::Emit_Return(const nodes::ReturnStatement& statement)
        {
            Emitter& emitter = __Fn.Emit();
            const TypeLayout& layout = __Fn.Return_Layout();

            if (statement.value)
            {
                if (layout.Is_Void())
                {
                    __Fn.Ctx().Error("retorno com valor em função void");
                    return false;
                }
                std::optional<Value> value = __Expr.Generate(*statement.value);
                if (!value)
                {
                    return false;
                }
                if (__Fn.Is_Async() && value->type.is_promise)
                {
                    value = __Expr.Await_Value(std::move(*value));
                    if (!value)
                    {
                        return false;
                    }
                }
                std::optional<Value> converted = __Expr.Convert(*value, layout);
                if (!converted)
                {
                    return false;
                }
                emitter.Emit(opcodes::mov, {Operand::Register(Return_Register(layout.size, layout.is_signed)),
                                            Operand::Register(converted->reg)});
                converted->owns_managed_reference = false;
                __Expr.Release(*converted);
            }
            else if (!layout.Is_Void())
            {
                __Fn.Ctx().Error("retorno sem valor em função não void");
                return false;
            }

            if (!Emit_Cleanup(0))
            {
                return false;
            }
            emitter.Emit(opcodes::jmp, {Operand::Label(__Fn.Exit_Label())});
            return true;
        }

        bool StatementGen::Emit_Jump(bool is_break, const nodes::node& /*origin*/)
        {
            if (__Fn.Loops().empty())
            {
                __Fn.Ctx().Error(is_break ? "break fora de laço" : "continue fora de laço");
                return false;
            }
            const LoopLabels& loop = __Fn.Loops().back();
            if (!Emit_Cleanup(loop.scope_depth))
            {
                return false;
            }
            __Fn.Emit().Emit(opcodes::jmp, {Operand::Label(is_break ? loop.break_label : loop.continue_label)});
            return true;
        }

        bool StatementGen::Emit_Local(const nodes::VarDecl& variable)
        {
            Context& ctx = __Fn.Ctx();
            if (variable.is_yield)
            {
                if (!variable.init || !variable.type)
                {
                    ctx.Error("declaração yield local incompleta: " + variable.name);
                    return false;
                }
                std::optional<Value> generator = __Expr.Generate(*variable.init);
                if (!generator)
                {
                    return false;
                }
                if (!generator->type.is_generator || !generator->type.generated)
                {
                    __Expr.Release(*generator);
                    ctx.Error("inicializador de '" + variable.name + "' não é um generator");
                    return false;
                }

                TypeInfo type = ctx.types.From_Type(*variable.type);
                TypeLayout layout = Layout_Of(type);
                uint32_t handle_offset = __Fn.Frame().Allocate(8, 8);
                uint32_t value_offset = __Fn.Frame().Allocate(layout.size, layout.align);
                LocalVariable& local = __Fn.Locals().Declare(variable.name, value_offset, layout, type);
                local.is_volatile = variable.is_volatile;
                if (const auto* text = dynamic_cast<const nodes::StringLiteral*>(variable.init.get()))
                    local.constant_string_literal = text->value;
                local.is_generator_binding = true;
                local.generator_handle_offset = handle_offset;
                __Fn.Emit().Emit(opcodes::storelocal,
                                 {Operand::Word(handle_offset), Operand::Register(generator->reg)});
                generator->owns_managed_reference = false;
                __Expr.Release(*generator);

                std::optional<Value> initial = __Expr.Immediate(0, type);
                if (!initial)
                {
                    return false;
                }
                __Fn.Emit().Emit(opcodes::storelocal,
                                 {Operand::Word(value_offset), Operand::Register(initial->reg)});
                __Expr.Release(*initial);
                local.is_initialized = true;
                return true;
            }
            bool inferred = !variable.type || dynamic_cast<const nodes::AutoType*>(variable.type.get()) != nullptr;

            if (inferred)
            {
                if (!variable.init)
                {
                    ctx.Error("variável auto sem inicializador: " + variable.name);
                    return false;
                }
                std::optional<Value> value = __Expr.Generate(*variable.init);
                if (!value)
                {
                    return false;
                }
                uint32_t offset = __Fn.Frame().Allocate(value->layout.size, value->layout.align);
                __Fn.Locals().Declare(variable.name, offset, value->layout, value->type).is_volatile = variable.is_volatile;
__Fn.Locals().Find(variable.name)->owns_instance = Is_Managed_Instance(value->type);
                bool ok = __Expr.Store_Variable(variable.name, *value, variable);
                __Expr.Release(*value);
                return ok;
            }

            TypeInfo type = ctx.types.From_Type(*variable.type);
            TypeLayout layout = Layout_Of(type);
            if (Register_For_Layout(layout, Column::Second) == Reg::None)
            {
                ctx.Error("tipo de variável local ainda não suportado: " + variable.name);
                return false;
            }

            uint32_t offset = __Fn.Frame().Allocate(layout.size, layout.align);
            __Fn.Locals().Declare(variable.name, offset, layout, type).is_volatile = variable.is_volatile;
            if (LocalVariable* local = __Fn.Locals().Find(variable.name))
                if (type.is_const)
                    if (const auto* text = dynamic_cast<const nodes::StringLiteral*>(variable.init.get()))
                        local->constant_string_literal = text->value;
__Fn.Locals().Find(variable.name)->owns_instance = Is_Managed_Instance(type);
            if (!variable.init)
            {
                if (type.is_promise)
                {
                    std::optional<Value> zero = __Expr.Immediate(0, type);
                    if (!zero)
                    {
                        return false;
                    }
                    bool ok = __Expr.Store_Variable(variable.name, *zero, variable);
                    __Expr.Release(*zero);
                    return ok;
                }
                return true;
            }

            std::optional<Value> value = __Expr.Generate(*variable.init);
            if (!value)
            {
                return false;
            }
            if (LocalVariable* local = __Fn.Locals().Find(variable.name);
                local != nullptr && local->type.is_promise && value->type.is_promise)
            {
                local->type = value->type;
            }
            bool ok = __Expr.Store_Variable(variable.name, *value, variable);
            __Expr.Release(*value);
            return ok;
        }

        bool StatementGen::Emit_Let_Tuple(const nodes::LetTupleStatement& statement)
        {
            if (!statement.value)
            {
                __Fn.Ctx().Error("let de tupla sem inicializador");
                return false;
            }
            std::optional<Value> value = __Expr.Generate(*statement.value);
            if (!value)
            {
                return false;
            }
            if (!value->type.is_tuple || value->items.size() != statement.names.size())
            {
                __Expr.Release(*value);
                __Fn.Ctx().Error("let exige uma tupla com a mesma quantidade de itens");
                return false;
            }

            bool ok = true;
            for (std::size_t i = 0; i < statement.names.size(); ++i)
            {
                Value& item = value->items[i];
                TypeInfo type = item.type;
                TypeLayout layout = item.layout;
                uint32_t offset = __Fn.Frame().Allocate(layout.size, layout.align);
                __Fn.Locals().Declare(statement.names[i], offset, layout, type);
                if (!__Expr.Store_Variable(statement.names[i], item, statement))
                {
                    ok = false;
                }
                __Expr.Release(item);
            }
            __Expr.Release(*value);
            return ok;
        }

        bool StatementGen::Emit_Expression(const nodes::node& value)
        {
            std::optional<Value> result = __Expr.Generate_Node(value);
            if (!result)
            {
                return false;
            }
            __Expr.Release(*result);
            return true;
        }

        bool StatementGen::Branch_If_False(const nodes::Expr& condition, LabelId target)
        {
            std::optional<Value> value = __Expr.Generate(condition);
            if (!value)
            {
                return false;
            }
            __Fn.Emit().Emit(opcodes::test, {Operand::Register(value->reg)});
            __Fn.Emit().Emit(opcodes::jz, {Operand::Label(target)});
            __Expr.Release(*value);
            return true;
        }
    }
}
