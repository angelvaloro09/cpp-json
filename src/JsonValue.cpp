#include "json/JsonValue.hpp"

#include <charconv>
#include <limits>
#include <system_error>
#include <utility>

namespace json
{
namespace
{

std::string unescape_pointer_token(std::string_view token)
{
    std::string out;
    out.reserve(token.size());
    for (std::size_t i = 0; i < token.size(); ++i)
    {
        if (token[i] == '~')
        {
            if (i + 1 >= token.size())
            {
                throw JsonException("Invalid JSON Pointer escape sequence: trailing '~'");
            }
            if (token[i + 1] == '0')
            {
                out.push_back('~');
            }
            else if (token[i + 1] == '1')
            {
                out.push_back('/');
            }
            else
            {
                throw JsonException("Invalid JSON Pointer escape sequence (expected ~0 or ~1)");
            }
            ++i;
        }
        else
        {
            out.push_back(token[i]);
        }
    }
    return out;
}

std::size_t parse_pointer_array_index(std::string_view token)
{
    if (token.empty())
    {
        throw JsonException("Invalid JSON Pointer array index: empty token");
    }
    if (token == "0")
    {
        return 0;
    }
    if (token.front() < '1' || token.front() > '9')
    {
        throw JsonException("Invalid JSON Pointer array index: '" + std::string(token) + "'");
    }
    for (char ch : token)
    {
        if (ch < '0' || ch > '9')
        {
            throw JsonException("Invalid JSON Pointer array index: '" + std::string(token) + "'");
        }
    }

    std::size_t index = 0;
    const auto res = std::from_chars(token.data(), token.data() + token.size(), index);
    if (res.ec != std::errc() || res.ptr != token.data() + token.size())
    {
        throw JsonException("JSON Pointer array index out of range: '" + std::string(token) + "'");
    }
    return index;
}

template <typename ValuePtr>
ValuePtr resolve_pointer_impl(ValuePtr current, std::string_view pointer)
{
    if (pointer.empty())
    {
        return current;
    }
    if (pointer.front() != '/')
    {
        throw JsonException("Invalid JSON Pointer: non-empty pointer must start with '/'");
    }

    std::size_t pos = 1;
    while (true)
    {
        const std::size_t next_slash = pointer.find('/', pos);
        const std::string_view raw_token = (next_slash == std::string_view::npos)
            ? pointer.substr(pos)
            : pointer.substr(pos, next_slash - pos);
        const std::string token = unescape_pointer_token(raw_token);

        if (current->is_object())
        {
            current = &current->at(token);
        }
        else if (current->is_array())
        {
            const std::size_t idx = parse_pointer_array_index(token);
            current = &current->at(idx);
        }
        else
        {
            throw JsonTypeException("array or object", json_type_name(current->type()));
        }

        if (next_slash == std::string_view::npos)
        {
            break;
        }
        pos = next_slash + 1;
    }
    return current;
}

} // namespace

// ============================================================================
// JsonObject Implementation (insertion-ordered contiguous vector storage)
// ============================================================================

JsonObject::JsonObject(std::initializer_list<value_type> init)
{
    entries.reserve(init.size());
    for (const auto& entry : init)
    {
        insert_or_assign(entry.first, entry.second);
    }
}

JsonObject::iterator JsonObject::begin() noexcept
{
    return entries.begin();
}

JsonObject::iterator JsonObject::end() noexcept
{
    return entries.end();
}

JsonObject::const_iterator JsonObject::begin() const noexcept
{
    return entries.begin();
}

JsonObject::const_iterator JsonObject::end() const noexcept
{
    return entries.end();
}

JsonObject::const_iterator JsonObject::cbegin() const noexcept
{
    return entries.cbegin();
}

JsonObject::const_iterator JsonObject::cend() const noexcept
{
    return entries.cend();
}

std::size_t JsonObject::size() const noexcept
{
    return entries.size();
}

bool JsonObject::empty() const noexcept
{
    return entries.empty();
}

void JsonObject::clear() noexcept
{
    entries.clear();
}

void JsonObject::reserve(std::size_t capacity)
{
    entries.reserve(capacity);
}

JsonObject::iterator JsonObject::find(std::string_view key) noexcept
{
    for (auto it = entries.begin(); it != entries.end(); ++it)
    {
        if (it->first == key)
        {
            return it;
        }
    }
    return entries.end();
}

JsonObject::const_iterator JsonObject::find(std::string_view key) const noexcept
{
    for (auto it = entries.begin(); it != entries.end(); ++it)
    {
        if (it->first == key)
        {
            return it;
        }
    }
    return entries.end();
}

bool JsonObject::contains(std::string_view key) const noexcept
{
    return find(key) != entries.end();
}

std::pair<JsonObject::iterator, bool> JsonObject::insert_or_assign(
    std::string key,
    JsonValue value)
{
    auto it = find(key);
    if (it != entries.end())
    {
        it->second = std::move(value);
        return {it, false};
    }
    entries.emplace_back(std::move(key), std::move(value));
    return {entries.end() - 1, true};
}

std::pair<JsonObject::iterator, bool> JsonObject::emplace(
    std::string key,
    JsonValue value)
{
    auto it = find(key);
    if (it != entries.end())
    {
        return {it, false};
    }
    entries.emplace_back(std::move(key), std::move(value));
    return {entries.end() - 1, true};
}

std::size_t JsonObject::erase(std::string_view key)
{
    auto it = find(key);
    if (it == entries.end())
    {
        return 0;
    }
    entries.erase(it);
    return 1;
}

JsonValue& JsonObject::at(std::string_view key)
{
    auto it = find(key);
    if (it == entries.end())
    {
        throw JsonKeyNotFoundException(std::string(key));
    }
    return it->second;
}

const JsonValue& JsonObject::at(std::string_view key) const
{
    auto it = find(key);
    if (it == entries.end())
    {
        throw JsonKeyNotFoundException(std::string(key));
    }
    return it->second;
}

bool JsonObject::operator==(const JsonObject& other) const
{
    if (entries.size() != other.entries.size())
    {
        return false;
    }
    for (const auto& entry : entries)
    {
        const auto it = other.find(entry.first);
        if (it == other.end() || !(entry.second == it->second))
        {
            return false;
        }
    }
    return true;
}

bool JsonObject::operator!=(const JsonObject& other) const
{
    return !(*this == other);
}

// ============================================================================
// JsonValue Implementation
// ============================================================================

const char* json_type_name(JsonType type) noexcept
{
    switch (type)
    {
        case JsonType::Null:
            return "null";
        case JsonType::Boolean:
            return "boolean";
        case JsonType::Integer:
            return "integer";
        case JsonType::UnsignedInteger:
            return "unsigned integer";
        case JsonType::Double:
            return "double";
        case JsonType::String:
            return "string";
        case JsonType::Array:
            return "array";
        case JsonType::Object:
            return "object";
    }
    return "unknown";
}

JsonValue::JsonValue() noexcept
    : data(nullptr)
{
}

JsonValue::JsonValue(std::nullptr_t) noexcept
    : data(nullptr)
{
}

JsonValue::JsonValue(bool value) noexcept
    : data(value)
{
}

JsonValue::JsonValue(int value) noexcept
    : data(static_cast<std::int64_t>(value))
{
}

JsonValue::JsonValue(unsigned int value) noexcept
    : data(static_cast<std::uint64_t>(value))
{
}

JsonValue::JsonValue(std::int64_t value) noexcept
    : data(value)
{
}

JsonValue::JsonValue(std::uint64_t value) noexcept
    : data(value)
{
}

JsonValue::JsonValue(double value) noexcept
    : data(value)
{
}

JsonValue::JsonValue(const char* value)
    : data(
          value != nullptr
              ? Storage(detail::Box<std::string>(std::string(value)))
              : Storage(nullptr))
{
}

JsonValue::JsonValue(std::string_view value)
    : data(detail::Box<std::string>(std::string(value)))
{
}

JsonValue::JsonValue(std::string value)
    : data(detail::Box<std::string>(std::move(value)))
{
}

JsonValue::JsonValue(JsonArray value)
    : data(detail::Box<JsonArray>(std::move(value)))
{
}

JsonValue::JsonValue(JsonObject value)
    : data(detail::Box<JsonObject>(std::move(value)))
{
}

JsonValue::JsonValue(const JsonValue& other) = default;
JsonValue& JsonValue::operator=(const JsonValue& other) = default;
JsonValue::JsonValue(JsonValue&& other) noexcept = default;
JsonValue& JsonValue::operator=(JsonValue&& other) noexcept = default;
JsonValue::~JsonValue() = default;

JsonValue JsonValue::object(
    std::initializer_list<std::pair<const std::string, JsonValue>> init)
{
    JsonObject obj;
    obj.reserve(init.size());
    for (const auto& entry : init)
    {
        obj.insert_or_assign(entry.first, entry.second);
    }
    return JsonValue(std::move(obj));
}

JsonValue JsonValue::array(std::initializer_list<JsonValue> init)
{
    return JsonValue(JsonArray(init));
}

JsonType JsonValue::type() const noexcept
{
    return static_cast<JsonType>(data.index());
}

bool JsonValue::is_null() const noexcept
{
    return std::holds_alternative<std::nullptr_t>(data);
}

bool JsonValue::is_bool() const noexcept
{
    return std::holds_alternative<bool>(data);
}

bool JsonValue::is_int() const noexcept
{
    return std::holds_alternative<std::int64_t>(data);
}

bool JsonValue::is_uint() const noexcept
{
    return std::holds_alternative<std::uint64_t>(data);
}

bool JsonValue::is_double() const noexcept
{
    return std::holds_alternative<double>(data);
}

bool JsonValue::is_number() const noexcept
{
    return is_int() || is_uint() || is_double();
}

bool JsonValue::is_string() const noexcept
{
    return std::holds_alternative<detail::Box<std::string>>(data);
}

bool JsonValue::is_array() const noexcept
{
    return std::holds_alternative<detail::Box<JsonArray>>(data);
}

bool JsonValue::is_object() const noexcept
{
    return std::holds_alternative<detail::Box<JsonObject>>(data);
}

bool JsonValue::as_bool() const
{
    if (!is_bool())
    {
        throw JsonTypeException("boolean", json_type_name(type()));
    }
    return std::get<bool>(data);
}

std::int64_t JsonValue::as_int() const
{
    if (is_int())
    {
        return std::get<std::int64_t>(data);
    }
    if (is_uint())
    {
        const std::uint64_t val = std::get<std::uint64_t>(data);
        if (val <= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
        {
            return static_cast<std::int64_t>(val);
        }
    }
    throw JsonTypeException("integer", json_type_name(type()));
}

std::uint64_t JsonValue::as_uint() const
{
    if (is_uint())
    {
        return std::get<std::uint64_t>(data);
    }
    if (is_int())
    {
        const std::int64_t val = std::get<std::int64_t>(data);
        if (val >= 0)
        {
            return static_cast<std::uint64_t>(val);
        }
    }
    throw JsonTypeException("unsigned integer", json_type_name(type()));
}

double JsonValue::as_double() const
{
    if (is_double())
    {
        return std::get<double>(data);
    }
    if (is_int())
    {
        return static_cast<double>(std::get<std::int64_t>(data));
    }
    if (is_uint())
    {
        return static_cast<double>(std::get<std::uint64_t>(data));
    }
    throw JsonTypeException("number", json_type_name(type()));
}

double JsonValue::as_number() const
{
    return as_double();
}

const std::string& JsonValue::as_string() const
{
    if (!is_string())
    {
        throw JsonTypeException("string", json_type_name(type()));
    }
    return std::get<detail::Box<std::string>>(data).get();
}

const JsonArray& JsonValue::as_array() const
{
    if (!is_array())
    {
        throw JsonTypeException("array", json_type_name(type()));
    }
    return std::get<detail::Box<JsonArray>>(data).get();
}

JsonArray& JsonValue::as_array()
{
    if (!is_array())
    {
        throw JsonTypeException("array", json_type_name(type()));
    }
    return std::get<detail::Box<JsonArray>>(data).get();
}

const JsonObject& JsonValue::as_object() const
{
    if (!is_object())
    {
        throw JsonTypeException("object", json_type_name(type()));
    }
    return std::get<detail::Box<JsonObject>>(data).get();
}

JsonObject& JsonValue::as_object()
{
    if (!is_object())
    {
        throw JsonTypeException("object", json_type_name(type()));
    }
    return std::get<detail::Box<JsonObject>>(data).get();
}

std::optional<bool> JsonValue::try_as_bool() const noexcept
{
    if (is_bool())
    {
        return std::get<bool>(data);
    }
    return std::nullopt;
}

std::optional<std::int64_t> JsonValue::try_as_int() const noexcept
{
    if (is_int())
    {
        return std::get<std::int64_t>(data);
    }
    if (is_uint())
    {
        const std::uint64_t val = std::get<std::uint64_t>(data);
        if (val <= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
        {
            return static_cast<std::int64_t>(val);
        }
    }
    return std::nullopt;
}

std::optional<std::uint64_t> JsonValue::try_as_uint() const noexcept
{
    if (is_uint())
    {
        return std::get<std::uint64_t>(data);
    }
    if (is_int())
    {
        const std::int64_t val = std::get<std::int64_t>(data);
        if (val >= 0)
        {
            return static_cast<std::uint64_t>(val);
        }
    }
    return std::nullopt;
}

std::optional<double> JsonValue::try_as_double() const noexcept
{
    if (is_double())
    {
        return std::get<double>(data);
    }
    if (is_int())
    {
        return static_cast<double>(std::get<std::int64_t>(data));
    }
    if (is_uint())
    {
        return static_cast<double>(std::get<std::uint64_t>(data));
    }
    return std::nullopt;
}

std::optional<std::string> JsonValue::try_as_string() const
{
    if (is_string())
    {
        return std::get<detail::Box<std::string>>(data).get();
    }
    return std::nullopt;
}

std::size_t JsonValue::size() const
{
    if (is_array())
    {
        return std::get<detail::Box<JsonArray>>(data)->size();
    }
    if (is_object())
    {
        return std::get<detail::Box<JsonObject>>(data)->size();
    }
    throw JsonTypeException("array or object", json_type_name(type()));
}

bool JsonValue::empty() const
{
    return size() == 0;
}

bool JsonValue::contains(const std::string& key) const
{
    if (!is_object())
    {
        return false;
    }
    return std::get<detail::Box<JsonObject>>(data)->contains(key);
}

const JsonValue& JsonValue::at(const std::string& key) const
{
    return as_object().at(key);
}

JsonValue& JsonValue::at(const std::string& key)
{
    return as_object().at(key);
}

const JsonValue& JsonValue::at(std::size_t index) const
{
    const auto& arr = as_array();
    if (index >= arr.size())
    {
        throw JsonIndexOutOfRangeException(index, arr.size());
    }
    return arr[index];
}

JsonValue& JsonValue::at(std::size_t index)
{
    auto& arr = as_array();
    if (index >= arr.size())
    {
        throw JsonIndexOutOfRangeException(index, arr.size());
    }
    return arr[index];
}

const JsonValue& JsonValue::operator[](std::size_t index) const
{
    return at(index);
}

const JsonValue& JsonValue::at_pointer(std::string_view pointer) const
{
    return *resolve_pointer_impl(this, pointer);
}

JsonValue& JsonValue::at_pointer(std::string_view pointer)
{
    return *resolve_pointer_impl(this, pointer);
}

bool JsonValue::contains_pointer(std::string_view pointer) const
{
    try
    {
        (void)at_pointer(pointer);
        return true;
    }
    catch (const JsonException&)
    {
        return false;
    }
}

void JsonValue::set(const std::string& key, JsonValue value)
{
    as_object().insert_or_assign(key, std::move(value));
}

void JsonValue::push_back(JsonValue value)
{
    as_array().push_back(std::move(value));
}

bool JsonValue::operator==(const JsonValue& other) const
{
    if (is_int() && other.is_uint())
    {
        const std::int64_t a = std::get<std::int64_t>(data);
        const std::uint64_t b = std::get<std::uint64_t>(other.data);
        return a >= 0 && static_cast<std::uint64_t>(a) == b;
    }
    if (is_uint() && other.is_int())
    {
        const std::uint64_t a = std::get<std::uint64_t>(data);
        const std::int64_t b = std::get<std::int64_t>(other.data);
        return b >= 0 && a == static_cast<std::uint64_t>(b);
    }
    return data == other.data;
}

bool JsonValue::operator!=(const JsonValue& other) const
{
    return !(*this == other);
}

} // namespace json
