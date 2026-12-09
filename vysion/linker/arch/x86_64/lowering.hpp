#ifndef LINKER_X86_64_LOWERING_HPP
#define LINKER_X86_64_LOWERING_HPP

#include <array>
#include <bytegen/diagnostics.hpp>
#include <cstdint>
#include <bin_arch/x86.hpp>
#include <linker/arch/x86_64/assembler.hpp>
#include <linker/bytecode.hpp>
#include <linker/imports.hpp>
#include <vector>

namespace vysionc
{
    namespace linker
    {
        namespace x64
        {
            struct LoweringEnvironment
            {
                SystemCallResolver resolve;
                CallingConvention convention;
                ImportTable& imports;
                bytegen::GenDiagnostics& diagnostics;
                bool is_dll = false;
            };

            struct LoweredCode
            {
                std::vector<uint8_t> bytes;
                std::vector<Reference> references;
                uint32_t entry = 0;
                std::vector<uint32_t> instruction_offsets;
            };

            class Lowering
            {
            public:
                Lowering(const std::vector<Instruction>& instructions, uint32_t entry_offset, uint32_t code_size,
                         const LoweringEnvironment& environment);

                bool Run(LoweredCode& out);

            private:
                static constexpr uint32_t kNone = 0xFFFFFFFFu;

                uint32_t Count() const;
                uint32_t Index_Of(uint64_t offset) const;
                uint32_t Thread(uint32_t target) const;
                int32_t Local(int64_t offset) const;

                bool Analyze();
                bool Is_Supported(const Instruction& inst, SystemCall& call);
                bool Emit_All();
                bool Emit_Entry();
                bool Emit(uint32_t index);

                bool Emit_Enter(uint32_t index, int64_t frame);
                bool Emit_Argument(bytegen::Reg reg, int64_t position);
                bool Emit_Global_Load(bytegen::Reg reg, const DecodedOperand& source);
                bool Emit_Global_Store(const DecodedOperand& target, bytegen::Reg source);
                bool Emit_Address_Load(bytegen::Reg reg, const DecodedOperand& source);
                bool Emit_Exit(bytegen::Reg reg);
                bool Emit_Syscall(opcodes op);
                bool Emit_Import_Call(opcodes op);
                bool Emit_Object_New(uint32_t index, const std::vector<DecodedOperand>& operands);
                bool Emit_Array_New(uint32_t index, const std::vector<DecodedOperand>& operands);
                void Emit_Float_Arith(bytegen::Reg dst, bytegen::Reg src, uint16_t opcode);
                void Emit_Float_Compare(bytegen::Reg dst, bytegen::Reg a, bytegen::Reg b, FloatCompare cond);
                bool Emit_Task_Create(uint32_t index, const std::vector<DecodedOperand>& operands);
                bool Emit_Generator_Create(uint32_t index, const std::vector<DecodedOperand>& operands);
                bool Emit_Generator_Next(uint32_t index, const std::vector<DecodedOperand>& operands);
                bool Emit_Generator_Free(uint32_t index, const std::vector<DecodedOperand>& operands);
                bool Emit_Generator_Cancelled(uint32_t index, const std::vector<DecodedOperand>& operands);
                bool Emit_Generator_Yield(uint32_t index, const std::vector<DecodedOperand>& operands);
                bool Emit_Generator_Done(uint32_t index, const std::vector<DecodedOperand>& operands);
                bool Emit_Task_Input_Create(uint32_t index, const std::vector<DecodedOperand>& operands);
                bool Emit_Task_Start(uint32_t index, const std::vector<DecodedOperand>& operands);
                bool Emit_Await(uint32_t index, const std::vector<DecodedOperand>& operands);
                bool Emit_Task_Await(uint32_t index, const std::vector<DecodedOperand>& operands);
                bool Emit_Task_Await_Pointer(uint32_t index, const std::vector<DecodedOperand>& operands);
                bool Emit_Task_Retain(uint32_t index, const std::vector<DecodedOperand>& operands);
                bool Emit_Task_Release(uint32_t index, const std::vector<DecodedOperand>& operands);
                bool Emit_Task_Worker_Release(uint32_t index, const std::vector<DecodedOperand>& operands);
                bool Emit_Managed_Retain(uint32_t index, Gpr value);
                bool Emit_Managed_Release(uint32_t index, Gpr value);
                void Emit_Task_Reference_Drop(uint32_t index, Gpr task);
                bool Emit_Task_Input_Worker();
                void Emit_Abort_If_Zero(Gpr value, uint32_t owner);
                void Emit_Abort_If_Equal(Gpr value, int32_t expected, uint32_t owner);
                uint32_t Reserve_Import_Stack(uint32_t extra_bytes);
                void Call_Import_Reserved(uint32_t slot, uint32_t reserve);
                void Call_Import(uint32_t slot);
                void Emit_Compare(uint32_t index, bool fused);
                void Emit_Alu(bytegen::Reg target, bytegen::Reg source, Encoding pair);
                void Emit_Multiply(bytegen::Reg target, bytegen::Reg source);
                void Emit_Divide(bytegen::Reg target, bytegen::Reg source, bool remainder);
                void Emit_Shift(bytegen::Reg target, bytegen::Reg source, uint8_t operation);
                void Load_Immediate(bytegen::Reg reg, int64_t value);

                bool Reference_Of(const DecodedOperand& operand, Reference& out);
                Gpr Source_Aligned(bytegen::Reg target, bytegen::Reg source);
                void Convert(Gpr dst, uint32_t dst_size, Gpr src, uint32_t src_size, bool is_signed);
                void Mov(Gpr dst, Gpr src);

                const std::vector<Instruction>& __Instructions;
                const uint32_t __Entry_Offset;
                const uint32_t __Code_Size;
                LoweringEnvironment __Environment;

                // Per instruction: branch target index, enter arity, skip and fusion flags, branch width.
                std::vector<uint32_t> __Target;
                std::vector<uint32_t> __Arity;
                std::vector<uint8_t> __Skip;
                std::vector<uint8_t> __Fused;
                std::vector<uint8_t> __Near;
                std::vector<uint32_t> __Instruction_Positions;

                Assembler __As;
                uint32_t __Main = kNone;
                uint32_t __Entry_Position = 0;
                uint32_t __Depth = 0;
                uint32_t __Frame = 0;
                uint32_t __Arguments = 0;
                uint32_t __Next_Local_Label = 0;
                bool __Has_Task_Input = false;
            };
        }
    }
}

#endif
