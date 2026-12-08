#include <bytegen/diagnostics.hpp>
#include <bytegen/instructions.hpp>
#include <bytegen/registers.hpp>
#include <bytegen/sections.hpp>
#include <cstdio>
#include <linker/linker.hpp>

using namespace vysionc;
using namespace vysionc::bytegen;

// Builds Main.main with interleaved loads of two arguments, then links it to a Windows PE.
// Exit code 0 means the executable was produced; inspect the output with a PE parser.
int main(int argc, char** argv)
{
    const char* output = argc > 1 ? argv[1] : "smoke.exe";

    Image image;
    LabelTable labels;
    GenDiagnostics diagnostics;
    Emitter emitter(image.Get(SectionKind::Code), labels, diagnostics);

    const Reg value = Register_Of(Column::Second, Row::A, Sign::Unsigned);
    LabelId main_label = labels.Create("Main.main");

    emitter.Bind(main_label);
    image.Set_Entry(image.Get(SectionKind::Code).Size());
    emitter.Emit(opcodes::enter, {Operand::Word(16)});
    emitter.Emit(opcodes::arg, {Operand::Register(value), Operand::Word(0)});
    emitter.Emit(opcodes::storelocal, {Operand::Word(0), Operand::Register(value)});
    emitter.Emit(opcodes::arg, {Operand::Register(value), Operand::Word(1)});
    emitter.Emit(opcodes::storelocal, {Operand::Word(8), Operand::Register(value)});
    emitter.Emit(opcodes::movi, {Operand::Register(value), Operand::Immediate(42)});
    emitter.Emit(opcodes::storelocal, {Operand::Word(0), Operand::Register(value)});
    emitter.Emit(opcodes::leave);
    emitter.Emit(opcodes::ret);

    labels.Resolve(image.Get(SectionKind::Code), diagnostics);

    std::vector<uint8_t> bytecode;
    if (!image.Link(bytecode, diagnostics))
    {
        std::fprintf(stderr, "bytecode link failed\n");
        return 1;
    }

    std::vector<uint8_t> executable;
    GenDiagnostics link_diagnostics;
    if (!linker::Link(bytecode, linker::Target{}, executable, link_diagnostics))
    {
        for (const GenDiagnostic& item : link_diagnostics.All())
        {
            std::fprintf(stderr, "error: %s\n", item.message.c_str());
        }
        return 2;
    }

    std::FILE* file = std::fopen(output, "wb");
    if (file == nullptr)
    {
        return 3;
    }
    std::fwrite(executable.data(), 1, executable.size(), file);
    std::fclose(file);
    std::printf("wrote %s (%zu bytes)\n", output, executable.size());
    return 0;
}
