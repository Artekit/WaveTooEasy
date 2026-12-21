#pragma once

#include <concepts>
#include <cstdint>

namespace wav::helpers
{
    template <typename T, typename... Ts>
    concept one_of = (std::same_as<T, Ts> || ...);

    template <typename T>
    concept SampleFormat = one_of<T, std::uint8_t, std::int16_t, std::int32_t, float>;

} // namespace wav::helpers