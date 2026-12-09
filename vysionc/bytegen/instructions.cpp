#include <bytegen/instructions.hpp>
#include <cstddef>

namespace vysionc
{
    namespace bytegen
    {
        namespace
        {
            using K = OperandKind;

            // Builds the operand table for all opcodes.
            // System opcodes (sys_*) have no encoded operands: arguments
            // live in the syscall convention registers.
            std::vector<InstructionSpec> Build_Table()
            {
                const size_t count = kOpcodeCount;
                std::vector<InstructionSpec> table(count);

                for (size_t i = 0; i < count; ++i)
                {
                    table[i].is_syscall = i >= static_cast<size_t>(opcodes::sys_getcursor) &&
                                          i <= static_cast<size_t>(opcodes::sys_console_isenabled);
                }

                auto set = [&table](std::initializer_list<opcodes> ops, std::initializer_list<K> kinds)
                {
                    for (opcodes op : ops)
                    {
                        table[static_cast<size_t>(op)].operands.assign(kinds.begin(), kinds.end());
                    }
                };

                const K R = K::Register;
                const K I = K::Immediate;
                const K A = K::Address;
                const K L = K::Label;
                const K T = K::Type;
                const K W = K::Word;

                // Arithmetic
                set({opcodes::addix, opcodes::subix, opcodes::multix, opcodes::divix, opcodes::modix,
                     opcodes::andix, opcodes::orix, opcodes::xorix, opcodes::shlix, opcodes::shrix,
                     opcodes::sarix, opcodes::rolix, opcodes::rorix}, {R, I, I});
                set({opcodes::addx, opcodes::subx, opcodes::multx, opcodes::divx, opcodes::modx,
                     opcodes::andx, opcodes::orx, opcodes::xorx, opcodes::shlx, opcodes::shrx,
                     opcodes::sarx, opcodes::rolx, opcodes::rorx, opcodes::min, opcodes::max,
                     opcodes::mulhi, opcodes::divmod}, {R, R});
                set({opcodes::neg, opcodes::abs, opcodes::inc, opcodes::dec, opcodes::not_, opcodes::bswap,
                     opcodes::clz, opcodes::ctz, opcodes::popcnt}, {R});
                set({opcodes::inci, opcodes::deci}, {R, I});
                set({opcodes::bittest, opcodes::bitset, opcodes::bitclear, opcodes::bitflip}, {R, W});

                // Registers and comparisons
                set({opcodes::mov, opcodes::swap, opcodes::copy, opcodes::cmpx, opcodes::cmpeq,
                     opcodes::cmpne, opcodes::cmplt, opcodes::cmple, opcodes::cmpgt, opcodes::cmpge,
                     opcodes::fncompare}, {R, R});
                set({opcodes::fcmp}, {R, R, R, W});
                set({opcodes::movi}, {R, I});
                set({opcodes::cmpix}, {R, I, I});
                set({opcodes::clr, opcodes::test}, {R});
                set({opcodes::testi}, {R, I});
                set({opcodes::lea}, {R, R, W});
                set({opcodes::select}, {R, R, R});

                // Branches and conditional calls (all take a label)
                set({opcodes::call, opcodes::calle, opcodes::callne, opcodes::calll, opcodes::callle,
                     opcodes::callg, opcodes::callge, opcodes::callz, opcodes::callnz, opcodes::callc,
                     opcodes::callnc, opcodes::callo, opcodes::callno, opcodes::calls, opcodes::callns,
                     opcodes::jmp, opcodes::jz, opcodes::jnz, opcodes::async}, {L});

                // Memory
                set({opcodes::ld, opcodes::ld64, opcodes::ld32, opcodes::ld16, opcodes::ld8,
                     opcodes::ldsx, opcodes::ldzx}, {R, A});
                set({opcodes::ldi}, {R, I});
                set({opcodes::ldr}, {R, R});
                set({opcodes::wr, opcodes::wr64, opcodes::wr32, opcodes::wr16, opcodes::wr8}, {A, R});
                set({opcodes::wri}, {A, I});
                set({opcodes::wrr}, {A, R});
                set({opcodes::memcpy, opcodes::memset}, {R, R, R});
                set({opcodes::memcmp}, {R, R, R, R});
                set({opcodes::alloc, opcodes::realloc}, {R, R});
                set({opcodes::free}, {R});
                set({opcodes::obj_new}, {R, I});

                // Arrays and iterators
                set({opcodes::newarr}, {R, T, R, R, W});
                set({opcodes::delarr, opcodes::iter_free}, {R});
                set({opcodes::arrlen, opcodes::arrcopy, opcodes::arrresize, opcodes::arrtype}, {R, R});
                set({opcodes::arrget, opcodes::arrset}, {R, R, R});
                set({opcodes::iter_create, opcodes::iter_next, opcodes::iter_value, opcodes::iter_end}, {R, R});

                // Function pointers
                set({opcodes::callr, opcodes::fnnull}, {R});
                set({opcodes::callri}, {R, W});
                set({opcodes::fnptr, opcodes::thread_create}, {R, L});
                set({opcodes::module_load}, {R, R});
                set({opcodes::module_has, opcodes::module_getproc}, {R, R, R});
                set({opcodes::task_create}, {R, L, W});
                set({opcodes::generator_create}, {R, L, W});

                // Stack and function frame
                set({opcodes::push, opcodes::pop, opcodes::get, opcodes::retr}, {R});
                set({opcodes::pushi, opcodes::reti}, {I});
                set({opcodes::peek, opcodes::bounds, opcodes::switch_, opcodes::arg, opcodes::local,
                     opcodes::loadlocal, opcodes::strnew, opcodes::callri}, {R, W});
                set({opcodes::getfield}, {R, R, W});
                set({opcodes::stackalloc, opcodes::stackfree, opcodes::enter, opcodes::chkstk,
                     opcodes::syscall, opcodes::trap}, {W});
                set({opcodes::stacksize}, {R});
                set({opcodes::argi}, {R, I});
                set({opcodes::locals}, {R, W, W});
                set({opcodes::storelocal}, {W, R});
                set({opcodes::case_}, {I, L});
                set({opcodes::default_}, {L});

                // Conversions and floating point
                set({opcodes::cast, opcodes::zext, opcodes::sext, opcodes::trunc, opcodes::itof,
                     opcodes::ftoi, opcodes::reinterpret, opcodes::fadd, opcodes::fsub, opcodes::fmul,
                     opcodes::fdiv, opcodes::fmin, opcodes::fmax}, {R, R});
                set({opcodes::fneg, opcodes::fabs, opcodes::fsqrt, opcodes::fround, opcodes::ffloor,
                     opcodes::fceil, opcodes::ftrunc}, {R});

                // Strings
                set({opcodes::strfree, opcodes::exit, opcodes::debug, opcodes::thread_join,
                     opcodes::mutex_lock, opcodes::mutex_unlock, opcodes::delobj,
                     opcodes::task_start, opcodes::await, opcodes::task_cancel}, {R});
                set({opcodes::strcpy, opcodes::strcat, opcodes::strlen}, {R, R});
                set({opcodes::strcmp, opcodes::strget, opcodes::strset}, {R, R, R});

                // Objects
                set({opcodes::newobj}, {R, T});
                set({opcodes::getstatic}, {R, T, W});
                set({opcodes::setfield}, {R, W, R});
                set({opcodes::setstatic}, {T, W, R});
                set({opcodes::vcall}, {R, W});
                set({opcodes::instanceof, opcodes::checkcast}, {R, R, T});

                // Async and atomics
                set({opcodes::awaitall, opcodes::awaitany}, {R, W});
                set({opcodes::task_status}, {R, R});
                set({opcodes::atomic_load}, {R, A});
                set({opcodes::atomic_store}, {A, R});
                set({opcodes::atomic_add, opcodes::atomic_sub, opcodes::atomic_exchange}, {R, A, R});
                set({opcodes::cas}, {R, A, R, R});
                set({opcodes::localaddr, opcodes::async_arg}, {R, W});
                set({opcodes::task_getarg}, {R, R, W});
                set({opcodes::task_await, opcodes::task_await_ptr}, {R, R});
                set({opcodes::task_input_create}, {R});
                set({opcodes::task_retain, opcodes::task_release}, {R});
                set({opcodes::task_worker_release}, {W});
                set({opcodes::managed_retain, opcodes::managed_release}, {R});
                set({opcodes::async_context}, {W});
                set({opcodes::async_result}, {W, R});
                set({opcodes::generator_context, opcodes::generator_done}, {W});
                set({opcodes::generator_arg, opcodes::generator_cancelled}, {R, W});
                set({opcodes::generator_yield}, {R, R, W});
                set({opcodes::atomic_loadr}, {R, R});
                set({opcodes::atomic_storer}, {R, R});
                set({opcodes::atomic_addr, opcodes::atomic_subr}, {R, R, R});

                return table;
            }

            const std::vector<InstructionSpec>& Table()
            {
                static const std::vector<InstructionSpec> table = Build_Table();
                return table;
            }

            void Put_Le(std::vector<uint8_t>& out, uint64_t value, int bytes)
            {
                for (int i = 0; i < bytes; ++i)
                {
                    out.push_back(static_cast<uint8_t>((value >> (8 * i)) & 0xFF));
                }
            }
        }

        Operand Operand::Register(Reg reg)
        {
            Operand op;
            op.kind = OperandKind::Register;
            op.reg = reg;
            return op;
        }

        Operand Operand::Immediate(int64_t value)
        {
            Operand op;
            op.kind = OperandKind::Immediate;
            op.value = value;
            return op;
        }

        Operand Operand::Word(uint32_t value)
        {
            Operand op;
            op.kind = OperandKind::Word;
            op.value = value;
            return op;
        }

        Operand Operand::Type(uint32_t type_id)
        {
            Operand op;
            op.kind = OperandKind::Type;
            op.value = type_id;
            return op;
        }

        Operand Operand::Label(LabelId label)
        {
            Operand op;
            op.kind = OperandKind::Label;
            op.label = label;
            return op;
        }

        Operand Operand::Address(uint64_t absolute)
        {
            Operand op;
            op.kind = OperandKind::Address;
            op.value = static_cast<int64_t>(absolute);
            return op;
        }

        Operand Operand::Reference(SectionKind section, uint32_t offset, OperandKind kind)
        {
            Operand op;
            op.kind = kind;
            op.section = section;
            op.value = offset;
            op.relocated = true;
            return op;
        }

        const InstructionSpec& Spec_Of(opcodes op)
        {
            const size_t index = static_cast<size_t>(op);
            const std::vector<InstructionSpec>& table = Table();
            if (index >= table.size())
            {
                static const InstructionSpec invalid_spec;
                return invalid_spec;
            }
            return table[index];
        }

        uint32_t Operand_Size(OperandKind kind)
        {
            switch (kind)
            {
                case OperandKind::Register: return 1;
                case OperandKind::Immediate: return 8;
                case OperandKind::Address: return 8;
                case OperandKind::Label: return 4;
                case OperandKind::Type: return 4;
                case OperandKind::Word: return 4;
            }
            return 0;
        }

        uint32_t Encoded_Size(opcodes op)
        {
            return Operand_Offset(op, Spec_Of(op).operands.size());
        }

        uint32_t Operand_Offset(opcodes op, size_t index)
        {
            const InstructionSpec& spec = Spec_Of(op);
            uint32_t offset = kOpcodeBytes;
            for (size_t i = 0; i < index && i < spec.operands.size(); ++i)
            {
                offset += Operand_Size(spec.operands[i]);
            }
            return offset;
        }

        Emitter::Emitter(Section& code, LabelTable& labels, GenDiagnostics& diagnostics)
            : __Code(code), __Labels(labels), __Diagnostics(diagnostics)
        {
        }

        uint32_t Emitter::Emit(opcodes op, std::initializer_list<Operand> operands)
        {
            return Emit_Vector(op, std::vector<Operand>(operands));
        }

        uint32_t Emitter::Emit_Vector(opcodes op, const std::vector<Operand>& operands)
        {
            const uint32_t start = __Code.Size();
            if (!Validate(op, operands))
            {
                return start;
            }

            std::vector<uint8_t> bytes;
            const uint16_t code = static_cast<uint16_t>(op);
            Put_Le(bytes, code, kOpcodeBytes);

            for (const Operand& operand : operands)
            {
                const uint32_t position = start + static_cast<uint32_t>(bytes.size());
                switch (operand.kind)
                {
                    case OperandKind::Register:
                        bytes.push_back(static_cast<uint8_t>(operand.reg));
                        break;

                    case OperandKind::Immediate:
                    case OperandKind::Address:
                        if (operand.relocated)
                        {
                            // Address in another section: the real value is written at link time.
                            __Code.Relocations().push_back(
                                Relocation{position, operand.section, static_cast<uint32_t>(operand.value)});
                            Put_Le(bytes, 0, 8);
                        }
                        else
                        {
                            Put_Le(bytes, static_cast<uint64_t>(operand.value), 8);
                        }
                        break;

                    case OperandKind::Label:
                        __Labels.Add_Fixup(position, operand.label);
                        Put_Le(bytes, 0, 4);
                        break;

                    case OperandKind::Type:
                    case OperandKind::Word:
                        Put_Le(bytes, static_cast<uint64_t>(operand.value), 4);
                        break;
                }
            }

            __Code.Append_Raw(bytes);
            __Code.Add_Element(start, static_cast<uint32_t>(bytes.size()));
            return start;
        }

        void Emitter::Bind(LabelId label)
        {
            if (!__Labels.Bind(label, __Code.Size()))
            {
                __Diagnostics.Error("label já ligada ou inválida: " + __Labels.Name_Of(label));
            }
        }

        void Emitter::Patch_Word(uint32_t instruction, size_t operand_index, uint32_t value)
        {
            const std::vector<uint8_t>& bytes = __Code.Bytes();
            if (instruction + kOpcodeBytes > bytes.size())
            {
                __Diagnostics.Error("patch fora dos limites da seção de código");
                return;
            }
            uint16_t code = static_cast<uint16_t>(bytes[instruction] | (bytes[instruction + 1] << 8));
            opcodes op = static_cast<opcodes>(code);
            __Code.Patch(instruction + Operand_Offset(op, operand_index), &value, sizeof(value));
        }

        uint32_t Emitter::Offset() const
        {
            return __Code.Size();
        }

        bool Emitter::Validate(opcodes op, const std::vector<Operand>& operands) const
        {
            const InstructionSpec& spec = Spec_Of(op);
            if (operands.size() != spec.operands.size())
            {
                __Diagnostics.Error("quantidade de operandos inválida para o opcode " +
                                    std::to_string(static_cast<int>(op)) + ": esperado " +
                                    std::to_string(spec.operands.size()) + ", recebido " +
                                    std::to_string(operands.size()));
                return false;
            }
            for (size_t i = 0; i < operands.size(); ++i)
            {
                if (operands[i].kind != spec.operands[i])
                {
                    __Diagnostics.Error("tipo de operando inválido no opcode " +
                                        std::to_string(static_cast<int>(op)) + ", posição " + std::to_string(i));
                    return false;
                }
            }
            return true;
        }
    }
}
