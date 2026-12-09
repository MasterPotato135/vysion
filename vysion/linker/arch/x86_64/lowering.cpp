#include <algorithm>
#include <bytegen/instructions.hpp>
#include <bytegen/registers.hpp>
#include <builtins/syscalls.hpp>
#include <linker/arch/x86_64/lowering.hpp>
#include <string>

namespace vysionc
{
    namespace linker
    {
        namespace x64
        {
            namespace
            {
                using Reg = bytegen::Reg;
                using Column = bytegen::Column;
                using OperandKind = bytegen::OperandKind;
                using SectionKind = bytegen::SectionKind;

                // Vysion register columns map to fixed machine registers.
                // Scratch registers r8 to r11 are never visible to the bytecode.
                Gpr Native(Reg reg)
                {
                    switch (bytegen::Column_Of(reg))
                    {
                        case Column::Main:
                            return Gpr::Rax;
                        case Column::Second:
                            return Gpr::Rcx;
                        case Column::Next:
                            return Gpr::Rdx;
                        case Column::Base:
                            return Gpr::Rbx;
                        case Column::Offset:
                            return Gpr::Rsi;
                    }
                    return Gpr::Rax;
                }

                // div reads rax and rdx implicitly, so their bytecode values are moved aside first.
                Gpr Saved(Gpr reg)
                {
                    if (reg == Gpr::Rax)
                    {
                        return Gpr::R10;
                    }
                    if (reg == Gpr::Rdx)
                    {
                        return Gpr::R11;
                    }
                    return reg;
                }

                Condition Condition_Of(opcodes op, bool is_signed)
                {
                    switch (op)
                    {
                        case opcodes::cmpeq:
                            return Condition::Equal;
                        case opcodes::cmpne:
                            return Condition::NotEqual;
                        case opcodes::cmplt:
                            return is_signed ? Condition::Less : Condition::Below;
                        case opcodes::cmple:
                            return is_signed ? Condition::LessEqual : Condition::BelowEqual;
                        case opcodes::cmpgt:
                            return is_signed ? Condition::Greater : Condition::Above;
                        case opcodes::cmpge:
                            return is_signed ? Condition::GreaterEqual : Condition::AboveEqual;
                        default:
                            return Condition::Equal;
                    }
                }

                bool Is_Compare(opcodes op)
                {
                    switch (op)
                    {
                        case opcodes::cmpeq:
                        case opcodes::cmpne:
                        case opcodes::cmplt:
                        case opcodes::cmple:
                        case opcodes::cmpgt:
                        case opcodes::cmpge:
                            return true;
                        default:
                            return false;
                    }
                }

                bool Is_Branch(opcodes op)
                {
                    return op == opcodes::jmp || op == opcodes::jz || op == opcodes::jnz || op == opcodes::call;
                }

                bool Is_Task_Operation(opcodes op)
                {
                    return op == opcodes::task_create || op == opcodes::task_start ||
                           op == opcodes::await || op == opcodes::task_await ||
                           op == opcodes::task_input_create || op == opcodes::task_await_ptr ||
                           op == opcodes::task_retain || op == opcodes::task_release ||
                           op == opcodes::task_worker_release || op == opcodes::generator_create ||
                           op == opcodes::managed_retain || op == opcodes::managed_release ||
                           op == opcodes::generator_context || op == opcodes::generator_arg ||
                           op == opcodes::generator_cancelled || op == opcodes::generator_yield ||
                           op == opcodes::generator_done || op == opcodes::iter_next ||
                           op == opcodes::iter_value || op == opcodes::iter_free ||
                           op == opcodes::obj_new || op == opcodes::newarr;
                }

                bool Is_System(opcodes op)
                {
                    return static_cast<uint16_t>(op) >= static_cast<uint16_t>(opcodes::sys_getcursor) &&
                           static_cast<uint16_t>(op) <= static_cast<uint16_t>(opcodes::sys_console_isenabled);
                }

                bool Is_Native(opcodes op)
                {
                    switch (op)
                    {
                        case opcodes::nop:
                        case opcodes::movi:
                        case opcodes::mov:
                        case opcodes::loadlocal:
                        case opcodes::storelocal:
                        case opcodes::ld:
                        case opcodes::ldi:
                        case opcodes::ldr:
                        case opcodes::arrget:
                        case opcodes::arrset:
                        case opcodes::getfield:
                        case opcodes::setfield:
                        case opcodes::reinterpret:
                        case opcodes::fadd:
                        case opcodes::fsub:
                        case opcodes::fmul:
                        case opcodes::fdiv:
                        case opcodes::fcmp:
                        case opcodes::wr:
                        case opcodes::push:
                        case opcodes::pop:
                        case opcodes::stackfree:
                        case opcodes::enter:
                        case opcodes::leave:
                        case opcodes::ret:
                        case opcodes::async_ret:
                        case opcodes::localaddr:
                        case opcodes::async_arg:
                        case opcodes::task_getarg:
                        case opcodes::atomic_loadr:
                        case opcodes::atomic_storer:
                        case opcodes::atomic_addr:
                        case opcodes::atomic_subr:
                        case opcodes::async_context:
                        case opcodes::async_result:
                        case opcodes::arg:
                        case opcodes::call:
                        case opcodes::callr:
                        case opcodes::module_load:
                        case opcodes::module_has:
                        case opcodes::module_getproc:
                        case opcodes::jmp:
                        case opcodes::jz:
                        case opcodes::jnz:
                        case opcodes::test:
                        case opcodes::cmpeq:
                        case opcodes::cmpne:
                        case opcodes::cmplt:
                        case opcodes::cmple:
                        case opcodes::cmpgt:
                        case opcodes::cmpge:
                        case opcodes::addx:
                        case opcodes::subx:
                        case opcodes::andx:
                        case opcodes::orx:
                        case opcodes::xorx:
                        case opcodes::multx:
                        case opcodes::divx:
                        case opcodes::modx:
                        case opcodes::shlx:
                        case opcodes::shrx:
                        case opcodes::sarx:
                        case opcodes::neg:
                        case opcodes::not_:
                        case opcodes::inc:
                        case opcodes::trunc:
                        case opcodes::zext:
                        case opcodes::sext:
                            return true;
                        default:
                            return false;
                    }
                }

                std::string Name_Of(opcodes op)
                {
                    const char* name = builtins::Name_Of(op);
                    if (name[0] != '\0')
                    {
                        return std::string(builtins::kSystemNamespace) + "." + name;
                    }
                    return "opcode " + std::to_string(static_cast<uint16_t>(op));
                }
            }

            Lowering::Lowering(const std::vector<Instruction>& instructions, uint32_t entry_offset, uint32_t code_size,
                               const LoweringEnvironment& environment)
                : __Instructions(instructions),
                  __Entry_Offset(entry_offset),
                  __Code_Size(code_size),
                  __Environment(environment)
            {
            }

            bool Lowering::Run(LoweredCode& out)
            {
                if (!Analyze())
                {
                    return false;
                }

                __Main = __Environment.is_dll ? kNone : Index_Of(__Entry_Offset);
                if (!__Environment.is_dll && (__Main == kNone || __Main >= Count()))
                {
                    __Environment.diagnostics.Error("ponto de entrada não corresponde a uma instrução");
                    return false;
                }

                // Branch widths only grow, so this loop converges in at most one round per branch.
                for (uint32_t round = 0; round <= Count() + 1; ++round)
                {
                    if (!Emit_All())
                    {
                        return false;
                    }

                    bool changed = false;
                    for (const Branch& branch : __As.Branches())
                    {
                        if (!__As.Fits(branch))
                        {
                            __Near[branch.owner] = 1;
                            changed = true;
                        }
                    }

                    if (!changed)
                    {
                        __As.Resolve_Branches();
                        out.bytes = __As.Bytes();
                        out.references = __As.References();
                        out.instruction_offsets = __Instruction_Positions;
                        for (Reference& reference : out.references)
                        {
                            if (reference.kind == ReferenceKind::CodeLabel)
                            {
                                uint32_t target = __As.Label_Position(reference.index);
                                if (target == kNone)
                                {
                                    __Environment.diagnostics.Error("referência para função async inválida");
                                    return false;
                                }
                                reference.kind = ReferenceKind::Section;
                                reference.index = static_cast<uint32_t>(bytegen::SectionKind::Code);
                                reference.addend = target;
                            }
                        }
                        out.entry = __Entry_Position;
                        return true;
                    }
                }

                __Environment.diagnostics.Error("relaxamento de desvios não convergiu");
                return false;
            }

            uint32_t Lowering::Count() const
            {
                return static_cast<uint32_t>(__Instructions.size());
            }

            uint32_t Lowering::Index_Of(uint64_t offset) const
            {
                if (offset == __Code_Size)
                {
                    return Count();
                }
                auto it = std::lower_bound(__Instructions.begin(), __Instructions.end(), offset,
                                           [](const Instruction& inst, uint64_t value)
                                           {
                                               return static_cast<uint64_t>(inst.offset) < value;
                                           });
                if (it != __Instructions.end() && it->offset == offset)
                {
                    return static_cast<uint32_t>(it - __Instructions.begin());
                }
                return kNone;
            }

            // Follows unconditional jumps so that branches land directly on the final destination.
            uint32_t Lowering::Thread(uint32_t target) const
            {
                const uint32_t count = Count();
                for (uint32_t steps = 0; steps < count && target < count && __Instructions[target].op == opcodes::jmp;
                     ++steps)
                {
                    target = __Target[target];
                }
                return target;
            }

            // Frame offsets are relative to the start of the frame, which sits at rbp - frame.
            int32_t Lowering::Local(int64_t offset) const
            {
                return static_cast<int32_t>(offset) - static_cast<int32_t>(__Frame);
            }

            bool Lowering::Analyze()
            {
                const uint32_t count = Count();
                __Target.assign(count, kNone);
                __Arity.assign(count, 0);
                __Skip.assign(count, 0);
                __Fused.assign(count, 0);
                __Near.assign(count + 1, 0);

                std::vector<uint8_t> is_target(count + 1, 0);
                bool ok = true;

                for (uint32_t i = 0; i < count; ++i)
                {
                    const Instruction& inst = __Instructions[i];

                    for (const DecodedOperand& operand : inst.operands)
                    {
                        if (operand.kind == OperandKind::Register && operand.reg == Reg::Flags)
                        {
                            __Environment.diagnostics.Error("registrador de flags não suportado pelo backend x86-64");
                            ok = false;
                        }
                    }

                    SystemCall call;
                    if (!Is_Supported(inst, call))
                    {
                        ok = false;
                    }

                    if (Is_Branch(inst.op))
                    {
                        uint32_t target = Index_Of(static_cast<uint64_t>(inst.operands[0].value));
                        if (target == kNone)
                        {
                            __Environment.diagnostics.Error("desvio para um endereço que não é início de instrução");
                            ok = false;
                            continue;
                        }
                        __Target[i] = target;
                        is_target[target] = 1;
                    }
                    else if (inst.op == opcodes::task_create || inst.op == opcodes::generator_create)
                    {
                        uint32_t target = Index_Of(static_cast<uint64_t>(inst.operands[1].value));
                        if (target == kNone || target >= count)
                        {
                            __Environment.diagnostics.Error("task_create aponta para uma função inválida");
                            ok = false;
                            continue;
                        }
                        __Target[i] = target;
                        is_target[target] = 1;
                    }

                    if (inst.op == opcodes::enter)
                    {
                        uint32_t arity = 0;
                        // Parameter loads are interleaved with local stores in generated prologues.
                        for (uint32_t parameter = i + 1; parameter < count &&
                                                              __Instructions[parameter].op != opcodes::enter;
                             ++parameter)
                        {
                            if (__Instructions[parameter].op == opcodes::arg)
                            {
                                ++arity;
                            }
                        }
                        __Arity[i] = arity;
                    }
                    else if (inst.op == opcodes::task_input_create)
                    {
                        __Has_Task_Input = true;
                    }
                }

                if (!ok)
                {
                    return false;
                }

                for (uint32_t i = 0; i < count; ++i)
                {
                    const Instruction& inst = __Instructions[i];
                    // Do not fold or remove memory operations here. Volatile declarations
                    // lower to the same explicit loads/stores as other variables, and this
                    // pass must preserve each access and its order.
                    switch (inst.op)
                    {
                        case opcodes::nop:
                            __Skip[i] = 1;
                            break;

                        case opcodes::mov:
                            if (inst.operands[0].reg == inst.operands[1].reg)
                            {
                                __Skip[i] = 1;
                            }
                            break;

                        case opcodes::jmp:
                        case opcodes::jz:
                        case opcodes::jnz:
                            // A branch to the next instruction does nothing, whatever the flags.
                            if (Thread(__Target[i]) == i + 1)
                            {
                                __Skip[i] = 1;
                            }
                            break;

                        default:
                            if (Is_Compare(inst.op) && i + 2 < count)
                            {
                                const Instruction& test = __Instructions[i + 1];
                                const Instruction& branch = __Instructions[i + 2];
                                bool pattern = test.op == opcodes::test &&
                                               test.operands[0].reg == inst.operands[0].reg &&
                                               (branch.op == opcodes::jz || branch.op == opcodes::jnz);

                                // Fusion needs the flags to reach the branch unchanged, so no other path may enter it.
                                if (pattern && !is_target[i + 1] && !is_target[i + 2] &&
                                    Thread(__Target[i + 2]) != i + 3)
                                {
                                    __Fused[i] = 1;
                                    __Skip[i + 1] = 1;
                                    __Skip[i + 2] = 1;
                                }
                            }
                            break;
                    }
                }
                return true;
            }

            bool Lowering::Is_Supported(const Instruction& inst, SystemCall& call)
            {
                if (Is_Native(inst.op) || Is_Task_Operation(inst.op))
                {
                    return true;
                }
                if (inst.op == opcodes::exit || Is_System(inst.op))
                {
                    if (__Environment.resolve(inst.op, call))
                    {
                        return true;
                    }
                }
                __Environment.diagnostics.Error("operação não suportada pelo backend Windows x86-64: " +
                                                Name_Of(inst.op));
                return false;
            }

            bool Lowering::Emit_All()
            {
                const uint32_t count = Count();
                __As.Clear();
                __Instruction_Positions.assign(count, 0);
                uint32_t local_labels = 0;
                for (const Instruction& inst : __Instructions)
                {
                    if (inst.op == opcodes::task_create)
                    {
                        local_labels += 2;
                    }
                    else if (inst.op == opcodes::task_start)
                    {
                        ++local_labels;
                    }
                    else if (inst.op == opcodes::await || inst.op == opcodes::task_await)
                    {
                        local_labels += 2;
                    }
                    else if (inst.op == opcodes::task_input_create)
                    {
                        local_labels += 2;
                    }
                    else if (inst.op == opcodes::task_await_ptr)
                    {
                        ++local_labels;
                    }
                    else if (inst.op == opcodes::task_retain)
                    {
                        ++local_labels;
                    }
                    else if (inst.op == opcodes::task_release || inst.op == opcodes::task_worker_release)
                    {
                        local_labels += 3;
                    }
                    else if (inst.op == opcodes::managed_retain || inst.op == opcodes::managed_release)
                    {
                        ++local_labels;
                    }
                    else if (inst.op == opcodes::obj_new)
                    {
                        ++local_labels;
                    }
                    else if (inst.op == opcodes::newarr)
                    {
                        local_labels += 2;
                    }
                    else if (inst.op == opcodes::generator_create)
                    {
                        local_labels += 8;
                    }
                    else if (inst.op == opcodes::iter_next)
                    {
                        local_labels += 8;
                    }
                    else if (inst.op == opcodes::iter_free)
                    {
                        local_labels += 16;
                    }
                    else if (inst.op == opcodes::generator_yield)
                    {
                        local_labels += 8;
                    }
                    else if (inst.op == opcodes::generator_cancelled)
                    {
                        local_labels += 4;
                    }
                    else if (inst.op == opcodes::generator_done)
                    {
                        local_labels += 4;
                    }
                }
                if (__Has_Task_Input)
                {
                    local_labels += 7;
                }
                __As.Reserve_Labels(count + (__Has_Task_Input ? 2 : 1) + local_labels);
                __Next_Local_Label = count + (__Has_Task_Input ? 2 : 1);
                __Depth = 0;
                __Frame = 0;
                __Arguments = 0;

                for (uint32_t i = 0; i < count; ++i)
                {
                    __As.Bind(i);
                    __Instruction_Positions[i] = __As.Size();
                    if (__Skip[i])
                    {
                        continue;
                    }
                    if (!Emit(i))
                    {
                        return false;
                    }
                }
                if (__Has_Task_Input)
                {
                    __As.Bind(count);
                    if (!__Environment.is_dll && !Emit_Entry())
                    {
                        return false;
                    }
                    __As.Bind(count + 1);
                    return Emit_Task_Input_Worker();
                }
                __As.Bind(count);
                if(__Environment.is_dll)
                {
                    return true;
                }
                return Emit_Entry();
            }

            // Entry stub: aligns the stack, calls Main.main and exits the process with code 0.
            bool Lowering::Emit_Entry()
            {
                const CallingConvention& convention = __Environment.convention;
                __Entry_Position = __As.Size();
                __Depth = 0;

                // The loader enters with rsp = 8 (mod 16); this makes it 16-byte aligned.
                __As.Arith_Imm(extension::kSub, Gpr::Rsp, static_cast<int32_t>(convention.shadow_space + 8));
                __As.Call(__Main, Count());
                __As.Op_Reg(encoding::kXor, 4, convention.arguments[0], convention.arguments[0], false);
                return Emit_Import_Call(opcodes::exit);
            }

            bool Lowering::Emit(uint32_t index)
            {
                const Instruction& inst = __Instructions[index];
                const std::vector<DecodedOperand>& ops = inst.operands;

                if (Is_Compare(inst.op))
                {
                    Emit_Compare(index, __Fused[index] != 0);
                    return true;
                }

                switch (inst.op)
                {
                    case opcodes::movi:
                        Load_Immediate(ops[0].reg, ops[1].value);
                        return true;

                    case opcodes::mov:
                        Convert(Native(ops[0].reg), bytegen::Bytes_Of(ops[0].reg), Native(ops[1].reg),
                                bytegen::Bytes_Of(ops[1].reg), bytegen::Is_Signed(ops[1].reg));
                        return true;

                    case opcodes::loadlocal:
                    {
                        uint32_t size = bytegen::Bytes_Of(ops[0].reg);
                        __As.Op_Rbp(encoding::kMovLoad, size, Native(ops[0].reg), size == 1, Local(ops[1].value));
                        return true;
                    }

                    case opcodes::storelocal:
                    {
                        uint32_t size = bytegen::Bytes_Of(ops[1].reg);
                        __As.Op_Rbp(encoding::kMovStore, size, Native(ops[1].reg), size == 1, Local(ops[0].value));
                        return true;
                    }

                    case opcodes::ld:
                        return Emit_Global_Load(ops[0].reg, ops[1]);

                    case opcodes::ldi:
                        return Emit_Address_Load(ops[0].reg, ops[1]);

                    case opcodes::ldr:
                        __As.Op_Base(encoding::kMovLoad, 8, Native(ops[0].reg), Native(ops[1].reg));
                        return true;

                    case opcodes::arrget:
                    {
                        Mov(Gpr::R11, Native(ops[1].reg));
                        __As.Op_Reg(encoding::kAdd, 8, Native(ops[2].reg), Gpr::R11, false);
                        __As.Op_Base(encoding::kMovLoad, bytegen::Bytes_Of(ops[0].reg), Native(ops[0].reg), Gpr::R11);
                        return true;
                    }

                    case opcodes::arrset:
                    {
                        Mov(Gpr::R11, Native(ops[0].reg));
                        __As.Op_Reg(encoding::kAdd, 8, Native(ops[1].reg), Gpr::R11, false);
                        __As.Op_Base(encoding::kMovStore, bytegen::Bytes_Of(ops[2].reg), Native(ops[2].reg), Gpr::R11);
                        return true;
                    }

                    // Bitcast: the bits are kept as they are, so the copy is the whole conversion.
                    // A transfer inside one register (the IEEE domain marker) changes no bit and emits nothing.
                    case opcodes::reinterpret:
                        if (ops[0].reg != ops[1].reg)
                        {
                            Mov(Native(ops[0].reg), Native(ops[1].reg));
                        }
                        return true;

                    // Scalar float arithmetic on values held in general-purpose registers:
                    // movq xmm0, a; movq xmm1, b; op xmm0, xmm1; movq a, xmm0.
                    case opcodes::fadd:
                        Emit_Float_Arith(ops[0].reg, ops[1].reg, sse::kAdd);
                        return true;
                    case opcodes::fsub:
                        Emit_Float_Arith(ops[0].reg, ops[1].reg, sse::kSub);
                        return true;
                    case opcodes::fmul:
                        Emit_Float_Arith(ops[0].reg, ops[1].reg, sse::kMul);
                        return true;
                    case opcodes::fdiv:
                        Emit_Float_Arith(ops[0].reg, ops[1].reg, sse::kDiv);
                        return true;
                    case opcodes::fcmp:
                        Emit_Float_Compare(ops[0].reg, ops[1].reg, ops[2].reg,
                                           static_cast<FloatCompare>(ops[3].value));
                        return true;

                    // Object fields are 8-byte slots at a constant offset from the block's data pointer.
                    case opcodes::getfield:
                        Mov(Gpr::R11, Native(ops[1].reg));
                        if (ops[2].value != 0)
                        {
                            __As.Arith_Imm(extension::kAdd, Gpr::R11, static_cast<int32_t>(ops[2].value));
                        }
                        __As.Op_Base(encoding::kMovLoad, 8, Native(ops[0].reg), Gpr::R11);
                        return true;

                    case opcodes::setfield:
                        Mov(Gpr::R11, Native(ops[0].reg));
                        if (ops[1].value != 0)
                        {
                            __As.Arith_Imm(extension::kAdd, Gpr::R11, static_cast<int32_t>(ops[1].value));
                        }
                        __As.Op_Base(encoding::kMovStore, 8, Native(ops[2].reg), Gpr::R11);
                        return true;

                    case opcodes::wr:
                        return Emit_Global_Store(ops[0], ops[1].reg);

                    case opcodes::push:
                        __As.Push(Native(ops[0].reg));
                        __Depth += 8;
                        return true;

                    case opcodes::pop:
                        __As.Pop(Native(ops[0].reg));
                        if (__Depth >= 8)
                        {
                            __Depth -= 8;
                        }
                        return true;

                    case opcodes::stackfree:
                    {
                        uint32_t bytes = static_cast<uint32_t>(ops[0].value);
                        __As.Arith_Imm(extension::kAdd, Gpr::Rsp, static_cast<int32_t>(bytes));
                        __Depth = bytes > __Depth ? 0 : __Depth - bytes;
                        return true;
                    }

                    case opcodes::enter:
                        return Emit_Enter(index, ops[0].value);

                    case opcodes::leave:
                        __As.Leave();
                        return true;

                    case opcodes::ret:
                        __As.Ret();
                        return true;

                    case opcodes::async_ret:
                        __As.Ret();
                        return true;

                    case opcodes::task_create:
                        return Emit_Task_Create(index, ops);

                    case opcodes::generator_create:
                        return Emit_Generator_Create(index, ops);

                    case opcodes::iter_next:
                        return Emit_Generator_Next(index, ops);

                    case opcodes::iter_value:
                    {
                        Gpr handle = Native(ops[1].reg);
                        Mov(Gpr::R10, handle);
                        __As.Arith_Imm(extension::kAdd, Gpr::R10, 32);
                        uint32_t size = bytegen::Bytes_Of(ops[0].reg);
                        __As.Op_Base(encoding::kMovLoad, size, Native(ops[0].reg), Gpr::R10);
                        return true;
                    }

                    case opcodes::iter_free:
                        return Emit_Generator_Free(index, ops);

                    case opcodes::generator_context:
                        __As.Op_Rbp(encoding::kMovStore, 8, Gpr::Rcx, false, Local(ops[0].value));
                        return true;

                    case opcodes::generator_arg:
                    {
                        Mov(Gpr::R10, Gpr::Rcx);
                        __As.Arith_Imm(extension::kAdd, Gpr::R10,
                                       40 + 8 * static_cast<int32_t>(ops[1].value));
                        uint32_t size = bytegen::Bytes_Of(ops[0].reg);
                        __As.Op_Base(encoding::kMovLoad, size, Native(ops[0].reg), Gpr::R10);
                        return true;
                    }

                    case opcodes::generator_cancelled:
                        return Emit_Generator_Cancelled(index, ops);

                    case opcodes::generator_yield:
                        return Emit_Generator_Yield(index, ops);

                    case opcodes::generator_done:
                        return Emit_Generator_Done(index, ops);

                    case opcodes::task_input_create:
                        return Emit_Task_Input_Create(index, ops);

                    case opcodes::task_start:
                        return Emit_Task_Start(index, ops);

                    case opcodes::await:
                        return Emit_Await(index, ops);

                    case opcodes::localaddr:
                        __As.Op_Rbp(encoding::kLea, 8, Native(ops[0].reg), false, Local(ops[1].value));
                        return true;

                    case opcodes::async_arg:
                    {
                        Mov(Gpr::R10, Gpr::Rcx);
                        __As.Arith_Imm(extension::kAdd, Gpr::R10,
                                       16 + 8 * static_cast<int32_t>(ops[1].value));
                        uint32_t size = bytegen::Bytes_Of(ops[0].reg);
                        __As.Op_Base(encoding::kMovLoad, size, Native(ops[0].reg), Gpr::R10);
                        return true;
                    }

                    case opcodes::task_getarg:
                    {
                        Mov(Gpr::R10, Native(ops[1].reg));
                        __As.Arith_Imm(extension::kAdd, Gpr::R10,
                                       16 + 8 * static_cast<int32_t>(ops[2].value));
                        __As.Op_Base(encoding::kMovLoad, 8, Native(ops[0].reg), Gpr::R10);
                        return true;
                    }

                    case opcodes::task_await:
                        return Emit_Task_Await(index, ops);

                    case opcodes::task_await_ptr:
                        return Emit_Task_Await_Pointer(index, ops);

                    case opcodes::task_retain:
                        return Emit_Task_Retain(index, ops);

                    case opcodes::task_release:
                        return Emit_Task_Release(index, ops);

                    case opcodes::task_worker_release:
                        return Emit_Task_Worker_Release(index, ops);

                    case opcodes::obj_new:
                        return Emit_Object_New(index, ops);

                    case opcodes::newarr:
                        return Emit_Array_New(index, ops);

                    case opcodes::managed_retain:
                        return Emit_Managed_Retain(index, Native(ops[0].reg));

                    case opcodes::managed_release:
                        return Emit_Managed_Release(index, Native(ops[0].reg));

                    case opcodes::async_context:
                        __As.Op_Rbp(encoding::kMovStore, 8, Gpr::Rcx, false, Local(ops[0].value));
                        return true;

                    case opcodes::async_result:
                    {
                        __As.Op_Rbp(encoding::kMovLoad, 8, Gpr::R10, false, Local(ops[0].value));
                        Mov(Gpr::R11, Gpr::R10);
                        __As.Arith_Imm(extension::kAdd, Gpr::R11, 8);
                        __As.Op_Base(encoding::kMovLoad, 4, Gpr::R11, Gpr::R11);
                        __As.Op_Reg(encoding::kAdd, 8, Gpr::R11, Gpr::R11, false);
                        __As.Op_Reg(encoding::kAdd, 8, Gpr::R11, Gpr::R11, false);
                        __As.Op_Reg(encoding::kAdd, 8, Gpr::R11, Gpr::R11, false);
                        __As.Arith_Imm(extension::kAdd, Gpr::R11, 16);
                        __As.Op_Reg(encoding::kAdd, 8, Gpr::R11, Gpr::R10, false);
                        __As.Op_Base(encoding::kMovStore, 8, Native(ops[1].reg), Gpr::R10);
                        __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                        __As.Mov_Imm(Gpr::R11, 8, 1);
                        __As.Op_Base(encoding::kMovStore, 8, Gpr::R11, Gpr::R10);
                        return true;
                    }

                    case opcodes::atomic_loadr:
                    {
                        uint32_t size = bytegen::Bytes_Of(ops[0].reg);
                        __As.Op_Base(encoding::kMovLoad, size, Native(ops[0].reg), Native(ops[1].reg));
                        return true;
                    }

                    case opcodes::atomic_storer:
                    {
                        uint32_t size = bytegen::Bytes_Of(ops[1].reg);
                        __As.Op_Base(encoding::kXchg, size, Native(ops[1].reg), Native(ops[0].reg));
                        return true;
                    }

                    case opcodes::atomic_addr:
                    case opcodes::atomic_subr:
                    {
                        uint32_t size = bytegen::Bytes_Of(ops[0].reg);
                        Gpr result = Native(ops[0].reg);
                        Gpr value = Native(ops[2].reg);
                        if (result != value)
                        {
                            __As.Op_Reg(encoding::kMovRegReg, size, value, result, size == 1);
                        }
                        if (inst.op == opcodes::atomic_subr)
                        {
                            __As.Op_Ext(encoding::kGroupUnary, size, extension::kNeg, result, size == 1);
                        }
                        __As.Lock_Op_Base(encoding::kXadd, size, result, Native(ops[1].reg));
                        return true;
                    }

                    case opcodes::arg:
                        return Emit_Argument(ops[0].reg, ops[1].value);

                    case opcodes::call:
                        __As.Call(__Target[index], index);
                        return true;

                    case opcodes::callr:
                        __As.Call_Register(Native(ops[0].reg));
                        return true;

                    case opcodes::module_load:
                    {
                        Mov(Gpr::R10, Native(ops[1].reg));
                        Mov(Gpr::Rcx, Gpr::R10);
                        if (!Emit_Import_Call(inst.op)) return false;
                        Mov(Native(ops[0].reg), Gpr::Rax);
                        return true;
                    }

                    case opcodes::module_has:
                    case opcodes::module_getproc:
                    {
                        Mov(Gpr::R10, Native(ops[1].reg));
                        Mov(Gpr::R11, Native(ops[2].reg));
                        Mov(Gpr::Rcx, Gpr::R10);
                        Mov(Gpr::Rdx, Gpr::R11);
                        if (!Emit_Import_Call(inst.op)) return false;
                        if (inst.op == opcodes::module_getproc)
                        {
                            Mov(Native(ops[0].reg), Gpr::Rax);
                            return true;
                        }
                        uint32_t size = bytegen::Bytes_Of(ops[0].reg);
                        Gpr result = Native(ops[0].reg);
                        if (result != Gpr::Rax)
                            __As.Mov_Imm(result, size, 0);
                        __As.Op_Reg(encoding::kTest, 8, Gpr::Rax, Gpr::Rax, false);
                        __As.Setcc(Condition::NotEqual, result);
                        return true;
                    }

                    case opcodes::jmp:
                        __As.Jump(Thread(__Target[index]), index, __Near[index] != 0);
                        return true;

                    case opcodes::jz:
                        __As.Jump_If(Condition::Equal, Thread(__Target[index]), index, __Near[index] != 0);
                        return true;

                    case opcodes::jnz:
                        __As.Jump_If(Condition::NotEqual, Thread(__Target[index]), index, __Near[index] != 0);
                        return true;

                    case opcodes::test:
                    {
                        uint32_t size = bytegen::Bytes_Of(ops[0].reg);
                        __As.Op_Reg(encoding::kTest, size, Native(ops[0].reg), Native(ops[0].reg), size == 1);
                        return true;
                    }

                    case opcodes::addx:
                        Emit_Alu(ops[0].reg, ops[1].reg, encoding::kAdd);
                        return true;

                    case opcodes::orx:
                        Emit_Alu(ops[0].reg, ops[1].reg, encoding::kOr);
                        return true;

                    case opcodes::andx:
                        Emit_Alu(ops[0].reg, ops[1].reg, encoding::kAnd);
                        return true;

                    case opcodes::subx:
                        Emit_Alu(ops[0].reg, ops[1].reg, encoding::kSub);
                        return true;

                    case opcodes::xorx:
                        Emit_Alu(ops[0].reg, ops[1].reg, encoding::kXor);
                        return true;

                    case opcodes::multx:
                        Emit_Multiply(ops[0].reg, ops[1].reg);
                        return true;

                    case opcodes::divx:
                        Emit_Divide(ops[0].reg, ops[1].reg, false);
                        return true;

                    case opcodes::modx:
                        Emit_Divide(ops[0].reg, ops[1].reg, true);
                        return true;

                    case opcodes::shlx:
                        Emit_Shift(ops[0].reg, ops[1].reg, extension::kShiftLeft);
                        return true;

                    case opcodes::shrx:
                        Emit_Shift(ops[0].reg, ops[1].reg, extension::kShiftRight);
                        return true;

                    case opcodes::sarx:
                        Emit_Shift(ops[0].reg, ops[1].reg, extension::kShiftArithmeticRight);
                        return true;

                    case opcodes::neg:
                    {
                        uint32_t size = bytegen::Bytes_Of(ops[0].reg);
                        __As.Op_Ext(encoding::kGroupUnary, size, extension::kNeg, Native(ops[0].reg), size == 1);
                        return true;
                    }

                    case opcodes::not_:
                    {
                        uint32_t size = bytegen::Bytes_Of(ops[0].reg);
                        __As.Op_Ext(encoding::kGroupUnary, size, extension::kNot, Native(ops[0].reg), size == 1);
                        return true;
                    }

                    case opcodes::inc:
                    {
                        uint32_t size = bytegen::Bytes_Of(ops[0].reg);
                        __As.Op_Ext(encoding::kGroupIncDec, size, extension::kIncrement, Native(ops[0].reg), size == 1);
                        return true;
                    }

                    case opcodes::trunc:
                    case opcodes::zext:
                    case opcodes::sext:
                        Convert(Native(ops[0].reg), bytegen::Bytes_Of(ops[0].reg), Native(ops[1].reg),
                                bytegen::Bytes_Of(ops[1].reg), inst.op == opcodes::sext);
                        return true;

                    case opcodes::exit:
                        return Emit_Exit(ops[0].reg);

                    default:
                        break;
                }

                if (Is_System(inst.op))
                {
                    return Emit_Syscall(inst.op);
                }
                __Environment.diagnostics.Error("operação não suportada pelo backend Windows x86-64: " +
                                                Name_Of(inst.op));
                return false;
            }

            bool Lowering::Emit_Enter(uint32_t index, int64_t frame_size)
            {
                // Frames are rounded to 16 bytes. "and rsp, -16" aligns the stack whatever the caller did,
                // so the depth tracked for import calls always starts from an aligned base.
                uint32_t frame = (static_cast<uint32_t>(frame_size) + 15u) & ~15u;
                __As.Push(Gpr::Rbp);
                __As.Op_Reg(encoding::kMovRegReg, 8, Gpr::Rsp, Gpr::Rbp, false);
                if (frame != 0)
                {
                    __As.Arith_Imm(extension::kSub, Gpr::Rsp, static_cast<int32_t>(frame));
                }
                __As.Arith_Imm(extension::kAnd, Gpr::Rsp, -16);

                __Frame = frame;
                __Depth = 0;
                __Arguments = __Arity[index];
                return true;
            }

            // Arguments are pushed in order, so argument i sits above the others at [rbp + 16 + 8 * (n - 1 - i)].
            bool Lowering::Emit_Argument(bytegen::Reg reg, int64_t position)
            {
                if (position < 0 || static_cast<uint32_t>(position) >= __Arguments)
                {
                    __Environment.diagnostics.Error("índice de argumento fora da assinatura da função");
                    return false;
                }
                int32_t displacement = 16 + 8 * (static_cast<int32_t>(__Arguments) - 1 - static_cast<int32_t>(position));
                uint32_t size = bytegen::Bytes_Of(reg);
                __As.Op_Rbp(encoding::kMovLoad, size, Native(reg), size == 1, displacement);
                return true;
            }

            bool Lowering::Emit_Global_Load(bytegen::Reg reg, const DecodedOperand& source)
            {
                Reference target;
                if (!Reference_Of(source, target))
                {
                    return false;
                }
                uint32_t size = bytegen::Bytes_Of(reg);
                __As.Op_Rip(encoding::kMovLoad, size, Native(reg), size == 1, target);
                return true;
            }

            bool Lowering::Emit_Global_Store(const DecodedOperand& target_operand, bytegen::Reg source)
            {
                Reference target;
                if (!Reference_Of(target_operand, target))
                {
                    return false;
                }
                uint32_t size = bytegen::Bytes_Of(source);
                __As.Op_Rip(encoding::kMovStore, size, Native(source), size == 1, target);
                return true;
            }

            bool Lowering::Emit_Address_Load(bytegen::Reg reg, const DecodedOperand& source)
            {
                if (!source.is_reference)
                {
                    Load_Immediate(reg, source.value);
                    return true;
                }
                Reference target;
                if (!Reference_Of(source, target))
                {
                    return false;
                }
                __As.Op_Rip(encoding::kLea, 8, Native(reg), false, target);
                return true;
            }

            bool Lowering::Emit_Exit(bytegen::Reg reg)
            {
                Gpr first = __Environment.convention.arguments[0];
                Convert(first, 8, Native(reg), bytegen::Bytes_Of(reg), bytegen::Is_Signed(reg));
                return Emit_Import_Call(opcodes::exit);
            }

            bool Lowering::Emit_Syscall(opcodes op)
            {
                SystemCall call;
                if (!__Environment.resolve(op, call))
                {
                    __Environment.diagnostics.Error("chamada de sistema sem correspondência no alvo: " + Name_Of(op));
                    return false;
                }

                const CallingConvention& convention = __Environment.convention;
                if (call.arity > convention.arguments.size())
                {
                    __Environment.diagnostics.Error("chamada de sistema com mais argumentos que o alvo aceita: " +
                                                    Name_Of(op));
                    return false;
                }

                // The bytecode passes arguments in main, second, next and offset. Moving them in
                // descending order keeps each source alive until it has been read.
                for (uint32_t i = call.arity; i-- > 0;)
                {
                    Mov(convention.arguments[i], Native(bytegen::Argument_Register(i)));
                }

                // system.output(handle, ...): handle 0 is stdout and 1 is stderr; the CRT descriptors
                // are 1 and 2, so the handle is shifted by one before the call.
                if (op == opcodes::sys_output)
                {
                    __As.Arith_Imm(extension::kAdd, convention.arguments[0], 1);
                }

                uint32_t slot = __Environment.imports.Add(call);
                Call_Import(slot);
                return true;
            }

            bool Lowering::Emit_Import_Call(opcodes op)
            {
                SystemCall call;
                if (!__Environment.resolve(op, call))
                {
                    __Environment.diagnostics.Error("chamada de sistema sem correspondência no alvo: " + Name_Of(op));
                    return false;
                }
                Call_Import(__Environment.imports.Add(call));
                return true;
            }

            bool Lowering::Emit_Object_New(uint32_t index, const std::vector<DecodedOperand>& operands)
            {
                // Heap block: [refcount (8)][reserved (8)][instance data]. The reference points at the
                // data, 16 bytes after the block start, the same layout managed values use. calloc
                // zeroes the whole block, so fields start at zero without a separate memset.
                const uint32_t size = static_cast<uint32_t>(operands[1].value);
                __As.Push(Gpr::R12);
                __Depth += 8;

                __As.Mov_Imm(Gpr::Rcx, 8, 1);
                __As.Mov_Imm(Gpr::Rdx, 8, 16 + size);
                SystemCall allocate{"msvcrt.dll", "calloc", 2};
                Call_Import(__Environment.imports.Add(allocate));
                Emit_Abort_If_Zero(Gpr::Rax, index);
                Mov(Gpr::R12, Gpr::Rax);
                __As.Mov_Imm(Gpr::R10, 8, 1);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R12, 16);
                Mov(Native(operands[0].reg), Gpr::R12);
                __As.Pop(Gpr::R12);
                __Depth -= 8;
                return true;
            }

            bool Lowering::Emit_Array_New(uint32_t index, const std::vector<DecodedOperand>& operands)
            {
                const uint32_t element_size = static_cast<uint32_t>(operands[1].value);
                if(element_size == 0 || element_size > 8)
                {
                    __Environment.diagnostics.Error("newarr recebeu tamanho de elemento invÃ¡lido");
                    return false;
                }

                // Heap array: [refcount (8)][element count (8)][zero-filled elements].
                // The bytecode reference points at the first element, matching strings and managed_release.
                __As.Push(Gpr::R12);
                __Depth += 8;
                __As.Push(Gpr::R14);
                __Depth += 8;
                __As.Push(Gpr::R15);
                __Depth += 8;
                Mov(Gpr::R14, Native(operands[2].reg));
                Mov(Gpr::R15, Native(operands[3].reg));
                Mov(Gpr::R10, Gpr::R14);
                __As.Mov_Imm(Gpr::R11, 8, element_size);
                __As.Op_Reg(encoding::kImul, 8, Gpr::R10, Gpr::R11, false);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 17);

                __As.Mov_Imm(Gpr::Rcx, 8, 1);
                Mov(Gpr::Rdx, Gpr::R10);
                SystemCall allocate{"msvcrt.dll", "calloc", 2};
                Call_Import(__Environment.imports.Add(allocate));
                Emit_Abort_If_Zero(Gpr::Rax, index);
                Mov(Gpr::R12, Gpr::Rax);
                __As.Mov_Imm(Gpr::R10, 8, 1);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R10, Gpr::R12);
                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R14, Gpr::R10);

                const uint32_t copy_bytes = static_cast<uint32_t>(operands[4].value);
                if(copy_bytes != 0)
                {
                    __As.Mov_Imm(Gpr::R10, 8, copy_bytes - 1);
                    __As.Op_Reg(encoding::kCmp, 8, Gpr::R14, Gpr::R10, false);
                    uint32_t enough = __Next_Local_Label++;
                    __As.Jump_If(Condition::AboveEqual, enough, index, __Near[index] != 0);
                    __As.Mov_Imm(Gpr::Rcx, 4, 1);
                    SystemCall exit_process{"kernel32.dll", "ExitProcess", 1};
                    Call_Import(__Environment.imports.Add(exit_process));
                    __As.Ret();
                    __As.Bind(enough);

                    Mov(Gpr::Rcx, Gpr::R12);
                    __As.Arith_Imm(extension::kAdd, Gpr::Rcx, 16);
                    Mov(Gpr::Rdx, Gpr::R15);
                    __As.Mov_Imm(Gpr::R8, 8, copy_bytes);
                    SystemCall copy{"msvcrt.dll", "memcpy", 3};
                    Call_Import(__Environment.imports.Add(copy));
                }

                __As.Arith_Imm(extension::kAdd, Gpr::R12, 16);
                Mov(Native(operands[0].reg), Gpr::R12);
                __As.Pop(Gpr::R15);
                __Depth -= 8;
                __As.Pop(Gpr::R14);
                __Depth -= 8;
                __As.Pop(Gpr::R12);
                __Depth -= 8;
                return true;
            }

            bool Lowering::Emit_Task_Create(uint32_t index, const std::vector<DecodedOperand>& operands)
            {
                uint32_t count = static_cast<uint32_t>(operands[2].value);
                uint32_t allocation_size = 40 + count * 8;
                __As.Push(Gpr::R12);
                __Depth += 8;

                __As.Mov_Imm(Gpr::Rcx, 8, allocation_size);
                SystemCall allocate{"msvcrt.dll", "malloc", 1};
                Call_Import(__Environment.imports.Add(allocate));
                Emit_Abort_If_Zero(Gpr::Rax, index);
                Mov(Gpr::R12, Gpr::Rax);
                __As.Mov_Imm(Gpr::R10, 8, 2);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R12, 8);

                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Mov_Imm(Gpr::R11, 4, count);
                __As.Op_Base(encoding::kMovStore, 4, Gpr::R11, Gpr::R10);
                for (uint32_t i = 0; i < count; ++i)
                {
                    Mov(Gpr::R10, Gpr::Rsp);
                    __As.Arith_Imm(extension::kAdd, Gpr::R10,
                                   static_cast<int32_t>(8 + 8 * (count - 1 - i)));
                    __As.Op_Base(encoding::kMovLoad, 8, Gpr::R11, Gpr::R10);
                    Mov(Gpr::R10, Gpr::R12);
                    __As.Arith_Imm(extension::kAdd, Gpr::R10, static_cast<int32_t>(16 + 8 * i));
                    __As.Op_Base(encoding::kMovStore, 8, Gpr::R11, Gpr::R10);
                }
                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, static_cast<int32_t>(16 + 8 * count));
                __As.Mov_Imm(Gpr::R11, 8, 0);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R11, Gpr::R10);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R11, Gpr::R10);

                __As.Mov_Imm(Gpr::Rcx, 8, 0);
                __As.Mov_Imm(Gpr::Rdx, 8, 0);
                Mov(Gpr::R9, Gpr::R12);

                Reference function;
                function.kind = ReferenceKind::CodeLabel;
                function.index = __Target[index];
                __As.Op_Rip(encoding::kLea, 8, Gpr::R8, false, function);

                uint32_t reserve = Reserve_Import_Stack(16);
                Mov(Gpr::R10, Gpr::Rsp);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 32);
                __As.Mov_Imm(Gpr::R11, 4, 4);
                __As.Op_Base(encoding::kMovStore, 4, Gpr::R11, Gpr::R10);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Mov_Imm(Gpr::R11, 8, 0);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R11, Gpr::R10);

                SystemCall create_thread{"msvcrt.dll", "_beginthreadex", 6};
                Call_Import_Reserved(__Environment.imports.Add(create_thread), reserve);
                Emit_Abort_If_Zero(Gpr::Rax, index);
                Mov(Gpr::R10, Gpr::R12);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::Rax, Gpr::R10);
                Mov(Native(operands[0].reg), Gpr::R12);
                __As.Pop(Gpr::R12);
                __Depth -= 8;
                return true;
            }

            bool Lowering::Emit_Generator_Create(uint32_t index, const std::vector<DecodedOperand>& operands)
            {
                const uint32_t count = static_cast<uint32_t>(operands[2].value);
                const uint32_t payload_size = 40 + count * 8;
                __As.Push(Gpr::R12);
                __Depth += 8;

                __As.Mov_Imm(Gpr::Rcx, 8, 8 + payload_size);
                SystemCall allocate{"msvcrt.dll", "malloc", 1};
                Call_Import(__Environment.imports.Add(allocate));
                Emit_Abort_If_Zero(Gpr::Rax, index);
                Mov(Gpr::R12, Gpr::Rax);
                __As.Mov_Imm(Gpr::R10, 8, 1);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R12, 8);

                __As.Mov_Imm(Gpr::R10, 8, 0);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R10, Gpr::R12);
                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Mov_Imm(Gpr::R11, 4, 0);
                __As.Op_Base(encoding::kMovStore, 4, Gpr::R11, Gpr::R10);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 4);
                __As.Mov_Imm(Gpr::R11, 4, count);
                __As.Op_Base(encoding::kMovStore, 4, Gpr::R11, Gpr::R10);

                __As.Mov_Imm(Gpr::Rcx, 8, 0);
                __As.Mov_Imm(Gpr::Rdx, 8, 0);
                __As.Mov_Imm(Gpr::R8, 8, 0);
                __As.Mov_Imm(Gpr::R9, 8, 0);
                SystemCall create_event{"kernel32.dll", "CreateEventA", 4};
                Call_Import(__Environment.imports.Add(create_event));
                Emit_Abort_If_Zero(Gpr::Rax, index);
                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 16);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::Rax, Gpr::R10);

                __As.Mov_Imm(Gpr::Rcx, 8, 0);
                __As.Mov_Imm(Gpr::Rdx, 8, 0);
                __As.Mov_Imm(Gpr::R8, 8, 0);
                __As.Mov_Imm(Gpr::R9, 8, 0);
                Call_Import(__Environment.imports.Add(create_event));
                Emit_Abort_If_Zero(Gpr::Rax, index);
                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 24);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::Rax, Gpr::R10);

                for (uint32_t i = 0; i < count; ++i)
                {
                    Mov(Gpr::R10, Gpr::Rsp);
                    __As.Arith_Imm(extension::kAdd, Gpr::R10,
                                   static_cast<int32_t>(8 + 8 * (count - 1 - i)));
                    __As.Op_Base(encoding::kMovLoad, 8, Gpr::R11, Gpr::R10);
                    Mov(Gpr::R10, Gpr::R12);
                    __As.Arith_Imm(extension::kAdd, Gpr::R10, static_cast<int32_t>(40 + 8 * i));
                    __As.Op_Base(encoding::kMovStore, 8, Gpr::R11, Gpr::R10);
                }

                __As.Mov_Imm(Gpr::Rcx, 8, 0);
                __As.Mov_Imm(Gpr::Rdx, 8, 0);
                Mov(Gpr::R9, Gpr::R12);
                Reference function;
                function.kind = ReferenceKind::CodeLabel;
                function.index = __Target[index];
                __As.Op_Rip(encoding::kLea, 8, Gpr::R8, false, function);

                uint32_t reserve = Reserve_Import_Stack(16);
                Mov(Gpr::R10, Gpr::Rsp);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 32);
                __As.Mov_Imm(Gpr::R11, 4, 4);
                __As.Op_Base(encoding::kMovStore, 4, Gpr::R11, Gpr::R10);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Mov_Imm(Gpr::R11, 8, 0);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R11, Gpr::R10);

                SystemCall create_thread{"msvcrt.dll", "_beginthreadex", 6};
                Call_Import_Reserved(__Environment.imports.Add(create_thread), reserve);
                Emit_Abort_If_Zero(Gpr::Rax, index);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::Rax, Gpr::R12);
                Mov(Native(operands[0].reg), Gpr::R12);
                __As.Pop(Gpr::R12);
                __Depth -= 8;
                return true;
            }

            bool Lowering::Emit_Generator_Next(uint32_t index, const std::vector<DecodedOperand>& operands)
            {
                const uint32_t start = __Next_Local_Label++;
                const uint32_t resume = __Next_Local_Label++;
                const uint32_t wait = __Next_Local_Label++;
                const uint32_t available = __Next_Local_Label++;
                const uint32_t done = __Next_Local_Label++;
                const uint32_t end = __Next_Local_Label++;
                Gpr result = Native(operands[0].reg);
                Gpr handle = Native(operands[1].reg);

                __As.Push(Gpr::R12);
                __Depth += 8;
                Mov(Gpr::R12, handle);
                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Op_Base(encoding::kMovLoad, 4, Gpr::R11, Gpr::R10);
                __As.Mov_Imm(Gpr::R10, 4, 0);
                __As.Op_Reg(encoding::kCmp, 4, Gpr::R10, Gpr::R11, false);
                __As.Jump_If(Condition::Equal, start, index, __Near[index] != 0);
                __As.Mov_Imm(Gpr::R10, 4, 1);
                __As.Op_Reg(encoding::kCmp, 4, Gpr::R10, Gpr::R11, false);
                __As.Jump_If(Condition::Equal, resume, index, __Near[index] != 0);
                __As.Jump(done, index, __Near[index] != 0);

                __As.Bind(start);
                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Mov_Imm(Gpr::R11, 4, 1);
                __As.Op_Base(encoding::kMovStore, 4, Gpr::R11, Gpr::R10);
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R12);
                SystemCall resume_thread{"kernel32.dll", "ResumeThread", 1};
                Call_Import(__Environment.imports.Add(resume_thread));
                Emit_Abort_If_Equal(Gpr::Rax, -1, index);
                __As.Jump(wait, index, __Near[index] != 0);

                __As.Bind(resume);
                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 24);
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R10);
                SystemCall set_event{"kernel32.dll", "SetEvent", 1};
                Call_Import(__Environment.imports.Add(set_event));
                Emit_Abort_If_Zero(Gpr::Rax, index);

                __As.Bind(wait);
                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 16);
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R10);
                __As.Mov_Imm(Gpr::Rdx, 4, -1);
                SystemCall wait_for_single_object{"kernel32.dll", "WaitForSingleObject", 2};
                Call_Import(__Environment.imports.Add(wait_for_single_object));
                Emit_Abort_If_Equal(Gpr::Rax, -1, index);

                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Op_Base(encoding::kMovLoad, 4, Gpr::R11, Gpr::R10);
                __As.Mov_Imm(Gpr::R10, 4, 2);
                __As.Op_Reg(encoding::kCmp, 4, Gpr::R10, Gpr::R11, false);
                __As.Jump_If(Condition::NotEqual, available, index, __Near[index] != 0);
                __As.Bind(done);
                __As.Mov_Imm(result, bytegen::Bytes_Of(operands[0].reg), 0);
                __As.Jump(end, index, __Near[index] != 0);
                __As.Bind(available);
                __As.Mov_Imm(result, bytegen::Bytes_Of(operands[0].reg), 1);
                __As.Bind(end);
                Mov(handle, Gpr::R12);
                __As.Pop(Gpr::R12);
                __Depth -= 8;
                return true;
            }

            bool Lowering::Emit_Generator_Free(uint32_t index, const std::vector<DecodedOperand>& operands)
            {
                const uint32_t not_started = __Next_Local_Label++;
                const uint32_t paused = __Next_Local_Label++;
                const uint32_t wait = __Next_Local_Label++;
                Gpr handle = Native(operands[0].reg);

                __As.Push(Gpr::R12);
                __Depth += 8;
                Mov(Gpr::R12, handle);
                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Op_Base(encoding::kMovLoad, 4, Gpr::R11, Gpr::R10);
                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Mov_Imm(Gpr::Rax, 4, 3);
                __As.Op_Base(encoding::kMovStore, 4, Gpr::Rax, Gpr::R10);
                __As.Mov_Imm(Gpr::R10, 4, 0);
                __As.Op_Reg(encoding::kCmp, 4, Gpr::R10, Gpr::R11, false);
                __As.Jump_If(Condition::Equal, not_started, index, __Near[index] != 0);
                __As.Mov_Imm(Gpr::R10, 4, 1);
                __As.Op_Reg(encoding::kCmp, 4, Gpr::R10, Gpr::R11, false);
                __As.Jump_If(Condition::Equal, paused, index, __Near[index] != 0);
                __As.Jump(wait, index, __Near[index] != 0);

                __As.Bind(not_started);
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R12);
                SystemCall resume_thread{"kernel32.dll", "ResumeThread", 1};
                Call_Import(__Environment.imports.Add(resume_thread));
                Emit_Abort_If_Equal(Gpr::Rax, -1, index);
                __As.Jump(wait, index, __Near[index] != 0);

                __As.Bind(paused);
                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 24);
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R10);
                SystemCall set_event{"kernel32.dll", "SetEvent", 1};
                Call_Import(__Environment.imports.Add(set_event));
                Emit_Abort_If_Zero(Gpr::Rax, index);

                __As.Bind(wait);
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R12);
                __As.Mov_Imm(Gpr::Rdx, 4, -1);
                SystemCall wait_for_single_object{"kernel32.dll", "WaitForSingleObject", 2};
                Call_Import(__Environment.imports.Add(wait_for_single_object));
                Emit_Abort_If_Equal(Gpr::Rax, -1, index);

                SystemCall close_handle{"kernel32.dll", "CloseHandle", 1};
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R12);
                Call_Import(__Environment.imports.Add(close_handle));
                Emit_Abort_If_Zero(Gpr::Rax, index);
                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 16);
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R10);
                Call_Import(__Environment.imports.Add(close_handle));
                Emit_Abort_If_Zero(Gpr::Rax, index);
                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 24);
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R10);
                Call_Import(__Environment.imports.Add(close_handle));
                Emit_Abort_If_Zero(Gpr::Rax, index);

                Mov(Gpr::Rcx, Gpr::R12);
                __As.Arith_Imm(extension::kSub, Gpr::Rcx, 8);
                SystemCall free{"msvcrt.dll", "free", 1};
                Call_Import(__Environment.imports.Add(free));
                __As.Pop(Gpr::R12);
                __Depth -= 8;
                return true;
            }

            bool Lowering::Emit_Generator_Cancelled(uint32_t index,
                                                    const std::vector<DecodedOperand>& operands)
            {
                const uint32_t cancelled = __Next_Local_Label++;
                const uint32_t end = __Next_Local_Label++;
                __As.Op_Rbp(encoding::kMovLoad, 8, Gpr::R10, false, Local(operands[1].value));
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Op_Base(encoding::kMovLoad, 4, Gpr::R11, Gpr::R10);
                __As.Mov_Imm(Gpr::R10, 4, 3);
                __As.Op_Reg(encoding::kCmp, 4, Gpr::R10, Gpr::R11, false);
                __As.Jump_If(Condition::Equal, cancelled, index, __Near[index] != 0);
                __As.Mov_Imm(Native(operands[0].reg), bytegen::Bytes_Of(operands[0].reg), 0);
                __As.Jump(end, index, __Near[index] != 0);
                __As.Bind(cancelled);
                __As.Mov_Imm(Native(operands[0].reg), bytegen::Bytes_Of(operands[0].reg), 1);
                __As.Bind(end);
                return true;
            }

            bool Lowering::Emit_Generator_Yield(uint32_t index,
                                                const std::vector<DecodedOperand>& operands)
            {
                __As.Push(Gpr::R12);
                __Depth += 8;
                __As.Op_Rbp(encoding::kMovLoad, 8, Gpr::R12, false, Local(operands[2].value));
                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 32);
                __As.Op_Base(encoding::kMovStore, bytegen::Bytes_Of(operands[1].reg),
                             Native(operands[1].reg), Gpr::R10);

                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 16);
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R10);
                SystemCall set_event{"kernel32.dll", "SetEvent", 1};
                Call_Import(__Environment.imports.Add(set_event));
                Emit_Abort_If_Zero(Gpr::Rax, index);

                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 24);
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R10);
                __As.Mov_Imm(Gpr::Rdx, 4, -1);
                SystemCall wait_for_single_object{"kernel32.dll", "WaitForSingleObject", 2};
                Call_Import(__Environment.imports.Add(wait_for_single_object));
                Emit_Abort_If_Equal(Gpr::Rax, -1, index);

                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Op_Base(encoding::kMovLoad, 4, Gpr::R11, Gpr::R10);
                __As.Mov_Imm(Gpr::R10, 4, 3);
                __As.Op_Reg(encoding::kCmp, 4, Gpr::R10, Gpr::R11, false);
                const uint32_t cancelled = __Next_Local_Label++;
                const uint32_t end = __Next_Local_Label++;
                __As.Jump_If(Condition::Equal, cancelled, index, __Near[index] != 0);
                __As.Mov_Imm(Native(operands[0].reg), bytegen::Bytes_Of(operands[0].reg), 0);
                __As.Jump(end, index, __Near[index] != 0);
                __As.Bind(cancelled);
                __As.Mov_Imm(Native(operands[0].reg), bytegen::Bytes_Of(operands[0].reg), 1);
                __As.Bind(end);
                __As.Pop(Gpr::R12);
                __Depth -= 8;
                return true;
            }

            bool Lowering::Emit_Generator_Done(uint32_t index,
                                               const std::vector<DecodedOperand>& operands)
            {
                __As.Op_Rbp(encoding::kMovLoad, 8, Gpr::R10, false, Local(operands[0].value));
                Mov(Gpr::R11, Gpr::R10);
                __As.Arith_Imm(extension::kAdd, Gpr::R11, 8);
                __As.Mov_Imm(Gpr::Rax, 4, 2);
                __As.Op_Base(encoding::kMovStore, 4, Gpr::Rax, Gpr::R11);
                Mov(Gpr::R11, Gpr::R10);
                __As.Arith_Imm(extension::kAdd, Gpr::R11, 16);
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R11);
                SystemCall set_event{"kernel32.dll", "SetEvent", 1};
                Call_Import(__Environment.imports.Add(set_event));
                Emit_Abort_If_Zero(Gpr::Rax, index);
                return true;
            }

            bool Lowering::Emit_Task_Input_Create(uint32_t index, const std::vector<DecodedOperand>& operands)
            {
                __As.Push(Gpr::R12);
                __Depth += 8;

                __As.Mov_Imm(Gpr::Rcx, 8, 40);
                SystemCall allocate{"msvcrt.dll", "malloc", 1};
                Call_Import(__Environment.imports.Add(allocate));
                Emit_Abort_If_Zero(Gpr::Rax, index);
                Mov(Gpr::R12, Gpr::Rax);
                __As.Mov_Imm(Gpr::R10, 8, 2);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R12, 8);

                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Mov_Imm(Gpr::R11, 4, 0);
                __As.Op_Base(encoding::kMovStore, 4, Gpr::R11, Gpr::R10);

                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 16);
                __As.Mov_Imm(Gpr::R11, 8, 0);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R11, Gpr::R10);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R11, Gpr::R10);

                __As.Mov_Imm(Gpr::Rcx, 8, 0);
                __As.Mov_Imm(Gpr::Rdx, 8, 0);
                Mov(Gpr::R9, Gpr::R12);

                Reference worker;
                worker.kind = ReferenceKind::CodeLabel;
                worker.index = Count() + 1;
                __As.Op_Rip(encoding::kLea, 8, Gpr::R8, false, worker);

                uint32_t reserve = Reserve_Import_Stack(16);
                Mov(Gpr::R10, Gpr::Rsp);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 32);
                __As.Mov_Imm(Gpr::R11, 4, 4);
                __As.Op_Base(encoding::kMovStore, 4, Gpr::R11, Gpr::R10);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Mov_Imm(Gpr::R11, 8, 0);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R11, Gpr::R10);

                SystemCall create_thread{"msvcrt.dll", "_beginthreadex", 6};
                Call_Import_Reserved(__Environment.imports.Add(create_thread), reserve);
                Emit_Abort_If_Zero(Gpr::Rax, index);
                Mov(Gpr::R10, Gpr::R12);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::Rax, Gpr::R10);
                Mov(Native(operands[0].reg), Gpr::R12);
                __As.Pop(Gpr::R12);
                __Depth -= 8;
                return true;
            }

            bool Lowering::Emit_Task_Start(uint32_t index, const std::vector<DecodedOperand>& operands)
            {
                Gpr task = Native(operands[0].reg);
                __As.Push(task);
                __Depth += 8;
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::R10, Gpr::Rsp);
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R10);

                SystemCall resume_thread{"kernel32.dll", "ResumeThread", 1};
                Call_Import(__Environment.imports.Add(resume_thread));
                Emit_Abort_If_Equal(Gpr::Rax, -1, index);

                __As.Pop(task);
                __Depth -= 8;
                return true;
            }

            bool Lowering::Emit_Task_Await(uint32_t index, const std::vector<DecodedOperand>& operands)
            {
                Gpr task = Native(operands[0].reg);
                Gpr result = Native(operands[1].reg);
                __As.Push(Gpr::R12);
                __Depth += 8;
                Mov(Gpr::R12, task);

                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R12);
                __As.Mov_Imm(Gpr::Rdx, 4, -1);
                SystemCall wait_for_single_object{"kernel32.dll", "WaitForSingleObject", 2};
                Call_Import(__Environment.imports.Add(wait_for_single_object));
                Emit_Abort_If_Equal(Gpr::Rax, -1, index);

                __As.Mov_Imm(Gpr::R10, 8, 0);
                __As.Push(Gpr::R10);
                __Depth += 8;
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R12);
                Mov(Gpr::Rdx, Gpr::Rsp);
                SystemCall get_exit_code{"kernel32.dll", "GetExitCodeThread", 2};
                Call_Import(__Environment.imports.Add(get_exit_code));
                Emit_Abort_If_Zero(Gpr::Rax, index);

                uint32_t size = bytegen::Bytes_Of(operands[1].reg);
                if (size != 0)
                {
                    __As.Op_Base(encoding::kMovLoad, size, result, Gpr::Rsp);
                }
                __As.Arith_Imm(extension::kAdd, Gpr::Rsp, 8);
                __Depth -= 8;
                Mov(task, Gpr::R12);
                __As.Pop(Gpr::R12);
                __Depth -= 8;
                return true;
            }

            bool Lowering::Emit_Task_Await_Pointer(uint32_t index,
                                                   const std::vector<DecodedOperand>& operands)
            {
                Gpr task = Native(operands[0].reg);
                Gpr result = Native(operands[1].reg);
                __As.Push(Gpr::R12);
                __Depth += 8;
                Mov(Gpr::R12, task);

                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R12);
                __As.Mov_Imm(Gpr::Rdx, 4, -1);
                SystemCall wait_for_single_object{"kernel32.dll", "WaitForSingleObject", 2};
                Call_Import(__Environment.imports.Add(wait_for_single_object));
                Emit_Abort_If_Equal(Gpr::Rax, -1, index);

                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Op_Base(encoding::kMovLoad, 4, Gpr::R11, Gpr::R10);
                __As.Op_Reg(encoding::kAdd, 8, Gpr::R11, Gpr::R11, false);
                __As.Op_Reg(encoding::kAdd, 8, Gpr::R11, Gpr::R11, false);
                __As.Op_Reg(encoding::kAdd, 8, Gpr::R11, Gpr::R11, false);
                __As.Arith_Imm(extension::kAdd, Gpr::R11, 16);
                Mov(Gpr::R10, Gpr::R12);
                __As.Op_Reg(encoding::kAdd, 8, Gpr::R11, Gpr::R10, false);
                __As.Op_Base(encoding::kMovLoad, 8, result, Gpr::R10);

                Mov(task, Gpr::R12);
                __As.Pop(Gpr::R12);
                __Depth -= 8;
                return true;
            }

            bool Lowering::Emit_Task_Retain(uint32_t index, const std::vector<DecodedOperand>& operands)
            {
                const uint32_t done = __Next_Local_Label++;
                __As.Push(Gpr::R12);
                __Depth += 8;
                Mov(Gpr::R12, Native(operands[0].reg));

                __As.Push(Gpr::Rax);
                __As.Push(Gpr::Rcx);
                __As.Push(Gpr::Rdx);
                __As.Push(Gpr::R8);
                __As.Push(Gpr::R9);
                __As.Push(Gpr::R10);
                __As.Push(Gpr::R11);
                __Depth += 56;

                __As.Op_Reg(encoding::kTest, 8, Gpr::R12, Gpr::R12, false);
                __As.Jump_If(Condition::Equal, done, index, __Near[index] != 0);

                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kSub, Gpr::R10, 8);
                __As.Mov_Imm(Gpr::R11, 8, 1);
                __As.Lock_Op_Base(encoding::kXadd, 8, Gpr::R11, Gpr::R10);

                __As.Bind(done);
                __As.Pop(Gpr::R11);
                __As.Pop(Gpr::R10);
                __As.Pop(Gpr::R9);
                __As.Pop(Gpr::R8);
                __As.Pop(Gpr::Rdx);
                __As.Pop(Gpr::Rcx);
                __As.Pop(Gpr::Rax);
                __Depth -= 56;
                __As.Pop(Gpr::R12);
                __Depth -= 8;
                return true;
            }

            bool Lowering::Emit_Task_Release(uint32_t index, const std::vector<DecodedOperand>& operands)
            {
                Emit_Task_Reference_Drop(index, Native(operands[0].reg));
                return true;
            }

            bool Lowering::Emit_Task_Worker_Release(uint32_t index,
                                                    const std::vector<DecodedOperand>& operands)
            {
                __As.Op_Rbp(encoding::kMovLoad, 8, Gpr::R10, false, Local(operands[0].value));
                Emit_Task_Reference_Drop(index, Gpr::R10);
                return true;
            }

            bool Lowering::Emit_Managed_Retain(uint32_t index, Gpr value)
            {
                const uint32_t done = __Next_Local_Label++;
                __As.Push(Gpr::R12);
                __Depth += 8;
                Mov(Gpr::R12, value);

                __As.Push(Gpr::Rax);
                __As.Push(Gpr::Rcx);
                __As.Push(Gpr::Rdx);
                __As.Push(Gpr::R8);
                __As.Push(Gpr::R9);
                __As.Push(Gpr::R10);
                __As.Push(Gpr::R11);
                __Depth += 56;

                __As.Op_Reg(encoding::kTest, 8, Gpr::R12, Gpr::R12, false);
                __As.Jump_If(Condition::Equal, done, index, __Near[index] != 0);

                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kSub, Gpr::R10, 16);
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::R11, Gpr::R10);
                __As.Mov_Imm(Gpr::R10, 8, -1);
                __As.Op_Reg(encoding::kCmp, 8, Gpr::R10, Gpr::R11, false);
                __As.Jump_If(Condition::Equal, done, index, __Near[index] != 0);

                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kSub, Gpr::R10, 16);
                __As.Mov_Imm(Gpr::R11, 8, 1);
                __As.Lock_Op_Base(encoding::kXadd, 8, Gpr::R11, Gpr::R10);

                __As.Bind(done);
                __As.Pop(Gpr::R11);
                __As.Pop(Gpr::R10);
                __As.Pop(Gpr::R9);
                __As.Pop(Gpr::R8);
                __As.Pop(Gpr::Rdx);
                __As.Pop(Gpr::Rcx);
                __As.Pop(Gpr::Rax);
                __Depth -= 56;
                __As.Pop(Gpr::R12);
                __Depth -= 8;
                return true;
            }

            bool Lowering::Emit_Managed_Release(uint32_t index, Gpr value)
            {
                const uint32_t done = __Next_Local_Label++;
                __As.Push(Gpr::R12);
                __Depth += 8;
                Mov(Gpr::R12, value);

                __As.Push(Gpr::Rax);
                __As.Push(Gpr::Rcx);
                __As.Push(Gpr::Rdx);
                __As.Push(Gpr::R8);
                __As.Push(Gpr::R9);
                __As.Push(Gpr::R10);
                __As.Push(Gpr::R11);
                __Depth += 56;

                __As.Op_Reg(encoding::kTest, 8, Gpr::R12, Gpr::R12, false);
                __As.Jump_If(Condition::Equal, done, index, __Near[index] != 0);

                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kSub, Gpr::R10, 16);
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::R11, Gpr::R10);
                __As.Mov_Imm(Gpr::R10, 8, -1);
                __As.Op_Reg(encoding::kCmp, 8, Gpr::R10, Gpr::R11, false);
                __As.Jump_If(Condition::Equal, done, index, __Near[index] != 0);

                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kSub, Gpr::R10, 16);
                __As.Mov_Imm(Gpr::R11, 8, -1);
                __As.Lock_Op_Base(encoding::kXadd, 8, Gpr::R11, Gpr::R10);
                __As.Mov_Imm(Gpr::R10, 8, 1);
                __As.Op_Reg(encoding::kCmp, 8, Gpr::R10, Gpr::R11, false);
                __As.Jump_If(Condition::NotEqual, done, index, __Near[index] != 0);

                Mov(Gpr::Rcx, Gpr::R12);
                __As.Arith_Imm(extension::kSub, Gpr::Rcx, 16);
                SystemCall free{"msvcrt.dll", "free", 1};
                Call_Import(__Environment.imports.Add(free));

                __As.Bind(done);
                __As.Pop(Gpr::R11);
                __As.Pop(Gpr::R10);
                __As.Pop(Gpr::R9);
                __As.Pop(Gpr::R8);
                __As.Pop(Gpr::Rdx);
                __As.Pop(Gpr::Rcx);
                __As.Pop(Gpr::Rax);
                __Depth -= 56;
                __As.Pop(Gpr::R12);
                __Depth -= 8;
                return true;
            }

            void Lowering::Emit_Task_Reference_Drop(uint32_t index, Gpr task)
            {
                const uint32_t done = __Next_Local_Label++;
                __As.Push(Gpr::R12);
                __Depth += 8;
                Mov(Gpr::R12, task);

                __As.Push(Gpr::Rax);
                __As.Push(Gpr::Rcx);
                __As.Push(Gpr::Rdx);
                __As.Push(Gpr::R8);
                __As.Push(Gpr::R9);
                __As.Push(Gpr::R10);
                __As.Push(Gpr::R11);
                __Depth += 56;

                __As.Op_Reg(encoding::kTest, 8, Gpr::R12, Gpr::R12, false);
                __As.Jump_If(Condition::Equal, done, index, __Near[index] != 0);

                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kSub, Gpr::R10, 8);
                __As.Mov_Imm(Gpr::R11, 8, -1);
                __As.Lock_Op_Base(encoding::kXadd, 8, Gpr::R11, Gpr::R10);
                __As.Mov_Imm(Gpr::R10, 8, 1);
                __As.Op_Reg(encoding::kCmp, 8, Gpr::R10, Gpr::R11, false);
                __As.Jump_If(Condition::NotEqual, done, index, __Near[index] != 0);

                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R12);
                SystemCall close_thread{"kernel32.dll", "CloseHandle", 1};
                Call_Import(__Environment.imports.Add(close_thread));
                Emit_Abort_If_Zero(Gpr::Rax, index);

                Mov(Gpr::R10, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Op_Base(encoding::kMovLoad, 4, Gpr::R11, Gpr::R10);
                __As.Op_Reg(encoding::kAdd, 8, Gpr::R11, Gpr::R11, false);
                __As.Op_Reg(encoding::kAdd, 8, Gpr::R11, Gpr::R11, false);
                __As.Op_Reg(encoding::kAdd, 8, Gpr::R11, Gpr::R11, false);
                __As.Arith_Imm(extension::kAdd, Gpr::R11, 16);
                __As.Op_Reg(encoding::kAdd, 8, Gpr::R11, Gpr::R12, false);
                Mov(Gpr::R9, Gpr::R12);
                Mov(Gpr::R10, Gpr::R9);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::R10, Gpr::R10);
                __As.Mov_Imm(Gpr::R11, 8, 1);
                __As.Op_Reg(encoding::kCmp, 8, Gpr::R11, Gpr::R10, false);
                __As.Jump_If(Condition::NotEqual, done, index, __Near[index] != 0);
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::R10, Gpr::R9);
                Emit_Managed_Release(index, Gpr::R10);

                Mov(Gpr::Rcx, Gpr::R12);
                __As.Arith_Imm(extension::kSub, Gpr::Rcx, 8);
                SystemCall free{"msvcrt.dll", "free", 1};
                Call_Import(__Environment.imports.Add(free));

                __As.Bind(done);
                __As.Pop(Gpr::R11);
                __As.Pop(Gpr::R10);
                __As.Pop(Gpr::R9);
                __As.Pop(Gpr::R8);
                __As.Pop(Gpr::Rdx);
                __As.Pop(Gpr::Rcx);
                __As.Pop(Gpr::Rax);
                __Depth -= 56;
                __As.Pop(Gpr::R12);
                __Depth -= 8;
            }

            bool Lowering::Emit_Task_Input_Worker()
            {
                const uint32_t input_loop = __Next_Local_Label++;
                const uint32_t input_done = __Next_Local_Label++;
                const uint32_t capacity_ok = __Next_Local_Label++;

                __As.Push(Gpr::Rbp);
                Mov(Gpr::Rbp, Gpr::Rsp);
                __As.Push(Gpr::R12);
                __As.Push(Gpr::R13);
                __As.Push(Gpr::R14);
                __As.Push(Gpr::R15);
                __As.Arith_Imm(extension::kSub, Gpr::Rsp, 32);
                __Depth = 0;

                Mov(Gpr::R12, Gpr::Rcx);
                __As.Mov_Imm(Gpr::Rcx, 8, 272);
                SystemCall allocate{"msvcrt.dll", "malloc", 1};
                Call_Import(__Environment.imports.Add(allocate));
                Emit_Abort_If_Zero(Gpr::Rax, 0);
                Mov(Gpr::R13, Gpr::Rax);
                __As.Mov_Imm(Gpr::R10, 8, 1);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R10, Gpr::R13);
                Mov(Gpr::R10, Gpr::R13);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Mov_Imm(Gpr::R11, 8, 0);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R11, Gpr::R10);
                __As.Mov_Imm(Gpr::R14, 8, 0);
                __As.Mov_Imm(Gpr::R15, 8, 256);

                __As.Bind(input_loop);
                SystemCall read_character{"msvcrt.dll", "getchar", 0};
                Call_Import(__Environment.imports.Add(read_character));

                __As.Mov_Imm(Gpr::R10, 4, -1);
                __As.Op_Reg(encoding::kCmp, 4, Gpr::R10, Gpr::Rax, false);
                __As.Jump_If(Condition::Equal, input_done, Count(), true);
                __As.Mov_Imm(Gpr::R10, 4, '\n');
                __As.Op_Reg(encoding::kCmp, 4, Gpr::R10, Gpr::Rax, false);
                __As.Jump_If(Condition::Equal, input_done, Count(), true);

                __As.Op_Rbp(encoding::kMovStore, 1, Gpr::Rax, true, -33);
                Mov(Gpr::R10, Gpr::R14);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 1);
                __As.Op_Reg(encoding::kCmp, 8, Gpr::R15, Gpr::R10, false);
                __As.Jump_If(Condition::Below, capacity_ok, Count(), true);

                Mov(Gpr::Rcx, Gpr::R13);
                __As.Op_Reg(encoding::kAdd, 8, Gpr::R15, Gpr::R15, false);
                Mov(Gpr::Rdx, Gpr::R15);
                __As.Arith_Imm(extension::kAdd, Gpr::Rdx, 16);
                SystemCall reallocate{"msvcrt.dll", "realloc", 2};
                Call_Import(__Environment.imports.Add(reallocate));
                Emit_Abort_If_Zero(Gpr::Rax, 0);
                Mov(Gpr::R13, Gpr::Rax);

                __As.Bind(capacity_ok);
                Mov(Gpr::R10, Gpr::R13);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 16);
                __As.Op_Reg(encoding::kAdd, 8, Gpr::R14, Gpr::R10, false);
                __As.Op_Rbp(encoding::kMovLoad, 1, Gpr::Rax, false, -33);
                __As.Op_Base(encoding::kMovStore, 1, Gpr::Rax, Gpr::R10);
                __As.Arith_Imm(extension::kAdd, Gpr::R14, 1);
                __As.Jump(input_loop, Count(), true);

                __As.Bind(input_done);
                Mov(Gpr::R10, Gpr::R13);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 16);
                __As.Op_Reg(encoding::kAdd, 8, Gpr::R14, Gpr::R10, false);
                __As.Mov_Imm(Gpr::Rax, 4, 0);
                __As.Op_Base(encoding::kMovStore, 1, Gpr::Rax, Gpr::R10);
                Mov(Gpr::R10, Gpr::R13);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R14, Gpr::R10);
                Mov(Gpr::R10, Gpr::R13);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 16);
                Mov(Gpr::R11, Gpr::R12);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 16);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R10, Gpr::R11);
                __As.Arith_Imm(extension::kAdd, Gpr::R11, 8);
                __As.Mov_Imm(Gpr::R10, 8, 1);
                __As.Op_Base(encoding::kMovStore, 8, Gpr::R10, Gpr::R11);

                Emit_Task_Reference_Drop(Count(), Gpr::R12);

                __As.Arith_Imm(extension::kAdd, Gpr::Rsp, 32);
                __As.Pop(Gpr::R15);
                __As.Pop(Gpr::R14);
                __As.Pop(Gpr::R13);
                __As.Pop(Gpr::R12);
                __As.Leave();
                __As.Ret();
                return true;
            }

            bool Lowering::Emit_Await(uint32_t index, const std::vector<DecodedOperand>& operands)
            {
                Gpr result = Native(operands[0].reg);
                __As.Push(Gpr::R12);
                __Depth += 8;
                __As.Push(result);
                __Depth += 8;

                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::Rsp);
                __As.Mov_Imm(Gpr::Rdx, 4, -1);
                SystemCall wait_for_single_object{"kernel32.dll", "WaitForSingleObject", 2};
                Call_Import(__Environment.imports.Add(wait_for_single_object));
                Emit_Abort_If_Equal(Gpr::Rax, -1, index);

                __As.Mov_Imm(Gpr::R10, 8, 0);
                __As.Push(Gpr::R10);
                __Depth += 8;
                Mov(Gpr::R10, Gpr::Rsp);
                __As.Arith_Imm(extension::kAdd, Gpr::R10, 8);
                __As.Op_Base(encoding::kMovLoad, 8, Gpr::Rcx, Gpr::R10);
                Mov(Gpr::Rdx, Gpr::Rsp);

                SystemCall get_exit_code{"kernel32.dll", "GetExitCodeThread", 2};
                Call_Import(__Environment.imports.Add(get_exit_code));
                Emit_Abort_If_Zero(Gpr::Rax, index);
                __As.Op_Base(encoding::kMovLoad, 4, Gpr::R12, Gpr::Rsp);

                __As.Arith_Imm(extension::kAdd, Gpr::Rsp, 16);
                __Depth -= 16;
                __As.Op_Reg(encoding::kMovRegReg, 4, Gpr::R12, result, false);
                __As.Pop(Gpr::R12);
                __Depth -= 8;
                return true;
            }

            void Lowering::Emit_Abort_If_Zero(Gpr value, uint32_t owner)
            {
                __As.Op_Reg(encoding::kTest, 4, value, value, false);
                uint32_t success = __Next_Local_Label++;
                __As.Jump_If(Condition::NotEqual, success, owner, __Near[owner] != 0);

                __As.Mov_Imm(Gpr::Rcx, 4, 1);
                SystemCall exit_process{"kernel32.dll", "ExitProcess", 1};
                Call_Import(__Environment.imports.Add(exit_process));
                __As.Ret();
                __As.Bind(success);
            }

            void Lowering::Emit_Abort_If_Equal(Gpr value, int32_t expected, uint32_t owner)
            {
                __As.Mov_Imm(Gpr::R10, 4, expected);
                __As.Op_Reg(encoding::kCmp, 4, Gpr::R10, value, false);
                uint32_t success = __Next_Local_Label++;
                __As.Jump_If(Condition::NotEqual, success, owner, __Near[owner] != 0);

                __As.Mov_Imm(Gpr::Rcx, 4, 1);
                SystemCall exit_process{"kernel32.dll", "ExitProcess", 1};
                Call_Import(__Environment.imports.Add(exit_process));
                __As.Ret();
                __As.Bind(success);
            }

            uint32_t Lowering::Reserve_Import_Stack(uint32_t extra_bytes)
            {
                uint32_t reserve = __Environment.convention.shadow_space + extra_bytes;
                uint32_t pad = ((__Depth + reserve) % 16 != 0) ? 8 : 0;
                reserve += pad;
                if (reserve != 0)
                {
                    __As.Arith_Imm(extension::kSub, Gpr::Rsp, static_cast<int32_t>(reserve));
                }
                return reserve;
            }

            void Lowering::Call_Import_Reserved(uint32_t slot, uint32_t reserve)
            {
                Reference target;
                target.kind = ReferenceKind::Import;
                target.index = slot;
                __As.Call_Rip(target);
                if (reserve != 0)
                {
                    __As.Arith_Imm(extension::kAdd, Gpr::Rsp, static_cast<int32_t>(reserve));
                }
            }

            // The callee needs 16-byte alignment at the call, so padding is added when the tracked
            // depth plus the shadow space is not a multiple of 16.
            void Lowering::Call_Import(uint32_t slot)
            {
                Call_Import_Reserved(slot, Reserve_Import_Stack(0));
            }

            // cmp a, b. Unless fused, the boolean result is written back into a.
            void Lowering::Emit_Compare(uint32_t index, bool fused)
            {
                const Instruction& inst = __Instructions[index];
                Reg target = inst.operands[0].reg;
                uint32_t size = bytegen::Bytes_Of(target);
                Gpr rhs = Source_Aligned(target, inst.operands[1].reg);

                __As.Op_Reg(encoding::kCmp, size, rhs, Native(target), size == 1);
                Condition condition = Condition_Of(inst.op, bytegen::Is_Signed(target));

                if (fused)
                {
                    const Instruction& branch = __Instructions[index + 2];
                    bool jump_when_true = branch.op == opcodes::jnz;
                    __As.Jump_If(jump_when_true ? condition : Negate(condition), Thread(__Target[index + 2]), index,
                                 __Near[index] != 0);
                    return;
                }

                __As.Setcc(condition, Native(target));
                Convert(Native(target), size, Native(target), 1, false);
            }

            void Lowering::Emit_Alu(bytegen::Reg target, bytegen::Reg source, Encoding pair)
            {
                uint32_t size = bytegen::Bytes_Of(target);
                Gpr rhs = Source_Aligned(target, source);
                __As.Op_Reg(pair, size, rhs, Native(target), size == 1);
            }

            // imul computes the low bits identically for any width, so it always uses at least 32 bits.
            void Lowering::Emit_Multiply(bytegen::Reg target, bytegen::Reg source)
            {
                uint32_t size = bytegen::Bytes_Of(target);
                Gpr rhs = Source_Aligned(target, source);
                __As.Op_Reg(encoding::kImul, size < 4 ? 4 : size, Native(target), rhs, false);
            }

            // Division uses rax and rdx, so the operation runs in 64 bits and both
            // registers are restored afterwards.
            void Lowering::Emit_Divide(bytegen::Reg target, bytegen::Reg source, bool remainder)
            {
                Gpr dst = Native(target);
                uint32_t size = bytegen::Bytes_Of(target);
                bool is_signed = bytegen::Is_Signed(target);

                Mov(Gpr::R10, Gpr::Rax);
                Mov(Gpr::R11, Gpr::Rdx);

                Convert(Gpr::R9, 8, Saved(Native(source)), bytegen::Bytes_Of(source), is_signed);
                Convert(Gpr::Rax, 8, Saved(dst), size, is_signed);

                if (is_signed)
                {
                    __As.Cqo();
                    __As.Op_Ext(encoding::kGroupUnary, 8, extension::kIdiv, Gpr::R9, false);
                }
                else
                {
                    __As.Op_Reg(encoding::kXor, 4, Gpr::Rdx, Gpr::Rdx, false);
                    __As.Op_Ext(encoding::kGroupUnary, 8, extension::kDiv, Gpr::R9, false);
                }

                Mov(Gpr::R8, remainder ? Gpr::Rdx : Gpr::Rax);
                Mov(Gpr::Rax, Gpr::R10);
                Mov(Gpr::Rdx, Gpr::R11);
                Convert(dst, size, Gpr::R8, 8, is_signed);
            }

            // Shifts by a register need the count in cl, so rcx is borrowed unless it already holds the count.
            void Lowering::Emit_Shift(bytegen::Reg target, bytegen::Reg source, uint8_t operation)
            {
                Gpr dst = Native(target);
                Gpr count = Native(source);
                uint32_t size = bytegen::Bytes_Of(target);
                bool byte = size == 1;

                if (count == Gpr::Rcx)
                {
                    __As.Op_Ext(encoding::kGroupShift, size, operation, dst, byte);
                    return;
                }

                if (dst == Gpr::Rcx)
                {
                    Mov(Gpr::R10, count);
                    Mov(Gpr::R11, Gpr::Rcx);
                    Mov(Gpr::Rcx, Gpr::R10);
                    __As.Op_Ext(encoding::kGroupShift, size, operation, Gpr::R11, byte);
                    Mov(Gpr::Rcx, Gpr::R11);
                    return;
                }

                Mov(Gpr::R11, Gpr::Rcx);
                Mov(Gpr::Rcx, count);
                __As.Op_Ext(encoding::kGroupShift, size, operation, dst, byte);
                Mov(Gpr::Rcx, Gpr::R11);
            }

            void Lowering::Load_Immediate(bytegen::Reg reg, int64_t value)
            {
                Gpr dst = Native(reg);
                if (value == 0)
                {
                    // Flags are only read by a branch or setcc directly after a compare, never after movi.
                    __As.Op_Reg(encoding::kXor, 4, dst, dst, false);
                    return;
                }
                __As.Mov_Imm(dst, bytegen::Bytes_Of(reg), value);
            }

            bool Lowering::Reference_Of(const DecodedOperand& operand, Reference& out)
            {
                if (!operand.is_reference ||
                    (operand.section != SectionKind::Data && operand.section != SectionKind::ReadOnly))
                {
                    __Environment.diagnostics.Error("acesso de memória fora das seções de dados suportadas");
                    return false;
                }
                out = Reference{};
                out.kind = ReferenceKind::Section;
                out.index = static_cast<uint32_t>(operand.section);
                out.addend = operand.section_offset;
                return true;
            }

            // Returns the register holding the source with the width of the target.
            Gpr Lowering::Source_Aligned(bytegen::Reg target, bytegen::Reg source)
            {
                if (bytegen::Bytes_Of(target) == bytegen::Bytes_Of(source))
                {
                    return Native(source);
                }
                Convert(Gpr::R11, bytegen::Bytes_Of(target), Native(source), bytegen::Bytes_Of(source),
                        bytegen::Is_Signed(source));
                return Gpr::R11;
            }

            // Copies src into dst at the destination width, extending by the source sign when widening.
            void Lowering::Convert(Gpr dst, uint32_t dst_size, Gpr src, uint32_t src_size, bool is_signed)
            {
                if (dst_size <= src_size)
                {
                    if (dst != src)
                    {
                        __As.Op_Reg(encoding::kMovStore, dst_size, src, dst, dst_size == 1 || src_size == 1);
                    }
                    return;
                }

                if (src_size == 4)
                {
                    if (is_signed)
                    {
                        __As.Op_Reg(encoding::kMovsxd, 8, dst, src, false);
                    }
                    else
                    {
                        // Writing a 32-bit register zero-extends it to 64 bits.
                        __As.Op_Reg(encoding::kMovRegReg, 4, src, dst, false);
                    }
                    return;
                }

                if (src_size == 1)
                {
                    const Encoding pair = is_signed ? encoding::kMovsxByte : encoding::kMovzxByte;
                    __As.Op_Reg(pair, dst_size, dst, src, true);
                }
                else
                {
                    const Encoding pair = is_signed ? encoding::kMovsxWord : encoding::kMovzxWord;
                    __As.Op_Reg(pair, dst_size, dst, src, false);
                }
            }

            void Lowering::Mov(Gpr dst, Gpr src)
            {
                if (dst != src)
                {
                    __As.Op_Reg(encoding::kMovRegReg, 8, src, dst, false);
                }
            }
        }
    }
}

namespace vysionc
{
    namespace linker
    {
        namespace x64
        {
            // dst = dst op src for scalar double (8 bytes, F2) or float (4 bytes, F3).
            // Both operands are staged in xmm0/xmm1, which are volatile in Win64 and not used by the allocator.
            // dst = (a <cond> b) as 0 or 1. Less-than and less-or-equal swap the operands so that only the
            // 'above' conditions are needed. ucomis sets ZF, PF and CF to 1 for unordered (NaN) operands,
            // so every ordered comparison is false for NaN, and != is true for NaN.
            void Lowering::Emit_Float_Compare(bytegen::Reg dst, bytegen::Reg a, bytegen::Reg b, FloatCompare cond)
            {
                uint32_t size = bytegen::Bytes_Of(a);
                uint8_t prefix = size == 8 ? bytes::kOperandSizePrefix : 0;
                const bool swap = cond == FloatCompare::Less || cond == FloatCompare::LessEqual;
                __As.Sse_Move_To(0, Native(swap ? b : a), size);
                __As.Sse_Move_To(1, Native(swap ? a : b), size);
                __As.Sse_Compare(prefix, 0, 1);

                // mov does not touch the flags, so the zeroing happens between ucomis and setcc.
                __As.Mov_Imm(Gpr::R10, 8, 0);
                __As.Mov_Imm(Gpr::R11, 8, 0);
                switch (cond)
                {
                    case FloatCompare::Less:
                    case FloatCompare::Greater:
                        __As.Setcc(Condition::Above, Gpr::R10);
                        break;
                    case FloatCompare::LessEqual:
                    case FloatCompare::GreaterEqual:
                        __As.Setcc(Condition::AboveEqual, Gpr::R10);
                        break;
                    case FloatCompare::Equal:
                        // Equal means ZF = 1 and PF = 0; the parity flag excludes NaN.
                        __As.Setcc(Condition::Equal, Gpr::R10);
                        __As.Setcc(Condition::NoParity, Gpr::R11);
                        __As.Op_Reg(encoding::kAnd, 8, Gpr::R11, Gpr::R10, false);
                        break;
                    case FloatCompare::NotEqual:
                        __As.Setcc(Condition::NotEqual, Gpr::R10);
                        __As.Setcc(Condition::Parity, Gpr::R11);
                        __As.Op_Reg(encoding::kOr, 8, Gpr::R11, Gpr::R10, false);
                        break;
                }
                Mov(Native(dst), Gpr::R10);
            }

            void Lowering::Emit_Float_Arith(bytegen::Reg dst, bytegen::Reg src, uint16_t opcode)
            {
                uint32_t size = bytegen::Bytes_Of(dst);
                uint8_t prefix = size == 8 ? bytes::kSseDoublePrefix : bytes::kSseSinglePrefix;
                __As.Sse_Move_To(0, Native(dst), size);
                __As.Sse_Move_To(1, Native(src), size);
                __As.Sse_Arith(opcode, prefix, 0, 1);
                __As.Sse_Move_From(Native(dst), 0, size);
            }
        }
    }
}
