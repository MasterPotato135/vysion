#include <array>
#include <algorithm>
#include <cstdint>
#include <bin_arch/vysion_win.hpp>
#include <linker/os/windows/pe_writer.hpp>
#include <string>

namespace vysionc
{
    namespace linker
    {
        namespace windows
        {
            namespace
            {

                uint32_t Align(uint32_t value, uint32_t alignment)
                {
                    return (value + alignment - 1) / alignment * alignment;
                }

                void Put(std::vector<uint8_t>& out, uint64_t value, uint32_t size)
                {
                    for (uint32_t i = 0; i < size; ++i)
                    {
                        out.push_back(static_cast<uint8_t>((value >> (8 * i)) & 0xFF));
                    }
                }

                void Store(std::vector<uint8_t>& bytes, uint32_t position, uint64_t value, uint32_t size)
                {
                    for (uint32_t i = 0; i < size; ++i)
                    {
                        bytes[position + i] = static_cast<uint8_t>((value >> (8 * i)) & 0xFF);
                    }
                }

                struct Section
                {
                    std::string name;
                    std::vector<uint8_t> bytes;
                    uint32_t characteristics = 0;
                    uint32_t rva = 0;
                    uint32_t virtual_size = 0;
                    uint32_t raw_pointer = 0;
                    uint32_t raw_size = 0;
                };

                struct ImportLayout
                {
                    std::vector<uint8_t> bytes;
                    std::vector<uint32_t> slot_rva;
                    uint32_t descriptor_rva = 0;
                    uint32_t descriptor_size = 0;
                    uint32_t iat_rva = 0;
                    uint32_t iat_size = 0;
                };

                struct ExportLayout
                {
                    std::vector<uint8_t> bytes;
                    uint32_t rva = 0;
                    uint32_t size = 0;
                };

                bool Build_Exports(const std::vector<PeExport>& source, const std::string& dll_name,
                                   uint32_t base, uint32_t code_rva, uint32_t code_size,
                                   uint32_t data_rva, uint32_t data_size, ExportLayout& out,
                                   bytegen::GenDiagnostics& diagnostics)
                {
                    std::vector<PeExport> exports = source;
                    std::sort(exports.begin(), exports.end(), [](const PeExport& a, const PeExport& b)
                    {
                        return a.name < b.name;
                    });
                    for(size_t i = 1; i < exports.size(); ++i)
                    {
                        if(exports[i - 1].name == exports[i].name)
                        {
                            diagnostics.Error("nome de exportação duplicado: " + exports[i].name);
                            return false;
                        }
                    }

                    const uint32_t count = static_cast<uint32_t>(exports.size());
                    const uint32_t functions = 40;
                    const uint32_t names = functions + count * 4;
                    const uint32_t ordinals = names + count * 4;
                    uint32_t strings = ordinals + count * 2;
                    out.bytes.assign(strings, 0);
                    auto append_text = [&](const std::string& text)
                    {
                        const uint32_t offset = static_cast<uint32_t>(out.bytes.size());
                        out.bytes.insert(out.bytes.end(), text.begin(), text.end());
                        out.bytes.push_back(0);
                        return offset;
                    };
                    const uint32_t dll_name_offset = append_text(dll_name);
                    std::vector<uint32_t> name_offsets;
                    name_offsets.reserve(count);
                    for(const PeExport& item : exports) name_offsets.push_back(append_text(item.name));

                    auto put_at = [&](uint32_t at, uint64_t value, uint32_t size)
                    {
                        for(uint32_t i = 0; i < size; ++i)
                            out.bytes[at + i] = static_cast<uint8_t>((value >> (8 * i)) & 0xFF);
                    };
                    put_at(12, base + dll_name_offset, 4);
                    put_at(16, 1, 4);
                    put_at(20, count, 4);
                    put_at(24, count, 4);
                    put_at(28, base + functions, 4);
                    put_at(32, base + names, 4);
                    put_at(36, base + ordinals, 4);
                    for(uint32_t i = 0; i < count; ++i)
                    {
                        const PeExport& item = exports[i];
                        uint32_t target = 0;
                        if(item.section == bytegen::SectionKind::Code)
                        {
                            if(item.offset >= code_size)
                            {
                                diagnostics.Error("offset de função exportada fora do código: " + item.name);
                                return false;
                            }
                            target = code_rva + item.offset;
                        }
                        else if(item.section == bytegen::SectionKind::Data)
                        {
                            if(data_rva == 0 || item.offset >= data_size)
                            {
                                diagnostics.Error("offset de variável exportada fora dos dados: " + item.name);
                                return false;
                            }
                            target = data_rva + item.offset;
                        }
                        put_at(functions + i * 4, target, 4);
                        put_at(names + i * 4, base + name_offsets[i], 4);
                        put_at(ordinals + i * 2, i, 2);
                    }
                    out.rva = base;
                    out.size = static_cast<uint32_t>(out.bytes.size());
                    return true;
                }

                // Builds the import directory for the given base RVA. Functions are grouped by library,
                // in order of first use. All IATs are contiguous, so the IAT directory is one range.
                void Build_Imports(const ImportTable& imports, uint32_t base, ImportLayout& out)
                {
                    const std::vector<ImportEntry>& entries = imports.Entries();

                    std::vector<std::string> libraries;
                    std::vector<std::vector<uint32_t>> members;
                    for (uint32_t slot = 0; slot < entries.size(); ++slot)
                    {
                        size_t library = 0;
                        while (library < libraries.size() && libraries[library] != entries[slot].library)
                        {
                            ++library;
                        }
                        if (library == libraries.size())
                        {
                            libraries.push_back(entries[slot].library);
                            members.emplace_back();
                        }
                        members[library].push_back(slot);
                    }

                    const size_t count = libraries.size();
                    uint32_t cursor = Align(static_cast<uint32_t>((count + 1) * layout::kImportDescriptorSize), 8);

                    std::vector<uint32_t> iat_offset(count);
                    std::vector<uint32_t> ilt_offset(count);
                    std::vector<uint32_t> name_offset(count);
                    std::vector<uint32_t> hint_offset(entries.size());

                    const uint32_t iat_begin = cursor;
                    for (size_t k = 0; k < count; ++k)
                    {
                        iat_offset[k] = cursor;
                        cursor += static_cast<uint32_t>(layout::kThunkSize * (members[k].size() + 1));
                    }
                    const uint32_t iat_size = cursor - iat_begin;

                    for (size_t k = 0; k < count; ++k)
                    {
                        ilt_offset[k] = cursor;
                        cursor += static_cast<uint32_t>(layout::kThunkSize * (members[k].size() + 1));
                    }

                    for (size_t k = 0; k < count; ++k)
                    {
                        for (uint32_t slot : members[k])
                        {
                            hint_offset[slot] = cursor;
                            cursor += Align(static_cast<uint32_t>(2 + entries[slot].function.size() + 1), 2);
                        }
                    }

                    for (size_t k = 0; k < count; ++k)
                    {
                        name_offset[k] = cursor;
                        cursor += static_cast<uint32_t>(libraries[k].size() + 1);
                    }

                    out.bytes.assign(cursor, 0);
                    out.slot_rva.assign(entries.size(), 0);
                    out.descriptor_rva = base;
                    out.descriptor_size = static_cast<uint32_t>((count + 1) * layout::kImportDescriptorSize);
                    out.iat_rva = base + iat_begin;
                    out.iat_size = iat_size;

                    for (size_t k = 0; k < count; ++k)
                    {
                        uint32_t descriptor = static_cast<uint32_t>(k * layout::kImportDescriptorSize);
                        Store(out.bytes, descriptor + 0, base + ilt_offset[k], 4);
                        Store(out.bytes, descriptor + 12, base + name_offset[k], 4);
                        Store(out.bytes, descriptor + 16, base + iat_offset[k], 4);

                        for (size_t j = 0; j < members[k].size(); ++j)
                        {
                            uint32_t slot = members[k][j];
                            uint64_t value = base + hint_offset[slot];
                            Store(out.bytes, ilt_offset[k] + static_cast<uint32_t>(8 * j), value, 8);
                            Store(out.bytes, iat_offset[k] + static_cast<uint32_t>(8 * j), value, 8);
                            out.slot_rva[slot] = base + iat_offset[k] + static_cast<uint32_t>(8 * j);

                            // Hint is zero, followed by the function name.
                            const std::string& function = entries[slot].function;
                            for (size_t c = 0; c < function.size(); ++c)
                            {
                                out.bytes[hint_offset[slot] + 2 + c] = static_cast<uint8_t>(function[c]);
                            }
                        }

                        const std::string& library = libraries[k];
                        for (size_t c = 0; c < library.size(); ++c)
                        {
                            out.bytes[name_offset[k] + c] = static_cast<uint8_t>(library[c]);
                        }
                    }
                }
            }

            bool Write_Pe(const PeInput& input, std::vector<uint8_t>& out, bytegen::GenDiagnostics& diagnostics)
            {
                if (input.code.bytes.empty())
                {
                    diagnostics.Error("código vazio: nada a gravar no executável");
                    return false;
                }
                if(input.is_dll && input.exports.empty())
                {
                    diagnostics.Error("a DLL precisa exportar pelo menos um símbolo");
                    return false;
                }

                std::vector<Section> sections;
                std::array<int, bytegen::kSectionCount> index_of;
                index_of.fill(-1);

                auto add = [&](bytegen::SectionKind kind, const char* name, const std::vector<uint8_t>& bytes,
                               uint32_t characteristics)
                {
                    index_of[static_cast<size_t>(kind)] = static_cast<int>(sections.size());
                    Section section;
                    section.name = name;
                    section.bytes = bytes;
                    section.characteristics = characteristics;
                    sections.push_back(section);
                };

                add(bytegen::SectionKind::Code, ".text", input.code.bytes, section_flags::kCode);
                if (!input.read_only.empty())
                {
                    add(bytegen::SectionKind::ReadOnly, ".rdata", input.read_only, section_flags::kReadOnly);
                }
                if (!input.data.empty())
                {
                    add(bytegen::SectionKind::Data, ".data", input.data, section_flags::kWritable);
                }

                uint32_t cursor = layout::kFirstSectionRva;
                for (Section& section : sections)
                {
                    section.rva = cursor;
                    section.virtual_size = static_cast<uint32_t>(section.bytes.size());
                    cursor = Align(cursor + section.virtual_size, layout::kSectionAlignment);
                }

                ImportLayout imports;
                if (!input.imports.Entries().empty())
                {
                    Build_Imports(input.imports, cursor, imports);
                    Section idata;
                    idata.name = ".idata";
                    idata.bytes = imports.bytes;
                    idata.characteristics = section_flags::kWritable;
                    idata.rva = cursor;
                    idata.virtual_size = static_cast<uint32_t>(imports.bytes.size());
                    sections.push_back(idata);
                    cursor = Align(cursor + idata.virtual_size, layout::kSectionAlignment);
                }

                ExportLayout exports;
                if(input.is_dll)
                {
                    const uint32_t code_rva = sections[0].rva;
                    const int data_index = index_of[static_cast<size_t>(bytegen::SectionKind::Data)];
                    const uint32_t data_rva = data_index < 0 ? 0 : sections[static_cast<size_t>(data_index)].rva;
                    const uint32_t data_size = data_index < 0 ? 0 : sections[static_cast<size_t>(data_index)].virtual_size;
                    if(!Build_Exports(input.exports, input.dll_name, cursor, code_rva,
                                      static_cast<uint32_t>(input.code.bytes.size()), data_rva, data_size,
                                      exports, diagnostics))
                    {
                        return false;
                    }
                    Section edata;
                    edata.name = ".edata";
                    edata.bytes = exports.bytes;
                    edata.characteristics = section_flags::kReadOnly;
                    edata.rva = cursor;
                    edata.virtual_size = static_cast<uint32_t>(edata.bytes.size());
                    sections.push_back(edata);
                    cursor = Align(cursor + edata.virtual_size, layout::kSectionAlignment);
                }

                // Every reference is rip-relative: displacement = target - end of the instruction.
                Section& text = sections[0];
                for (const x64::Reference& reference : input.code.references)
                {
                    uint32_t target = 0;
                    if (reference.kind == x64::ReferenceKind::Import)
                    {
                        if (reference.index >= imports.slot_rva.size())
                        {
                            diagnostics.Error("referência a importação inexistente");
                            return false;
                        }
                        target = imports.slot_rva[reference.index];
                    }
                    else
                    {
                        if (reference.index >= index_of.size() || index_of[reference.index] < 0)
                        {
                            diagnostics.Error("referência a seção ausente no executável");
                            return false;
                        }
                        target = sections[static_cast<size_t>(index_of[reference.index])].rva + reference.addend;
                    }

                    int64_t displacement = static_cast<int64_t>(target) -
                                           (static_cast<int64_t>(text.rva) + reference.position + 4);
                    if (displacement < INT32_MIN || displacement > INT32_MAX)
                    {
                        diagnostics.Error("deslocamento relativo fora do intervalo de 32 bits");
                        return false;
                    }
                    Store(text.bytes, reference.position, static_cast<uint64_t>(displacement), 4);
                }

                uint32_t headers_size = Align(layout::kDosHeaderSize + layout::kSignatureSize + layout::kFileHeaderSize +
                                                  layout::kOptionalHeaderSize +
                                                  layout::kSectionHeaderSize * static_cast<uint32_t>(sections.size()),
                                              layout::kFileAlignment);
                uint32_t raw = headers_size;
                for (Section& section : sections)
                {
                    section.raw_size = Align(static_cast<uint32_t>(section.bytes.size()), layout::kFileAlignment);
                    section.raw_pointer = raw;
                    raw += section.raw_size;
                }

                uint32_t size_of_code = 0;
                uint32_t size_of_initialized = 0;
                for (const Section& section : sections)
                {
                    if (section.characteristics & section_flags::kCntCode)
                    {
                        size_of_code += section.raw_size;
                    }
                    else
                    {
                        size_of_initialized += section.raw_size;
                    }
                }

                const Section& last = sections.back();
                uint32_t size_of_image = Align(last.rva + last.virtual_size, layout::kSectionAlignment);
                uint32_t entry_rva = input.is_dll ? 0 : text.rva + input.code.entry;

                std::vector<uint8_t> header;
                header.reserve(headers_size);

                // DOS header without stub: e_lfanew points right after it.
                for (uint8_t c : magic::kDosMz)
                {
                    header.push_back(c);
                }
                header.resize(layout::kDosLfanewOffset, 0);
                Put(header, layout::kDosHeaderSize, 4);

                for (uint8_t c : magic::kPeSignature)
                {
                    header.push_back(c);
                }

                Put(header, machine::kAmd64, 2);
                Put(header, sections.size(), 2);
                Put(header, 0, 4); // time date stamp
                Put(header, 0, 4); // symbol table
                Put(header, 0, 4); // symbol count
                Put(header, layout::kOptionalHeaderSize, 2);
                Put(header, file_characteristics::kExecutable |
                                (input.is_dll ? file_characteristics::kDll | file_characteristics::kRelocsStripped : 0),
                    2);

                Put(header, magic::kPe32Plus, 2);
                Put(header, 1, 1); // linker major
                Put(header, 0, 1); // linker minor
                Put(header, size_of_code, 4);
                Put(header, size_of_initialized, 4);
                Put(header, 0, 4); // uninitialized data
                Put(header, entry_rva, 4);
                Put(header, text.rva, 4); // base of code
                Put(header, input.is_dll ? layout::kDllImageBase : layout::kImageBase, 8);
                Put(header, layout::kSectionAlignment, 4);
                Put(header, layout::kFileAlignment, 4);
                Put(header, 6, 2); // OS version
                Put(header, 0, 2);
                Put(header, 0, 2); // image version
                Put(header, 0, 2);
                Put(header, 6, 2); // subsystem version
                Put(header, 0, 2);
                Put(header, 0, 4); // win32 version value
                Put(header, size_of_image, 4);
                Put(header, headers_size, 4);
                Put(header, 0, 4); // checksum
                Put(header, subsystem::kWindowsCui, 2);
                Put(header, dll_characteristics::kNxCompat, 2);
                Put(header, 0x100000, 8); // stack reserve
                Put(header, 0x1000, 8);   // stack commit
                Put(header, 0x100000, 8); // heap reserve
                Put(header, 0x1000, 8);   // heap commit
                Put(header, 0, 4);        // loader flags
                Put(header, layout::kDirectoryCount, 4);

                for (uint32_t directory = 0; directory < layout::kDirectoryCount; ++directory)
                {
                    uint32_t rva = 0;
                    uint32_t size = 0;
                    if (directory == directory::kImport)
                    {
                        rva = imports.descriptor_rva;
                        size = imports.descriptor_size;
                    }
                    else if (directory == directory::kIat)
                    {
                        rva = imports.iat_rva;
                        size = imports.iat_size;
                    }
                    else if(directory == directory::kExport && input.is_dll)
                    {
                        rva = exports.rva;
                        size = exports.size;
                    }
                    Put(header, rva, 4);
                    Put(header, size, 4);
                }

                for (const Section& section : sections)
                {
                    for (size_t i = 0; i < layout::kSectionNameSize; ++i)
                    {
                        header.push_back(i < section.name.size() ? static_cast<uint8_t>(section.name[i]) : 0);
                    }
                    Put(header, section.virtual_size, 4);
                    Put(header, section.rva, 4);
                    Put(header, section.raw_size, 4);
                    Put(header, section.raw_pointer, 4);
                    Put(header, 0, 4); // relocations
                    Put(header, 0, 4); // line numbers
                    Put(header, 0, 2);
                    Put(header, 0, 2);
                    Put(header, section.characteristics, 4);
                }

                header.resize(headers_size, 0);
                out = header;
                for (const Section& section : sections)
                {
                    out.insert(out.end(), section.bytes.begin(), section.bytes.end());
                    out.resize(section.raw_pointer + section.raw_size, 0);
                }
                return true;
            }
        }
    }
}
