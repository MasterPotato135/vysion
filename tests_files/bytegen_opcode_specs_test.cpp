#include <bytegen/instructions.hpp>

#include <iostream>

int main()
{
    using namespace vysionc::bytegen;

    const InstructionSpec& console_input = Spec_Of(opcodes::sys_console_input);
    if (!console_input.is_syscall || !console_input.operands.empty())
    {
        std::cerr << "console_input must be a zero-operand syscall\n";
        return 1;
    }

    const InstructionSpec& last_opcode = Spec_Of(opcodes::sys_console_isenabled);
    if (!last_opcode.is_syscall || !last_opcode.operands.empty())
    {
        std::cerr << "last opcode must have a valid syscall spec\n";
        return 1;
    }

    const InstructionSpec& invalid_opcode = Spec_Of(static_cast<opcodes>(kOpcodeCount));
    if (invalid_opcode.is_syscall || !invalid_opcode.operands.empty())
    {
        std::cerr << "out-of-range opcode must return an empty invalid spec\n";
        return 1;
    }

    Section code(SectionKind::Code);
    LabelTable labels;
    GenDiagnostics diagnostics;
    Emitter emitter(code, labels, diagnostics);
    emitter.Emit(opcodes::sys_console_input);
    if (diagnostics.Has_Errors() || code.Size() != kOpcodeBytes ||
        code.Elements().size() != 1 || code.Elements().front().size != kOpcodeBytes)
    {
        std::cerr << "console_input must emit exactly its opcode\n";
        return 1;
    }

    std::cout << "PASS console_input opcode specification and emission\n";
    std::cout << "PASS opcode bounds return an empty invalid specification\n";
    return 0;
}
