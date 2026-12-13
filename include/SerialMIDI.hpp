#pragma once

#include <variant.h>

#include <cstdint>

namespace midi
{
    class serial
    {
    public:
        void begin(std::uint32_t baudrate)
        {
            uart->setTimeout(0);
            uart->begin(baudrate, UARTClass::Mode_8N1);
        }

        [[nodiscard]] auto poll() -> bool
        {
            while (uart->available() > 0)
            {
                const int input = uart->read();
                if (input >= 0 && parse(static_cast<std::uint8_t>(input)))
                {
                    return true;
                }
            }
            return false;
        }

        [[nodiscard]] auto is_note_on() const noexcept -> bool
        {
            return type == message_type::note_on;
        }

        [[nodiscard]] auto is_note_off() const noexcept -> bool
        {
            return type == message_type::note_off;
        }

        [[nodiscard]] auto is_control_change() const noexcept -> bool
        {
            return type == message_type::control_change;
        }

        [[nodiscard]] auto get_channel() const noexcept -> std::uint8_t
        {
            return channel;
        }

        [[nodiscard]] auto get_note() const noexcept -> std::uint8_t
        {
            return data1;
        }

        [[nodiscard]] auto get_velocity() const noexcept -> std::uint8_t
        {
            return data2;
        }

        [[nodiscard]] auto get_cc_number() const noexcept -> std::uint8_t
        {
            return data1;
        }

        [[nodiscard]] auto get_cc_value() const noexcept -> std::uint8_t
        {
            return data2;
        }

        void println(const String& str)
        {
            uart->println(str);
        }

    private:
        enum class message_type : std::uint8_t
        {
            none,
            note_off,
            note_on,
            control_change,
        };


        auto parse(std::uint8_t byte) noexcept -> bool
        {

            if (byte >= realtime_start)
            {
                return false;
            }

            if ((byte & status_bit) != 0)
            {
                const auto kind = static_cast<std::uint8_t>(byte & upper_nibble_mask);
                const bool allowed = kind == note_off_status || kind == note_on_status || kind == control_change_status;

                running_status = allowed ? byte : std::uint8_t{ 0 };
                count = 0;
                return false;
            }

            // Data byte of a message we don't care about
            if (running_status == 0)
            {
                return false;
            }

            if (count == 0)
            {
                first_data = byte;
                count = 1;
                return false;
            }

            // Second data byte: message complete.
            count = 0;

            switch (running_status & upper_nibble_mask)
            {
            case note_on_status: type = (byte == 0) ? message_type::note_off : message_type::note_on; break;
            case note_off_status: type = message_type::note_off; break;
            default: type = message_type::control_change; break;
            }

            channel = running_status & lower_nibble_mask;
            data1 = first_data;
            data2 = byte;
            return true;
        }

        static constexpr std::uint8_t status_bit = 0x80;
        static constexpr std::uint8_t realtime_start = 0xF8;
        static constexpr std::uint8_t upper_nibble_mask = 0xF0;
        static constexpr std::uint8_t lower_nibble_mask = 0x0F;

        static constexpr std::uint8_t note_off_status = 0x80;
        static constexpr std::uint8_t note_on_status = 0x90;
        static constexpr std::uint8_t control_change_status = 0xB0;

        UARTClass* uart = &Serial;

        // parser state
        std::uint8_t running_status = 0;
        std::uint8_t count = 0;
        std::uint8_t first_data = 0;

        // last accepted message
        message_type type = message_type::none;
        std::uint8_t channel = 0;
        std::uint8_t data1 = 0;
        std::uint8_t data2 = 0;
    };
} // namespace midi