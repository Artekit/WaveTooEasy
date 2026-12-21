#pragma once

#include "FileSystem.hpp"
#include "Wav.hpp"
#include "WavHelpers.h"


#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <string>
#include <vector>

namespace sound
{

    class BeepGenerator
    {
    public:
        template <typename SF>
        struct Params
        {
            float freq_hz = 1'000.0F;
            std::uint32_t duration_ms = 100U;
            float amplitude = 0.6F;
            std::uint16_t nb_channels = 1U;
            using sample_format_t = SF;
        };

        template <wav::helpers::SampleFormat SF>
        [[nodiscard]] static std::vector<std::uint8_t> generate_wav(std::uint32_t sample_rate, const Params<SF>& params)
        {
            const auto nb_frames = frame_count(sample_rate, params.duration_ms);
            const auto fade_frames = std::min<std::uint32_t>(nb_frames / 2U, sample_rate / 200U); // 200 => 5ms

            const auto per_channel_amplitude = params.amplitude / static_cast<float>(params.nb_channels);

            const auto sample_fn = [=](std::uint32_t frame, std::uint16_t /*channel*/) -> float
            {
                const auto time = static_cast<float>(frame) / static_cast<float>(sample_rate);
                const auto tone = per_channel_amplitude * std::sin(2.0F * std::numbers::pi_v<float> * params.freq_hz * time);
                return tone * fade_multiplier(frame, nb_frames, fade_frames);
            };

            const auto format = wav::WavFormat<SF>{ .sample_rate = sample_rate, .nb_channels = params.nb_channels };

            return wav::WavGenerator::encode(format, nb_frames, sample_fn);
        }


        template <wav::helpers::SampleFormat SF>
        static bool
        create_beep_file(const fs::FileSystem& filesystem, const std::string& path, std::uint32_t sample_rate, const Params<SF>& params)
        {
            if (filesystem.file_exists(path))
            {
                return true;
            }

            return filesystem.write_file(path, generate_wav<SF>(sample_rate, params));
        }

    private:
        [[nodiscard]] static constexpr auto frame_count(std::uint32_t sample_rate, std::uint32_t duration_ms) -> std::size_t
        {
            return static_cast<std::size_t>(sample_rate * duration_ms) / std::size_t{ 1'000U };
        }

        [[nodiscard]] static constexpr auto
        fade_multiplier(std::uint32_t frame, std::uint32_t nb_frames, std::uint32_t fade_frames) -> float
        {
            if (fade_frames == 0U)
            {
                return 1.0F;
            }
            if (frame < fade_frames)
            {
                return static_cast<float>(frame) / static_cast<float>(fade_frames);
            }
            if (frame > nb_frames - fade_frames)
            {
                return static_cast<float>(nb_frames - frame) / static_cast<float>(fade_frames);
            }
            return 1.0F;
        }
    };

} // namespace sound