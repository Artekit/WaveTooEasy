/***************************************************************************
 * Artekit Wavetooeasy
 * https://www.artekit.eu/products/devboards/wavetooeasy
 *
 * Written by Ivan Meleca
 * Copyright (c) 2021 Artekit Labs
 * https://www.artekit.eu
 *
 * Modified by Jeremy Oden
 * Copyright (c) 2025 Ronna Technologies
 * https://ronnatech.com
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 ***************************************************************************/

#define ARDUINOJSON_ENABLE_PROGMEM 0

#include "WString.h"

#include "include/Button.hpp"
#include "include/FileSystem.hpp"
#include "include/Led.h"
#include "include/SoundModule.hpp"
#include "include/config.hpp"

#include "variant.h"
#include "wiring.h"
#include "wiring_analog.h"
#include "wiring_constants.h"
#include "wiring_digital.h"

#include "include/JsonSerialization.hpp"
#include <ArduinoJson.h>

#undef min
#undef max


#include <algorithm>
#include <cstdint>
#include <vector>


namespace
{

    // Constants
    constexpr auto nb_sensors = 10U;
    constexpr auto t_125ms = 125;
    constexpr auto t_250ms = 250;
    constexpr auto t_500ms = 500;
    constexpr auto t_1000ms = 1'000;

    constexpr auto volume_change_threshold = 32;
    constexpr auto default_volume = 0.5F;
    constexpr auto volume_step = 0.05F;

    // Configuration
    const std::uint32_t sample_rate = 44'100;
    const bool disable_leds = false;

    // LEDs
    BoardLed led1(LED1);
    BoardLed led2(LED2);
    // BoardLed led3(A11);


    IO::Button top_button{ CHANNEL4 };
    IO::Button bottom_button{ CHANNEL3 };

    sound::Module module;

    void pollAudioActivityLED()
    {
        static bool playing = false;

        if (disable_leds)
        {
            return;
        }

        if (Audio.isPlaying() && !playing)
        {
            playing = true;
            led1.stopBlink();
            led1.blink(t_250ms, t_125ms);
        }
        else if (!Audio.isPlaying() && playing)
        {
            playing = false;
            led1.stopBlink();
            led1.blink(t_1000ms, t_500ms);
        }
    }

    float prev_volume = default_volume;
    std::string current_kit = "1";
    float volume = default_volume;
    config::Params config_params{};
    constexpr const char* config_file = "config.json";

} // namespace


void setup()
{


    // Configure LEDs
    led1.initialize();
    led2.initialize();

    if (!disable_leds)
    {
        led2.setOn();
        led1.blink(t_1000ms, t_500ms);
    }

    Audio.begin(sample_rate);

    delay(t_1000ms);
    delay(t_1000ms);

    for (std::size_t i = 0; i < nb_sensors; ++i)
    {
        delay(10);
    }


    fs::FileSystem sd_fs{ "/" };
    // const auto files = sd_dir.list_files();

    // for (const auto& file : files)
    // {
    //     module.print(file.c_str());
    // }

    pinMode(A10, INPUT_ANALOG);
    pinMode(CHANNEL3, INPUT);
    pinMode(CHANNEL4, INPUT);


    const auto result = sd_fs.read_file(config_file);
    if (result.ok)
    {
        JsonDocument doc;
        const auto err = deserializeJson(doc, result.data.data(), result.data.size());
        if (!err)
        {
            config_params = fromJson<config::Params>(doc.as<JsonObjectConst>());
        }
    }


    module.init(config_params.beep_path);
    module.set_kit(current_kit);
    module.set_nb_velocity_layers(5U);
    module.set_volume(1.);
    module.generate_beep(sample_rate);
}


void loop()
{
    const auto now = micros();
    const auto adc_value = static_cast<int>(analogRead(A10));

    top_button.poll(now);
    bottom_button.poll(now);

    if (top_button.pressed())
    {
        // current_kit = current_kit == "1" ? "2" : "1";
        // module.set_kit(current_kit);
        // module.print(String{ "changed state" });
        volume = std::clamp(volume + volume_step, 0.F, 1.F);
        module.print(String{ "Volume [+] = " });
        module.print(String{ volume });
        module.set_volume(volume);
        module.play_beep();

        // JsonDocument doc;
        // JsonObject obj = doc.to<JsonObject>();
        // toJson(config_params, obj);
        // String str;
        // serializeJson(doc, str);
        // module.print(str);
    }

    if (bottom_button.pressed())
    {
        volume = std::clamp(volume - volume_step, 0.F, 1.F);
        module.print(String{ "Volume [-] = " });
        module.print(String{ volume });
        module.set_volume(volume);
        module.play_beep();
    }

    volume = std::clamp(static_cast<float>(adc_value) / 4096.F, 0.F, 1.F);

    if (abs(volume - prev_volume) > .01)
    {

        prev_volume = volume;
        module.set_volume(volume);
        module.print(String{ "Volume = " });
        module.print(String{ volume });
        // prev_adc_value = adc_value;
    }

    pollAudioActivityLED();
    module.poll();
}
