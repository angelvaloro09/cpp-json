#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iosfwd>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>
#include "JsonEncoding.hpp"
#include "JsonExceptions.hpp"
#include "JsonSerializeOptions.hpp"

namespace json
{

enum class JsonType
{
    Null,
    Boolean,
    Integer,
    UnsignedInteger,
    Double,
    String,
    Array,
    Object
};

const char* json_type_name(JsonType type) noexcept;

class JsonValue;
class JsonObject;

using JsonArray = std::vector<JsonValue>;

template <typename T, typename Enable = void>
struct JsonCodec;

namespace detail
{

template <typename T>
class Box
{
private:
    std::unique_ptr<T> ptr;

public:
    Box()
        : ptr(std::make_unique<T>())
    {
    }

    explicit Box(T value)
        : ptr(std::make_unique<T>(std::move(value)))
    {
    }

    Box(const Box& other)
        : ptr(other.ptr != nullptr ? std::make_unique<T>(*other.ptr) : nullptr)
    {
    }

    Box(Box&&) noexcept = default;

    Box& operator=(const Box& other)
    {
        if (this != &other)
        {
            if (other.ptr == nullptr)
            {
                ptr.reset();
            }
            else if (ptr != nullptr)
            {
                *ptr = *other.ptr;
            }
            else
            {
                ptr = std::make_unique<T>(*other.ptr);
            }
        }
        return *this;
    }

    Box& operator=(Box&&) noexcept = default;
    ~Box() = default;

    T& operator*() noexcept
    {
        return *ptr;
    }

    const T& operator*() const noexcept
    {
        return *ptr;
    }

    T* operator->() noexcept
    {
        return ptr.get();
    }

    const T* operator->() const noexcept
    {
        return ptr.get();
    }

    T& get() noexcept
    {
        return *ptr;
    }

    const T& get() const noexcept
    {
        return *ptr;
    }

    bool operator==(const Box& other) const
    {
        if (ptr == other.ptr)
        {
            return true;
        }
        if (ptr == nullptr || other.ptr == nullptr)
        {
            return false;
        }
        return *ptr == *other.ptr;
    }
};

} // namespace detail

class JsonValue
{
private:
    using Storage = std::variant<
        std::nullptr_t,
        bool,
        std::int64_t,
        std::uint64_t,
        double,
        detail::Box<std::string>,
        detail::Box<JsonArray>,
        detail::Box<JsonObject>>;

    Storage data;

public:
    JsonValue() noexcept;
    JsonValue(std::nullptr_t) noexcept;
    JsonValue(bool value) noexcept;
    JsonValue(int value) noexcept;
    JsonValue(unsigned int value) noexcept;
    JsonValue(std::int64_t value) noexcept;
    JsonValue(std::uint64_t value) noexcept;
    JsonValue(double value) noexcept;
    JsonValue(const char* value);
    JsonValue(std::string_view value);
    JsonValue(std::string value);
    JsonValue(JsonArray value);
    JsonValue(JsonObject value);

    JsonValue(const JsonValue& other);
    JsonValue& operator=(const JsonValue& other);
    JsonValue(JsonValue&& other) noexcept;
    JsonValue& operator=(JsonValue&& other) noexcept;
    ~JsonValue();

    static JsonValue object(
        std::initializer_list<std::pair<const std::string, JsonValue>> init = {});
    static JsonValue array(std::initializer_list<JsonValue> init = {});

    JsonType type() const noexcept;

    bool is_null() const noexcept;
    bool is_bool() const noexcept;
    bool is_int() const noexcept;
    bool is_uint() const noexcept;
    bool is_double() const noexcept;
    bool is_number() const noexcept;
    bool is_string() const noexcept;
    bool is_array() const noexcept;
    bool is_object() const noexcept;

    bool as_bool() const;
    std::int64_t as_int() const;
    std::uint64_t as_uint() const;
    double as_double() const;
    double as_number() const;
    const std::string& as_string() const;
    const JsonArray& as_array() const;
    JsonArray& as_array();
    const JsonObject& as_object() const;
    JsonObject& as_object();

    std::optional<bool> try_as_bool() const noexcept;
    std::optional<std::int64_t> try_as_int() const noexcept;
    std::optional<std::uint64_t> try_as_uint() const noexcept;
    std::optional<double> try_as_double() const noexcept;
    std::optional<std::string> try_as_string() const;

    template <typename T>
    std::optional<T> try_get() const;

    template <typename T>
    T as() const;

    template <typename T>
    std::optional<T> try_as() const;

    std::size_t size() const;
    bool empty() const;

    bool contains(const std::string& key) const;

    const JsonValue& at(const std::string& key) const;
    JsonValue& at(const std::string& key);

    const JsonValue& at(std::size_t index) const;
    JsonValue& at(std::size_t index);

    const JsonValue& operator[](std::size_t index) const;

    const JsonValue& at_pointer(std::string_view pointer) const;
    JsonValue& at_pointer(std::string_view pointer);
    bool contains_pointer(std::string_view pointer) const;

    void set(const std::string& key, JsonValue value);
    void push_back(JsonValue value);

    template <typename T>
    T get_or(const std::string& key, const T& default_value) const;

    std::string dump(int indent = -1) const;
    std::string dump(const JsonSerializeOptions& options) const;
    std::string dump_ascii(int indent = -1) const;
    std::string dump_encoded(
        JsonEncoding encoding,
        int indent = -1,
        bool include_bom = false) const;

    void dump_to(std::ostream& out, const JsonSerializeOptions& options = {}) const;
    void dump_to_file(
        const std::string& file_path,
        const JsonSerializeOptions& options = {}) const;

    bool operator==(const JsonValue& other) const;
    bool operator!=(const JsonValue& other) const;
};

class JsonObject
{
public:
    using value_type = std::pair<std::string, JsonValue>;
    using container_type = std::vector<value_type>;
    using iterator = container_type::iterator;
    using const_iterator = container_type::const_iterator;

private:
    container_type entries;

public:
    JsonObject() = default;
    JsonObject(std::initializer_list<value_type> init);

    iterator begin() noexcept;
    iterator end() noexcept;
    const_iterator begin() const noexcept;
    const_iterator end() const noexcept;
    const_iterator cbegin() const noexcept;
    const_iterator cend() const noexcept;

    std::size_t size() const noexcept;
    bool empty() const noexcept;
    void clear() noexcept;
    void reserve(std::size_t capacity);

    iterator find(std::string_view key) noexcept;
    const_iterator find(std::string_view key) const noexcept;
    bool contains(std::string_view key) const noexcept;

    std::pair<iterator, bool> insert_or_assign(std::string key, JsonValue value);
    std::pair<iterator, bool> emplace(std::string key, JsonValue value);
    std::size_t erase(std::string_view key);

    JsonValue& at(std::string_view key);
    const JsonValue& at(std::string_view key) const;

    bool operator==(const JsonObject& other) const;
    bool operator!=(const JsonObject& other) const;
};

std::ostream& operator<<(std::ostream& out, const JsonValue& value);

template <typename T>
inline std::optional<T> JsonValue::try_get() const
{
    if constexpr (std::is_same_v<T, bool>)
    {
        return try_as_bool();
    }
    else if constexpr (std::is_same_v<T, std::int64_t>)
    {
        return try_as_int();
    }
    else if constexpr (std::is_same_v<T, int>)
    {
        const auto val = try_as_int();
        if (!val.has_value() || *val < static_cast<std::int64_t>(-2147483648LL) || *val > 2147483647LL)
        {
            return std::nullopt;
        }
        return static_cast<int>(*val);
    }
    else if constexpr (std::is_same_v<T, std::uint64_t>)
    {
        return try_as_uint();
    }
    else if constexpr (std::is_same_v<T, unsigned int>)
    {
        const auto val = try_as_uint();
        if (!val.has_value() || *val > 4294967295ULL)
        {
            return std::nullopt;
        }
        return static_cast<unsigned int>(*val);
    }
    else if constexpr (std::is_same_v<T, double>)
    {
        return try_as_double();
    }
    else if constexpr (std::is_same_v<T, std::string>)
    {
        return try_as_string();
    }
    else
    {
        static_assert(sizeof(T) == 0, "Unsupported type for JsonValue::try_get<T>()");
    }
}

template <typename T>
inline T JsonValue::get_or(const std::string& key, const T& default_value) const
{
    const JsonObject& obj = as_object();
    const auto it = obj.find(key);
    if (it == obj.end() || it->second.is_null())
    {
        return default_value;
    }

    const JsonValue& field = it->second;
    if constexpr (std::is_same_v<T, bool>)
    {
        return field.as_bool();
    }
    else if constexpr (std::is_same_v<T, std::int64_t>)
    {
        return field.as_int();
    }
    else if constexpr (std::is_same_v<T, int>)
    {
        const std::int64_t val = field.as_int();
        if (val < static_cast<std::int64_t>(-2147483648LL) || val > 2147483647LL)
        {
            throw JsonTypeException("int32", json_type_name(field.type()));
        }
        return static_cast<int>(val);
    }
    else if constexpr (std::is_same_v<T, std::uint64_t>)
    {
        return field.as_uint();
    }
    else if constexpr (std::is_same_v<T, unsigned int>)
    {
        const std::uint64_t val = field.as_uint();
        if (val > 4294967295ULL)
        {
            throw JsonTypeException("uint32", json_type_name(field.type()));
        }
        return static_cast<unsigned int>(val);
    }
    else if constexpr (std::is_same_v<T, double>)
    {
        return field.as_double();
    }
    else if constexpr (std::is_same_v<T, std::string>)
    {
        return field.as_string();
    }
    else
    {
        static_assert(sizeof(T) == 0, "Unsupported type for JsonValue::get_or<T>()");
    }
}

} // namespace json
