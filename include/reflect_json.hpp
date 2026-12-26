#pragma once

#include <meta>
#include <type_traits>

#include <ArduinoJson.h>

// Enums <-> enumerator names, aggregate structs <-> objects, the rest is
// handled by ArduinoJson. No exceptions: functions return false on failure.
namespace reflect_json
{
    template <typename T>
    concept reflected_struct = std::is_class_v<T> && std::is_aggregate_v<T>;

    template <typename T>
    bool write(const T& value, JsonVariant out)
    {
        if constexpr (std::is_enum_v<T>)
        {
            static constexpr auto enumerators = std::define_static_array(std::meta::enumerators_of(^^T));
            template for (constexpr auto e : enumerators)
            {
                if (value == [:e:])
                {
                    return out.set(std::define_static_string(std::meta::identifier_of(e)));
                }
            }
            return false;
        }
        else if constexpr (reflected_struct<T>)
        {
            static constexpr auto members =
            std::define_static_array(std::meta::nonstatic_data_members_of(^^T, std::meta::access_context::current()));
            JsonObject object = out.to<JsonObject>();
            template for (constexpr auto m : members)
            {
                constexpr const char* key = std::define_static_string(std::meta::identifier_of(m));
                if (!write(value.[:m:], object[key].template to<JsonVariant>()))
                {
                    return false;
                }
            }
            return true;
        }
        else
        {
            return out.set(value);
        }
    }

    // Missing keys keep their current value, unknown keys are ignored.
    // On failure, value may be partially updated (see deserialize).
    template <typename T>
    bool read(JsonVariantConst in, T& value)
    {
        if constexpr (std::is_enum_v<T>)
        {
            static constexpr auto enumerators = std::define_static_array(std::meta::enumerators_of(^^T));
            const char* name = in.as<const char*>();
            if (name == nullptr)
            {
                return false;
            }
            template for (constexpr auto e : enumerators)
            {
                if (std::meta::identifier_of(e) == name)
                {
                    value = [:e:];
                    return true;
                }
            }
            return false;
        }
        else if constexpr (reflected_struct<T>)
        {
            static constexpr auto members =
            std::define_static_array(std::meta::nonstatic_data_members_of(^^T, std::meta::access_context::current()));
            if (!in.is<JsonObjectConst>())
            {
                return false;
            }
            template for (constexpr auto m : members)
            {
                constexpr const char* key = std::define_static_string(std::meta::identifier_of(m));
                const JsonVariantConst field = in[key];
                if (!field.isNull() && !read(field, value.[:m:]))
                {
                    return false;
                }
            }
            return true;
        }
        else
        {
            if (!in.is<T>())
            {
                return false;
            }
            value = in.as<T>();
            return true;
        }
    }

    // Output is a char buffer, a String, Serial, a file, etc.
    template <typename T, typename Output>
    bool serialize(const T& value, Output& output)
    {
        JsonDocument doc;
        if (!write(value, doc.to<JsonVariant>()) || doc.overflowed())
        {
            return false;
        }
        return serializeJson(doc, output) > 0;
    }

    // value is only modified if the whole input is valid.
    template <typename T, typename Input>
    bool deserialize(const Input& input, T& value)
    {
        JsonDocument doc;
        if (deserializeJson(doc, input))
        {
            return false;
        }
        T copy = value;
        if (!read(doc.as<JsonVariantConst>(), copy))
        {
            return false;
        }
        value = copy;
        return true;
    }
} // namespace reflect_json