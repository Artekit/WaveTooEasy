#pragma once


#include "WString.h"
#include "wiring.h"
#include <ArduinoJson.h>
#include <cstdint>


#undef min
#undef max

#include "BeepGenerator.hpp"
#include "FileSystem.hpp"
#include "HiHatManager.hpp"
#include "Player.h"
#include "PlayersManager.hpp"
#include "RawPlayer.h"
#include "SerialMIDI.hpp"
#include "config.hpp"
#include "reflect_json.hpp"


#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <string>
#include <string_view>


namespace serial
{
    constexpr auto baudrate = 115'200;
    constexpr auto timeout_us = uint32_t{ 10'000 };

} // namespace serial


namespace sound
{
    class Module
    {
    public:
        void init()
        {
            players.initialize(false);
            serial_midi.begin(serial::baudrate);

            fs::FileSystem sd_fs{ "/" };

            // const auto files = sd_dir.list_files();

            // for (const auto& file : files)
            // {
            //     print(file.c_str());
            // }


            if (!sd_fs.file_exists(config_file))
            {
                const config::Params default_config{};
                JsonDocument doc;

                if (reflect_json::write(default_config, doc.to<JsonVariant>()) && !doc.overflowed())
                {
                    std::vector<std::uint8_t> data(measureJson(doc));
                    serializeJson(doc, data.data(), data.size());

                    sd_fs.write_file(config_file, data);
                }
            }


            const auto result = sd_fs.read_file(config_file);
            if (result.ok)
            {
                JsonDocument doc;
                const auto err = deserializeJson(doc, result.data.data(), result.data.size());
                if (!err)
                {
                    config::Params parsed{}; // missing keys keep these defaults
                    if (reflect_json::read(doc.as<JsonVariantConst>(), parsed))
                    {
                        config = std::move(parsed);
                    }
                }
            }
        }

        void poll()
        {
            players.poll();
            const auto has_midi_data = serial_midi.poll();
            if (has_midi_data && serial_midi.is_control_change())
            {
                if (const auto cc_value = static_cast<std::uint32_t>(serial_midi.get_cc_value()); cc_value > 0)
                {
                    hi_hat_manager.update_pedal_position(cc_value);
                    // std::array<char, 8U> cc_str{};
                    // const auto result = std::to_chars(cc_str.begin(), cc_str.end(), cc_value);

                    // if (result.ec != std::errc{})
                    // {
                    //     return;
                    // }
                    // const auto ccstr = std::string{ cc_str.data(), result.ptr };
                    // serial_midi.println(String{ ccstr.c_str() });
                }
                return;
            }

            if (has_midi_data && serial_midi.is_note_on())
            {

                const auto now = millis();
                const auto note = serial_midi.get_note() == 26 ? hi_hat_manager.get_hihat_note() : serial_midi.get_note();
                const auto velocity = serial_midi.get_velocity();

                const auto velocity_layer =
                static_cast<std::uint32_t>(std::ceil(static_cast<float>(velocity) / velocity_layer_range));

                // {
                //     std::array<char, 8U> cc_str{};
                //     const auto result = std::to_chars(cc_str.begin(), cc_str.end(), velocity_layer);

                //     if (result.ec != std::errc{})
                //     {
                //         return;
                //     }
                //     const auto ccstr = std::string{ cc_str.data(), result.ptr };
                //     serial_midi.println(String{ ccstr.c_str() });
                // }

                const auto player_id = player_manager.insert_note(note, velocity, true);
                Player* player = players.get(player_id);


                const auto volume = std::clamp(static_cast<float>(velocity) / max_velocity_float, 0.0F, 1.0F);

                player->setVolume(volume * master_volume);

                std::array<char, 4U> note_str_buffer{};
                std::to_chars(note_str_buffer.begin(), note_str_buffer.end(), int{ note });

                const auto note_str = std::string_view{ note_str_buffer.data() };

                std::array<char, 4U> vel_layer_str_buf{};
                std::to_chars(vel_layer_str_buf.begin(), vel_layer_str_buf.end(), velocity_layer);

                const auto vel_layer_str = std::string_view{ vel_layer_str_buf.data() };

                std::string file_name;
                file_name.reserve(kit_folder.size() + 1 + note_str.size() + 1 + vel_layer_str.size() + wav_extension.size());
                file_name.append("/").append(kit_folder).append("/").append(note_str).append("-").append(vel_layer_str).append(wav_extension);

                // serial_midi.println(String{ file_name.c_str() });

                player->stop();
                player->play(file_name.c_str(), PlayMode::PlayModeNormal, note);

                player_manager.set_duration(player_id, player->get_duration());

                return;
            }
        }

        void generate_beep(std::uint32_t sample_rate) const
        {
            const auto filesystem = fs::FileSystem{ "/" };
            const auto params =
            BeepGenerator::Params<std::int16_t>{ .freq_hz = 1'000, .duration_ms = 100, .amplitude = .3, .nb_channels = 1 };
            BeepGenerator::create_beep_file(filesystem, config.beep_path, sample_rate, params);
        }

        void play_beep()
        {
            // Don't play beep is config is in quiet mode
            if (config::is_quiet(config))
            {
                return;
            }

            Player* player = players.get(beep_player_index);
            if (player == nullptr)
            {
                return;
            }

            print(config.beep_path.c_str());
            player->stop();
            player->setVolume(master_volume);
            player->play(config.beep_path.c_str(), PlayMode::PlayModeNormal);
        }

        void set_volume(float volume) noexcept
        {
            master_volume = volume;
        }

        void set_kit(const std::string& name)
        {
            kit_folder = name;
        }

        void set_nb_velocity_layers(std::uint32_t nb_velocity_layers)
        {
            velocity_layer_range = max_velocity_float / static_cast<float>(nb_velocity_layers);
        }

        [[nodiscard]] auto serial_poll() -> bool
        {
            return serial_midi.poll();
        }

        template <typename T>
        void print(const T& value)
        {
            serial_midi.println(String{ value });
        }

    private:
        static constexpr auto wav_extension = std::string_view{ ".wav\0" };
        static constexpr auto max_velocity_float = 127.F;
        static constexpr const char* config_file = "config.json";
        static constexpr auto beep_player_index = PlayersPool::getMaxPlayers() - 1;

        PlayersPool players = PlayersPool::getInstance();
        midi::serial serial_midi;
        proc::PlayerManager<beep_player_index> player_manager{ &millis };
        proc::HiHatManager hi_hat_manager;
        float master_volume = 1.F;
        float velocity_layer_range = max_velocity_float / 1.F;
        std::string kit_folder;
        config::Params config{};
    };

} // namespace sound