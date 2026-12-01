#pragma once

#include <array>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>
#include "JsonValue.hpp"

namespace json
{

template <typename T>
inline JsonValue to_json(const T& value)
{
    return JsonCodec<std::decay_t<T>>::to_json(value);
}

template <typename T>
inline T from_json(const JsonValue& value)
{
    return JsonCodec<std::decay_t<T>>::from_json(value);
}

template <typename T>
inline T JsonValue::as() const
{
    return JsonCodec<std::decay_t<T>>::from_json(*this);
}

template <typename T>
inline std::optional<T> JsonValue::try_as() const
{
    if (is_null())
    {
        return std::nullopt;
    }
    try
    {
        return as<T>();
    }
    catch (const JsonException&)
    {
        return std::nullopt;
    }
}

template <>
struct JsonCodec<JsonValue>
{
    static JsonValue from_json(const JsonValue& value)
    {
        return value;
    }

    static JsonValue to_json(const JsonValue& value)
    {
        return value;
    }
};

template <>
struct JsonCodec<bool>
{
    static bool from_json(const JsonValue& value)
    {
        return value.as_bool();
    }

    static JsonValue to_json(bool value)
    {
        return JsonValue(value);
    }
};

template <>
struct JsonCodec<int>
{
    static int from_json(const JsonValue& value)
    {
        const std::int64_t raw = value.as_int();
        if (raw < static_cast<std::int64_t>(std::numeric_limits<int>::min()) ||
            raw > static_cast<std::int64_t>(std::numeric_limits<int>::max()))
        {
            throw JsonTypeException("int32", json_type_name(value.type()));
        }
        return static_cast<int>(raw);
    }

    static JsonValue to_json(int value)
    {
        return JsonValue(value);
    }
};

template <>
struct JsonCodec<unsigned int>
{
    static unsigned int from_json(const JsonValue& value)
    {
        const std::uint64_t raw = value.as_uint();
        if (raw > static_cast<std::uint64_t>(std::numeric_limits<unsigned int>::max()))
        {
            throw JsonTypeException("uint32", json_type_name(value.type()));
        }
        return static_cast<unsigned int>(raw);
    }

    static JsonValue to_json(unsigned int value)
    {
        return JsonValue(value);
    }
};

template <>
struct JsonCodec<std::int64_t>
{
    static std::int64_t from_json(const JsonValue& value)
    {
        return value.as_int();
    }

    static JsonValue to_json(std::int64_t value)
    {
        return JsonValue(value);
    }
};

template <>
struct JsonCodec<std::uint64_t>
{
    static std::uint64_t from_json(const JsonValue& value)
    {
        return value.as_uint();
    }

    static JsonValue to_json(std::uint64_t value)
    {
        return JsonValue(value);
    }
};

template <>
struct JsonCodec<double>
{
    static double from_json(const JsonValue& value)
    {
        return value.as_double();
    }

    static JsonValue to_json(double value)
    {
        return JsonValue(value);
    }
};

template <>
struct JsonCodec<float>
{
    static float from_json(const JsonValue& value)
    {
        return static_cast<float>(value.as_double());
    }

    static JsonValue to_json(float value)
    {
        return JsonValue(static_cast<double>(value));
    }
};

template <>
struct JsonCodec<std::string>
{
    static std::string from_json(const JsonValue& value)
    {
        return value.as_string();
    }

    static JsonValue to_json(const std::string& value)
    {
        return JsonValue(value);
    }
};

template <typename T>
struct JsonCodec<std::optional<T>>
{
    static std::optional<T> from_json(const JsonValue& value)
    {
        if (value.is_null())
        {
            return std::nullopt;
        }
        return value.as<T>();
    }

    static JsonValue to_json(const std::optional<T>& value)
    {
        if (!value.has_value())
        {
            return JsonValue(nullptr);
        }
        return json::to_json(*value);
    }
};

template <typename T>
struct JsonCodec<std::vector<T>>
{
    static std::vector<T> from_json(const JsonValue& value)
    {
        const JsonArray& arr = value.as_array();
        std::vector<T> result;
        result.reserve(arr.size());
        for (const JsonValue& item : arr)
        {
            result.push_back(item.as<T>());
        }
        return result;
    }

    static JsonValue to_json(const std::vector<T>& vec)
    {
        JsonArray arr;
        arr.reserve(vec.size());
        for (const T& item : vec)
        {
            arr.push_back(json::to_json(item));
        }
        return JsonValue(std::move(arr));
    }
};

template <typename T, std::size_t N>
struct JsonCodec<std::array<T, N>>
{
    static std::array<T, N> from_json(const JsonValue& value)
    {
        const JsonArray& arr = value.as_array();
        if (arr.size() != N)
        {
            throw JsonException(
                "JSON array size mismatch: expected " + std::to_string(N) +
                ", got " + std::to_string(arr.size()) + ".");
        }
        std::array<T, N> result{};
        for (std::size_t i = 0; i < N; ++i)
        {
            result[i] = arr[i].as<T>();
        }
        return result;
    }

    static JsonValue to_json(const std::array<T, N>& items)
    {
        JsonArray arr;
        arr.reserve(N);
        for (const T& item : items)
        {
            arr.push_back(json::to_json(item));
        }
        return JsonValue(std::move(arr));
    }
};

template <typename T>
struct JsonCodec<std::map<std::string, T>>
{
    static std::map<std::string, T> from_json(const JsonValue& value)
    {
        const JsonObject& obj = value.as_object();
        std::map<std::string, T> result;
        for (const auto& entry : obj)
        {
            result.emplace(entry.first, entry.second.as<T>());
        }
        return result;
    }

    static JsonValue to_json(const std::map<std::string, T>& map_value)
    {
        JsonObject obj;
        for (const auto& entry : map_value)
        {
            obj.emplace(entry.first, json::to_json(entry.second));
        }
        return JsonValue(std::move(obj));
    }
};

template <typename T>
struct JsonCodec<std::unordered_map<std::string, T>>
{
    static std::unordered_map<std::string, T> from_json(const JsonValue& value)
    {
        const JsonObject& obj = value.as_object();
        std::unordered_map<std::string, T> result;
        result.reserve(obj.size());
        for (const auto& entry : obj)
        {
            result.emplace(entry.first, entry.second.as<T>());
        }
        return result;
    }

    static JsonValue to_json(const std::unordered_map<std::string, T>& map_value)
    {
        JsonObject obj;
        for (const auto& entry : map_value)
        {
            obj.emplace(entry.first, json::to_json(entry.second));
        }
        return JsonValue(std::move(obj));
    }
};

template <typename T>
inline void write_optional_field(
    JsonValue& obj,
    const std::string& key,
    const std::optional<T>& value,
    bool omit_if_null = true)
{
    if (!value.has_value() && omit_if_null)
    {
        return;
    }
    obj.set(key, json::to_json(value));
}

namespace detail
{

template <typename T>
struct is_optional : std::false_type
{
};

template <typename T>
struct is_optional<std::optional<T>> : std::true_type
{
};

template <typename T>
inline void read_field(const JsonValue& obj, const std::string& key, T& out)
{
    if constexpr (is_optional<std::decay_t<T>>::value)
    {
        if (!obj.contains(key) || obj.at(key).is_null())
        {
            out = std::nullopt;
            return;
        }
        out = obj.at(key).as<typename std::decay_t<T>::value_type>();
    }
    else
    {
        out = obj.at(key).as<T>();
    }
}

template <typename T>
inline void write_field(JsonValue& obj, const std::string& key, const T& value)
{
    obj.set(key, json::to_json(value));
}

template <typename T>
inline void write_field_omit_null(JsonValue& obj, const std::string& key, const T& value)
{
    if constexpr (is_optional<std::decay_t<T>>::value)
    {
        if (!value.has_value())
        {
            return;
        }
    }
    obj.set(key, json::to_json(value));
}

} // namespace detail

} // namespace json

#define JSON_INTERNAL_EXPAND(x) x

#define JSON_INTERNAL_READ_FIELD(field) \
    ::json::detail::read_field(json_obj, #field, out.field);

#define JSON_INTERNAL_WRITE_FIELD(field) \
    ::json::detail::write_field(json_obj, #field, value.field);

#define JSON_INTERNAL_WRITE_FIELD_OMIT_NULL(field) \
    ::json::detail::write_field_omit_null(json_obj, #field, value.field);

#define JSON_INTERNAL_FE_1(M, x) M(x)
#define JSON_INTERNAL_FE_2(M, x, ...) M(x) JSON_INTERNAL_EXPAND(JSON_INTERNAL_FE_1(M, __VA_ARGS__))
#define JSON_INTERNAL_FE_3(M, x, ...) M(x) JSON_INTERNAL_EXPAND(JSON_INTERNAL_FE_2(M, __VA_ARGS__))
#define JSON_INTERNAL_FE_4(M, x, ...) M(x) JSON_INTERNAL_EXPAND(JSON_INTERNAL_FE_3(M, __VA_ARGS__))
#define JSON_INTERNAL_FE_5(M, x, ...) M(x) JSON_INTERNAL_EXPAND(JSON_INTERNAL_FE_4(M, __VA_ARGS__))
#define JSON_INTERNAL_FE_6(M, x, ...) M(x) JSON_INTERNAL_EXPAND(JSON_INTERNAL_FE_5(M, __VA_ARGS__))
#define JSON_INTERNAL_FE_7(M, x, ...) M(x) JSON_INTERNAL_EXPAND(JSON_INTERNAL_FE_6(M, __VA_ARGS__))
#define JSON_INTERNAL_FE_8(M, x, ...) M(x) JSON_INTERNAL_EXPAND(JSON_INTERNAL_FE_7(M, __VA_ARGS__))
#define JSON_INTERNAL_FE_9(M, x, ...) M(x) JSON_INTERNAL_EXPAND(JSON_INTERNAL_FE_8(M, __VA_ARGS__))
#define JSON_INTERNAL_FE_10(M, x, ...) M(x) JSON_INTERNAL_EXPAND(JSON_INTERNAL_FE_9(M, __VA_ARGS__))
#define JSON_INTERNAL_FE_11(M, x, ...) M(x) JSON_INTERNAL_EXPAND(JSON_INTERNAL_FE_10(M, __VA_ARGS__))
#define JSON_INTERNAL_FE_12(M, x, ...) M(x) JSON_INTERNAL_EXPAND(JSON_INTERNAL_FE_11(M, __VA_ARGS__))
#define JSON_INTERNAL_FE_13(M, x, ...) M(x) JSON_INTERNAL_EXPAND(JSON_INTERNAL_FE_12(M, __VA_ARGS__))
#define JSON_INTERNAL_FE_14(M, x, ...) M(x) JSON_INTERNAL_EXPAND(JSON_INTERNAL_FE_13(M, __VA_ARGS__))
#define JSON_INTERNAL_FE_15(M, x, ...) M(x) JSON_INTERNAL_EXPAND(JSON_INTERNAL_FE_14(M, __VA_ARGS__))
#define JSON_INTERNAL_FE_16(M, x, ...) M(x) JSON_INTERNAL_EXPAND(JSON_INTERNAL_FE_15(M, __VA_ARGS__))

#define JSON_INTERNAL_GET_MACRO( \
    _1, _2, _3, _4, _5, _6, _7, _8, \
    _9, _10, _11, _12, _13, _14, _15, _16, NAME, ...) NAME

#define JSON_INTERNAL_FOR_EACH(M, ...) \
    JSON_INTERNAL_EXPAND(JSON_INTERNAL_GET_MACRO( \
        __VA_ARGS__, \
        JSON_INTERNAL_FE_16, JSON_INTERNAL_FE_15, JSON_INTERNAL_FE_14, JSON_INTERNAL_FE_13, \
        JSON_INTERNAL_FE_12, JSON_INTERNAL_FE_11, JSON_INTERNAL_FE_10, JSON_INTERNAL_FE_9, \
        JSON_INTERNAL_FE_8,  JSON_INTERNAL_FE_7,  JSON_INTERNAL_FE_6,  JSON_INTERNAL_FE_5, \
        JSON_INTERNAL_FE_4,  JSON_INTERNAL_FE_3,  JSON_INTERNAL_FE_2,  JSON_INTERNAL_FE_1)(M, __VA_ARGS__))

#define JSON_DEFINE_TYPE(Type, ...) \
    namespace json \
    { \
    template <> \
    struct JsonCodec<Type> \
    { \
        static Type from_json(const JsonValue& json_obj) \
        { \
            (void)json_obj.as_object(); \
            Type out{}; \
            JSON_INTERNAL_FOR_EACH(JSON_INTERNAL_READ_FIELD, __VA_ARGS__) \
            return out; \
        } \
        static JsonValue to_json(const Type& value) \
        { \
            JsonValue json_obj = JsonValue::object(); \
            JSON_INTERNAL_FOR_EACH(JSON_INTERNAL_WRITE_FIELD, __VA_ARGS__) \
            return json_obj; \
        } \
    }; \
    } \
    static_assert(sizeof(::json::JsonCodec<Type>) > 0, "JsonCodec defined")

#define JSON_DEFINE_TYPE_OMIT_NULLS(Type, ...) \
    namespace json \
    { \
    template <> \
    struct JsonCodec<Type> \
    { \
        static Type from_json(const JsonValue& json_obj) \
        { \
            (void)json_obj.as_object(); \
            Type out{}; \
            JSON_INTERNAL_FOR_EACH(JSON_INTERNAL_READ_FIELD, __VA_ARGS__) \
            return out; \
        } \
        static JsonValue to_json(const Type& value) \
        { \
            JsonValue json_obj = JsonValue::object(); \
            JSON_INTERNAL_FOR_EACH(JSON_INTERNAL_WRITE_FIELD_OMIT_NULL, __VA_ARGS__) \
            return json_obj; \
        } \
    }; \
    } \
    static_assert(sizeof(::json::JsonCodec<Type>) > 0, "JsonCodec defined")
