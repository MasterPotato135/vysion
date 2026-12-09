#ifndef BIN_ARCH_VYSION_WIN_HPP
#define BIN_ARCH_VYSION_WIN_HPP

// PE32+ (Windows executable) layout constants, from the Microsoft PE/COFF specification.
// These are file-format values, so they are the same on every host that writes the file.

#include <array>
#include <bin_arch/x86.hpp>
#include <cstdint>

namespace vysionc
{
    namespace linker
    {
        namespace windows
        {
            // Microsoft x64 calling convention: four register arguments and 32 bytes of shadow space.
            inline x64::CallingConvention Win64_Convention()
            {
                return x64::CallingConvention{32, {x64::Gpr::Rcx, x64::Gpr::Rdx, x64::Gpr::R8, x64::Gpr::R9}};
            }

            namespace magic
            {
                constexpr std::array<uint8_t, 2> kDosMz = {'M', 'Z'};
                constexpr std::array<uint8_t, 4> kPeSignature = {'P', 'E', 0, 0};
                constexpr uint16_t kPe32Plus = 0x20B;
            }

            namespace machine
            {
                constexpr uint16_t kAmd64 = 0x8664;
            }

            namespace file_characteristics
            {
                constexpr uint16_t kExecutable = 0x0002 | 0x0020;   // executable image, large address aware
                constexpr uint16_t kRelocsStripped = 0x0001;
                constexpr uint16_t kDll = 0x2000;
            }

            namespace subsystem
            {
                constexpr uint16_t kWindowsCui = 3;                 // console application
            }

            namespace dll_characteristics
            {
                constexpr uint16_t kNxCompat = 0x0100;              // data is not executable
            }

            namespace directory
            {
                constexpr uint32_t kExport = 0;
                constexpr uint32_t kImport = 1;
                constexpr uint32_t kIat = 12;
            }

            namespace section_flags
            {
                constexpr uint32_t kCntCode = 0x00000020;
                constexpr uint32_t kCntInitializedData = 0x00000040;
                constexpr uint32_t kMemExecute = 0x20000000;
                constexpr uint32_t kMemRead = 0x40000000;
                constexpr uint32_t kMemWrite = 0x80000000;

                constexpr uint32_t kCode = kCntCode | kMemExecute | kMemRead;
                constexpr uint32_t kReadOnly = kCntInitializedData | kMemRead;
                constexpr uint32_t kWritable = kCntInitializedData | kMemRead | kMemWrite;
            }

            namespace layout
            {
                constexpr uint32_t kDosHeaderSize = 0x40;          // size of the DOS header, without stub
                constexpr uint32_t kDosLfanewOffset = 0x3C;        // where e_lfanew lives
                constexpr uint32_t kSignatureSize = 4;
                constexpr uint32_t kFileHeaderSize = 20;
                constexpr uint32_t kOptionalHeaderSize = 240;      // PE32+, with 16 data directories
                constexpr uint32_t kSectionHeaderSize = 40;
                constexpr uint32_t kSectionNameSize = 8;
                constexpr uint32_t kDirectoryCount = 16;
                constexpr uint32_t kFirstSectionRva = 0x1000;
                constexpr uint32_t kSectionAlignment = 0x1000;
                constexpr uint32_t kFileAlignment = 0x200;
                constexpr uint64_t kImageBase = 0x140000000ull;
                constexpr uint64_t kDllImageBase = 0x180000000ull;
                constexpr uint32_t kImportDescriptorSize = 20;
                constexpr uint32_t kThunkSize = 8;                 // PE32+ entries are 64 bits
            }
        }
    }
}

#endif
