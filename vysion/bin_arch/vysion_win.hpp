#ifndef BIN_ARCH_VYSION_WIN_HPP
#define BIN_ARCH_VYSION_WIN_HPP

#include <bin_arch/x86.hpp>
#include <cstdint>

namespace vysionc
{
    namespace linker
    {
        namespace windows
        {
            // Layout of the PE32+ image produced for Windows x86-64.
            namespace layout
            {
                constexpr uint64_t kImageBase = 0x140000000ULL;
                constexpr uint32_t kSectionAlignment = 0x1000;
                constexpr uint32_t kFileAlignment = 0x200;
                constexpr uint32_t kFirstSectionRva = 0x1000;

                constexpr uint32_t kDosHeaderSize = 0x40;
                constexpr uint32_t kDosLfanewOffset = 0x3C;
                constexpr uint32_t kSignatureSize = 4;
                constexpr uint32_t kFileHeaderSize = 20;
                constexpr uint32_t kOptionalHeaderSize = 240;
                constexpr uint32_t kSectionHeaderSize = 40;
                constexpr uint32_t kSectionNameSize = 8;
                constexpr uint32_t kDirectoryCount = 16;
                constexpr uint32_t kImportDescriptorSize = 20;
                constexpr uint32_t kThunkSize = 8;
            }

            namespace magic
            {
                constexpr uint8_t kDosMz[2] = {'M', 'Z'};
                constexpr uint8_t kPeSignature[4] = {'P', 'E', 0, 0};
                constexpr uint16_t kPe32Plus = 0x020B;
            }

            namespace machine
            {
                constexpr uint16_t kAmd64 = 0x8664;
            }

            namespace file_characteristics
            {
                constexpr uint16_t kRelocsStripped = 0x0001;
                constexpr uint16_t kExecutableImage = 0x0002;
                constexpr uint16_t kLargeAddressAware = 0x0020;
                constexpr uint16_t kExecutable = kRelocsStripped | kExecutableImage | kLargeAddressAware;
            }

            namespace subsystem
            {
                constexpr uint16_t kWindowsCui = 3;
            }

            namespace dll_characteristics
            {
                constexpr uint16_t kNxCompat = 0x0100;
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

            namespace directory
            {
                constexpr uint32_t kImport = 1;
                constexpr uint32_t kIat = 12;
            }

            // Win64 ABI: integer arguments in rcx, rdx, r8 and r9, plus 32 bytes of shadow space.
            inline x64::CallingConvention Win64_Convention()
            {
                x64::CallingConvention convention;
                convention.arguments = {x64::Gpr::Rcx, x64::Gpr::Rdx, x64::Gpr::R8, x64::Gpr::R9};
                convention.shadow_space = 32;
                return convention;
            }
        }
    }
}

#endif
