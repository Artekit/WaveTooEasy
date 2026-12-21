#pragma once

#include <cstdint>
#include <string>

namespace config
{

    static constexpr auto default_beep_volume = 0.25F;

    enum class Mode : std::uint8_t
    {
        Default,
        Extended,
    };

    struct Params
    {
        Mode mode{ Mode::Default };
        std::string beep_path{ "/beep.wav" };
        float beep_volume = default_beep_volume;
    };
} // namespace config