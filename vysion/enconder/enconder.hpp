#ifndef ENCODER_HPP
#define ENCODER_HPP

#include <cstdint>
#include <string>
#include <vector>

namespace vysion
{
    struct encoder_base
    {
    };
    struct NativeFunction
    {
        uint32_t id;
        std::string name;

        std::vector<uint8_t> code;

        uint32_t alignment = 1;
    };

    struct NativeData
    {
        uint32_t id;
        std::string name;

        std::vector<uint8_t> bytes;

        uint32_t alignment = 1;
    };

    enum class RelocationType : uint8_t
    {
        Absolute,
        Relative,
        RIPRelative
    };

    struct Relocation
    {
        uint32_t offset;
        uint32_t target_id;

        RelocationType type;
    };

    struct NativeModule
    {
        std::vector<NativeFunction> functions;
        std::vector<NativeData> data;
        std::vector<Relocation> relocations;
    };
}

#endif