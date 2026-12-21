#pragma once

#include "WavHelpers.h"

#include <algorithm>
#include <concepts>
#include <cstdint>
#include <limits>
#include <string_view>
#include <vector>

namespace wav
{

    template <typename Format>
        requires helpers::SampleFormat<Format>
    struct WavFormat
    {
        std::uint32_t sample_rate{};
        std::uint16_t nb_channels = 1U;
        using sample_format_t = Format;
    };

    template <typename Fn>
    concept SampleGenerator = std::invocable<Fn, std::uint32_t, std::uint16_t> &&
    std::convertible_to<std::invoke_result_t<Fn, std::uint32_t, std::uint16_t>, float>;


    class WavGenerator
    {
    public:
        template <helpers::SampleFormat SF, SampleGenerator Fn>
        [[nodiscard]] static std::vector<std::uint8_t> encode(const WavFormat<SF>& format, std::uint32_t nb_frames, Fn sample_fn)
        {
            const auto bytes_per_sample = sizeof(SF);
            const auto data_bytes = nb_frames * static_cast<std::uint32_t>(format.nb_channels) * bytes_per_sample;

            std::vector<std::uint8_t> buffer;
            buffer.reserve(header_size<SF>() + data_bytes);

            append_header(buffer, format, nb_frames, data_bytes);

            for (std::uint32_t frame = 0; frame < nb_frames; ++frame)
            {
                for (std::uint16_t channel = 0; channel < format.nb_channels; ++channel)
                {
                    const auto normalized = std::clamp(static_cast<float>(sample_fn(frame, channel)), -1.0F, 1.0F);
                    append_sample<SF>(buffer, normalized);
                }
            }

            return buffer;
        }

    private:
        template <helpers::SampleFormat SF>
        [[nodiscard]] static constexpr std::uint16_t audio_format_code()
        {
            if constexpr (std::is_same_v<SF, float>)
            {
                return 3U;
            }
            else
            {
                return 1U;
            }
        }


        template <helpers::SampleFormat SF>
        [[nodiscard]] static constexpr std::size_t header_size()
        {
            constexpr std::size_t base_header_size = 44U;
            return base_header_size;
        }

        static void put_tag(std::vector<std::uint8_t>& buffer, std::string_view tag)
        {
            for (const char chr : tag)
            {
                buffer.push_back(static_cast<std::uint8_t>(chr));
            }
        }


        template <std::unsigned_integral T>
        static void put_le(std::vector<std::uint8_t>& buffer, T value)
        {
            auto bytes = std::bit_cast<std::array<std::uint8_t, sizeof(T)>>(value);

            if constexpr (std::endian::native == std::endian::big)
            {
                std::reverse(bytes.begin(), bytes.end());
            }

            buffer.insert(buffer.end(), bytes.begin(), bytes.end());
        }

        template <helpers::SampleFormat SF>
        static void
        append_header(std::vector<std::uint8_t>& buffer, const WavFormat<SF>& format, std::uint32_t nb_frames, std::uint32_t data_bytes)
        {
            const auto bytes_per_sample = sizeof(SF);
            const auto bits_per_sample = static_cast<std::uint16_t>(bytes_per_sample * std::numeric_limits<std::uint8_t>::digits);
            const std::uint32_t byte_rate = format.sample_rate * format.nb_channels * bytes_per_sample;
            const auto block_align = static_cast<std::uint16_t>(format.nb_channels * bytes_per_sample);
            const std::uint32_t riff_size = 36U + data_bytes;

            put_tag(buffer, "RIFF");
            put_le<std::uint32_t>(buffer, riff_size);
            put_tag(buffer, "WAVE");

            put_tag(buffer, "fmt ");
            put_le<std::uint32_t>(buffer, 16U); // fmt chunk size
            put_le<std::uint16_t>(buffer, audio_format_code<SF>());
            put_le<std::uint16_t>(buffer, format.nb_channels);
            put_le<std::uint32_t>(buffer, format.sample_rate);
            put_le<std::uint32_t>(buffer, byte_rate);
            put_le<std::uint16_t>(buffer, block_align);
            put_le<std::uint16_t>(buffer, bits_per_sample);


            put_tag(buffer, "data");
            put_le<std::uint32_t>(buffer, data_bytes);
        }

        template <std::integral I>
        static constexpr auto max_as_float() -> float
        {
            return static_cast<float>(std::numeric_limits<I>::max());
        }

        template <helpers::SampleFormat SF>
        static void append_sample(std::vector<std::uint8_t>& buffer, float normalized)
        {
            if constexpr (std::is_same_v<SF, std::uint8_t>)
            {
                const auto value = static_cast<std::uint8_t>(((normalized * 0.5F) + 0.5F) * max_as_float<SF>());
                buffer.push_back(value);
                return;
            }
            else if constexpr (std::is_same_v<SF, std::int16_t>)
            {
                const auto value = static_cast<std::int16_t>(normalized * max_as_float<SF>());
                put_le<std::uint16_t>(buffer, static_cast<std::uint16_t>(value));
                return;
            }
            else if constexpr (std::is_same_v<SF, std::int32_t>)
            {

                const auto value = static_cast<std::int32_t>(normalized * max_as_float<SF>());
                put_le<std::uint32_t>(buffer, static_cast<std::uint32_t>(value));
                return;
            }
            else if constexpr (std::is_same_v<SF, float>)
            {

                const auto value = static_cast<std::int32_t>(normalized * max_as_float<std::int32_t>());
                put_le<std::uint32_t>(buffer, static_cast<std::uint32_t>(value));
                return;
            }
        }
    };
} // namespace wav