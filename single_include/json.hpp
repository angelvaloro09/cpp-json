#pragma once

// Amalgamated single-header distribution for cpp-json

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iosfwd>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

// --- JsonExceptions.hpp ---
namespace json
{

class JsonException : public std::runtime_error
{
public:
    explicit JsonException(const std::string& message)
        : std::runtime_error(message)
    {
    }
};

class JsonParseException : public JsonException
{
private:
    std::size_t error_line;
    std::size_t error_column;
    std::size_t error_offset;

public:
    JsonParseException(
        const std::string& message,
        std::size_t line,
        std::size_t column,
        std::size_t offset)
        : JsonException(
              "JSON parse error at line " + std::to_string(line) +
              ", column " + std::to_string(column) + ": " + message),
          error_line(line),
          error_column(column),
          error_offset(offset)
    {
    }

    std::size_t line() const noexcept
    {
        return error_line;
    }

    std::size_t column() const noexcept
    {
        return error_column;
    }

    std::size_t offset() const noexcept
    {
        return error_offset;
    }
};

class JsonTypeException : public JsonException
{
private:
    std::string expected;
    std::string actual;

public:
    JsonTypeException(const std::string& expected_type, const std::string& actual_type)
        : JsonException(
              "JSON type mismatch: expected " + expected_type + ", got " + actual_type + "."),
          expected(expected_type),
          actual(actual_type)
    {
    }

    const std::string& expected_type() const noexcept
    {
        return expected;
    }

    const std::string& actual_type() const noexcept
    {
        return actual;
    }
};

class JsonKeyNotFoundException : public JsonException
{
private:
    std::string missing_key;

public:
    explicit JsonKeyNotFoundException(const std::string& key)
        : JsonException("JSON key not found: '" + key + "'."),
          missing_key(key)
    {
    }

    const std::string& key() const noexcept
    {
        return missing_key;
    }
};

class JsonIndexOutOfRangeException : public JsonException
{
private:
    std::size_t requested_index;
    std::size_t array_size;

public:
    JsonIndexOutOfRangeException(std::size_t index, std::size_t size)
        : JsonException(
              "JSON array index out of range: " + std::to_string(index) +
              " (size: " + std::to_string(size) + ")."),
          requested_index(index),
          array_size(size)
    {
    }

    std::size_t index() const noexcept
    {
        return requested_index;
    }

    std::size_t size() const noexcept
    {
        return array_size;
    }
};

class JsonFileException : public JsonException
{
private:
    std::string file_path;

public:
    JsonFileException(const std::string& path, const std::string& reason)
        : JsonException("Failed to read JSON file '" + path + "': " + reason + "."),
          file_path(path)
    {
    }

    const std::string& path() const noexcept
    {
        return file_path;
    }
};

} // namespace json

// --- JsonEncoding.hpp ---
namespace json
{

enum class JsonEncoding
{
    Auto,
    Utf8,
    Utf16Le,
    Utf16Be,
    Utf32Le,
    Utf32Be,
    Latin1,
    Windows1252
};

JsonEncoding detect_encoding(std::string_view raw_bytes) noexcept;
bool is_valid_utf8(std::string_view bytes) noexcept;

std::string to_utf8(
    std::string_view raw_bytes,
    JsonEncoding encoding = JsonEncoding::Auto);

std::string from_utf8(
    std::string_view utf8,
    JsonEncoding target_encoding,
    bool include_bom = false);

} // namespace json

// --- JsonSerializeOptions.hpp ---
namespace json
{

enum class NonFinitePolicy
{
    Throw,
    Null
};

struct JsonSerializeOptions
{
    int indent = -1;
    char indent_char = ' ';
    bool escape_non_ascii = false;
    bool escape_solidus = false;
    bool sort_keys = false;
    JsonEncoding encoding = JsonEncoding::Utf8;
    bool include_bom = false;
    NonFinitePolicy non_finite = NonFinitePolicy::Throw;
};

} // namespace json

// --- JsonValue.hpp ---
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

// --- JsonParser.hpp ---
namespace json
{

struct JsonParseOptions
{
    std::size_t max_depth = 64;
    bool allow_trailing_commas = false;
    bool allow_comments = false;
};

class JsonParser
{
public:
    static JsonValue parse(std::string_view input, const JsonParseOptions& options = {});
    static JsonValue parse_bytes(
        std::string_view raw_bytes,
        JsonEncoding encoding = JsonEncoding::Auto,
        const JsonParseOptions& options = {});
    static JsonValue parse_file(
        const std::string& file_path,
        const JsonParseOptions& options = {},
        JsonEncoding encoding = JsonEncoding::Auto);
};

} // namespace json

// --- JsonWriter.hpp ---
namespace json
{

class JsonWriter
{
private:
    struct ContainerState
    {
        bool is_object = false;
        std::size_t count = 0;
        bool expecting_value = false;
    };

    std::ostream* stream_out = nullptr;
    std::string* string_out = nullptr;
    JsonSerializeOptions options;
    std::vector<ContainerState> stack;
    bool root_started = false;
    bool root_finished = false;
    bool bom_written = false;

    void write_raw(std::string_view text);
    void write_char(char ch);
    void write_indent(std::size_t depth);
    void prepare_value_slot();
    void complete_value_slot();
    void write_escaped_string(std::string_view text);
    void write_double(double val);
    void init_writer();

public:
    explicit JsonWriter(std::ostream& out, const JsonSerializeOptions& options = {});
    JsonWriter(std::ostream& out, int indent);

    explicit JsonWriter(std::string& out, const JsonSerializeOptions& options = {});
    JsonWriter(std::string& out, int indent);

    JsonWriter(const JsonWriter&) = delete;
    JsonWriter& operator=(const JsonWriter&) = delete;

    JsonWriter& begin_object();
    JsonWriter& end_object();
    JsonWriter& begin_array();
    JsonWriter& end_array();
    JsonWriter& key(std::string_view name);

    JsonWriter& null_value();
    JsonWriter& value(std::nullptr_t);
    JsonWriter& value(bool val);
    JsonWriter& value(int val);
    JsonWriter& value(unsigned int val);
    JsonWriter& value(std::int64_t val);
    JsonWriter& value(std::uint64_t val);
    JsonWriter& value(double val);
    JsonWriter& value(const char* val);
    JsonWriter& value(std::string_view val);
    JsonWriter& value(const std::string& val);
    JsonWriter& value(const JsonValue& val);

    void finish();
    bool is_complete() const noexcept;
};

} // namespace json

// --- JsonCodec.hpp ---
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
