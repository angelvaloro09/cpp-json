#include "json/JsonWriter.hpp"
#include "json/JsonExceptions.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <ostream>
#include <system_error>

namespace json
{
namespace
{

void append_hex4(std::string& out, std::uint16_t code_unit)
{
    static constexpr char hex_digits[] = "0123456789abcdef";
    out.append("\\u");
    out.push_back(hex_digits[(code_unit >> 12) & 0x0Fu]);
    out.push_back(hex_digits[(code_unit >> 8) & 0x0Fu]);
    out.push_back(hex_digits[(code_unit >> 4) & 0x0Fu]);
    out.push_back(hex_digits[code_unit & 0x0Fu]);
}

bool decode_utf8_at(std::string_view str, std::size_t& idx, std::uint32_t& cp) noexcept
{
    const unsigned char b0 = static_cast<unsigned char>(str[idx]);
    if (b0 <= 0x7Fu)
    {
        cp = b0;
        ++idx;
        return true;
    }

    auto is_cont = [](unsigned char b) noexcept -> bool
    {
        return (b & 0xC0u) == 0x80u;
    };

    if (b0 >= 0xC2u && b0 <= 0xDFu && idx + 1 < str.size())
    {
        const unsigned char b1 = static_cast<unsigned char>(str[idx + 1]);
        if (!is_cont(b1))
        {
            return false;
        }
        cp = ((static_cast<std::uint32_t>(b0) & 0x1Fu) << 6) |
             (static_cast<std::uint32_t>(b1) & 0x3Fu);
        idx += 2;
        return true;
    }

    if (b0 >= 0xE0u && b0 <= 0xEFu && idx + 2 < str.size())
    {
        const unsigned char b1 = static_cast<unsigned char>(str[idx + 1]);
        const unsigned char b2 = static_cast<unsigned char>(str[idx + 2]);
        if (!is_cont(b1) || !is_cont(b2) ||
            (b0 == 0xE0u && b1 < 0xA0u) ||
            (b0 == 0xEDu && b1 >= 0xA0u))
        {
            return false;
        }
        cp = ((static_cast<std::uint32_t>(b0) & 0x0Fu) << 12) |
             ((static_cast<std::uint32_t>(b1) & 0x3Fu) << 6) |
             (static_cast<std::uint32_t>(b2) & 0x3Fu);
        idx += 3;
        return true;
    }

    if (b0 >= 0xF0u && b0 <= 0xF4u && idx + 3 < str.size())
    {
        const unsigned char b1 = static_cast<unsigned char>(str[idx + 1]);
        const unsigned char b2 = static_cast<unsigned char>(str[idx + 2]);
        const unsigned char b3 = static_cast<unsigned char>(str[idx + 3]);
        if (!is_cont(b1) || !is_cont(b2) || !is_cont(b3) ||
            (b0 == 0xF0u && b1 < 0x90u) ||
            (b0 == 0xF4u && b1 > 0x8Fu))
        {
            return false;
        }
        cp = ((static_cast<std::uint32_t>(b0) & 0x07u) << 18) |
             ((static_cast<std::uint32_t>(b1) & 0x3Fu) << 12) |
             ((static_cast<std::uint32_t>(b2) & 0x3Fu) << 6) |
             (static_cast<std::uint32_t>(b3) & 0x3Fu);
        idx += 4;
        return true;
    }

    return false;
}

JsonSerializeOptions make_indent_options(int indent) noexcept
{
    JsonSerializeOptions opts;
    opts.indent = indent;
    return opts;
}

} // namespace

JsonWriter::JsonWriter(std::ostream& out, const JsonSerializeOptions& opts)
    : stream_out(&out), options(opts)
{
    init_writer();
}

JsonWriter::JsonWriter(std::ostream& out, int indent)
    : JsonWriter(out, make_indent_options(indent))
{
}

JsonWriter::JsonWriter(std::string& out, const JsonSerializeOptions& opts)
    : string_out(&out), options(opts)
{
    init_writer();
}

JsonWriter::JsonWriter(std::string& out, int indent)
    : JsonWriter(out, make_indent_options(indent))
{
}

void JsonWriter::init_writer()
{
    if (options.encoding != JsonEncoding::Utf8 && options.encoding != JsonEncoding::Auto)
    {
        throw JsonException("JsonWriter only supports UTF-8 output directly");
    }
    if (options.indent >= 0 && options.indent_char != ' ' && options.indent_char != '\t')
    {
        throw JsonException("JsonSerializeOptions::indent_char must be ' ' or '\\t'");
    }
    if (options.include_bom && !bom_written)
    {
        write_raw("\xEF\xBB\xBF");
        bom_written = true;
    }
}

void JsonWriter::write_raw(std::string_view text)
{
    if (text.empty())
    {
        return;
    }
    if (stream_out != nullptr)
    {
        stream_out->write(text.data(), static_cast<std::streamsize>(text.size()));
    }
    else if (string_out != nullptr)
    {
        string_out->append(text);
    }
}

void JsonWriter::write_char(char ch)
{
    if (stream_out != nullptr)
    {
        stream_out->put(ch);
    }
    else if (string_out != nullptr)
    {
        string_out->push_back(ch);
    }
}

void JsonWriter::write_indent(std::size_t depth)
{
    if (options.indent < 0)
    {
        return;
    }
    write_char('\n');
    const std::size_t count = static_cast<std::size_t>(options.indent) * depth;
    if (count == 0)
    {
        return;
    }
    if (string_out != nullptr)
    {
        string_out->append(count, options.indent_char);
        return;
    }
    std::string pad(count, options.indent_char);
    write_raw(pad);
}

void JsonWriter::prepare_value_slot()
{
    if (stack.empty())
    {
        if (root_started)
        {
            throw JsonException("JsonWriter already wrote a root value");
        }
        root_started = true;
        return;
    }

    ContainerState& top = stack.back();
    if (top.is_object)
    {
        if (!top.expecting_value)
        {
            throw JsonException("JsonWriter expected object key before value");
        }
        if (options.indent >= 0)
        {
            write_char(' ');
        }
    }
    else
    {
        if (top.count > 0)
        {
            write_char(',');
        }
        write_indent(stack.size());
    }
}

void JsonWriter::complete_value_slot()
{
    if (stack.empty())
    {
        root_finished = true;
        return;
    }

    ContainerState& top = stack.back();
    top.expecting_value = false;
    ++top.count;
}

void JsonWriter::write_escaped_string(std::string_view text)
{
    static constexpr char hex_digits[] = "0123456789abcdef";

    std::string escaped;
    escaped.reserve(text.size() + 2);
    escaped.push_back('"');

    for (std::size_t i = 0; i < text.size();)
    {
        const unsigned char ch = static_cast<unsigned char>(text[i]);
        switch (ch)
        {
            case '"':
                escaped.append("\\\"");
                ++i;
                break;
            case '\\':
                escaped.append("\\\\");
                ++i;
                break;
            case '\b':
                escaped.append("\\b");
                ++i;
                break;
            case '\f':
                escaped.append("\\f");
                ++i;
                break;
            case '\n':
                escaped.append("\\n");
                ++i;
                break;
            case '\r':
                escaped.append("\\r");
                ++i;
                break;
            case '\t':
                escaped.append("\\t");
                ++i;
                break;
            case '/':
                if (options.escape_solidus)
                {
                    escaped.append("\\/");
                }
                else
                {
                    escaped.push_back('/');
                }
                ++i;
                break;
            default:
                if (ch < 0x20u)
                {
                    escaped.append("\\u00");
                    escaped.push_back(hex_digits[(ch >> 4) & 0x0Fu]);
                    escaped.push_back(hex_digits[ch & 0x0Fu]);
                    ++i;
                }
                else if (options.escape_non_ascii && ch >= 0x80u)
                {
                    std::uint32_t cp = 0;
                    if (!decode_utf8_at(text, i, cp))
                    {
                        throw JsonException("Cannot ASCII-escape invalid UTF-8 string");
                    }
                    if (cp <= 0xFFFFu)
                    {
                        append_hex4(escaped, static_cast<std::uint16_t>(cp));
                    }
                    else
                    {
                        const std::uint32_t adjusted = cp - 0x10000u;
                        const std::uint16_t high = static_cast<std::uint16_t>(0xD800u + (adjusted >> 10));
                        const std::uint16_t low = static_cast<std::uint16_t>(0xDC00u + (adjusted & 0x3FFu));
                        append_hex4(escaped, high);
                        append_hex4(escaped, low);
                    }
                }
                else
                {
                    escaped.push_back(static_cast<char>(ch));
                    ++i;
                }
                break;
        }
    }

    escaped.push_back('"');
    write_raw(escaped);
}

void JsonWriter::write_double(double val)
{
    if (!std::isfinite(val))
    {
        if (options.non_finite == NonFinitePolicy::Null)
        {
            write_raw("null");
            return;
        }
        throw JsonException("Cannot serialize non-finite floating-point value (NaN/Inf)");
    }

    std::array<char, 64> buf{};
    const auto res = std::to_chars(buf.data(), buf.data() + buf.size(), val);
    if (res.ec != std::errc())
    {
        throw JsonException("Failed to serialize double value");
    }

    const std::string_view formatted(buf.data(), static_cast<std::size_t>(res.ptr - buf.data()));
    write_raw(formatted);

    if (formatted.find('.') == std::string_view::npos &&
        formatted.find('e') == std::string_view::npos &&
        formatted.find('E') == std::string_view::npos)
    {
        write_raw(".0");
    }
}

JsonWriter& JsonWriter::begin_object()
{
    prepare_value_slot();
    write_char('{');
    stack.push_back(ContainerState{true, 0, false});
    return *this;
}

JsonWriter& JsonWriter::end_object()
{
    if (stack.empty() || !stack.back().is_object)
    {
        throw JsonException("JsonWriter::end_object() called outside an object");
    }
    if (stack.back().expecting_value)
    {
        throw JsonException("JsonWriter::end_object() called after key without a value");
    }

    const std::size_t count = stack.back().count;
    stack.pop_back();
    if (count > 0)
    {
        write_indent(stack.size());
    }
    write_char('}');
    complete_value_slot();
    return *this;
}

JsonWriter& JsonWriter::begin_array()
{
    prepare_value_slot();
    write_char('[');
    stack.push_back(ContainerState{false, 0, false});
    return *this;
}

JsonWriter& JsonWriter::end_array()
{
    if (stack.empty() || stack.back().is_object)
    {
        throw JsonException("JsonWriter::end_array() called outside an array");
    }

    const std::size_t count = stack.back().count;
    stack.pop_back();
    if (count > 0)
    {
        write_indent(stack.size());
    }
    write_char(']');
    complete_value_slot();
    return *this;
}

JsonWriter& JsonWriter::key(std::string_view name)
{
    if (stack.empty() || !stack.back().is_object)
    {
        throw JsonException("JsonWriter::key() called outside an object");
    }

    ContainerState& top = stack.back();
    if (top.expecting_value)
    {
        throw JsonException("JsonWriter::key() called twice without a value");
    }

    if (top.count > 0)
    {
        write_char(',');
    }
    write_indent(stack.size());
    write_escaped_string(name);
    write_char(':');
    top.expecting_value = true;
    return *this;
}

JsonWriter& JsonWriter::null_value()
{
    prepare_value_slot();
    write_raw("null");
    complete_value_slot();
    return *this;
}

JsonWriter& JsonWriter::value(std::nullptr_t)
{
    return null_value();
}

JsonWriter& JsonWriter::value(bool val)
{
    prepare_value_slot();
    write_raw(val ? "true" : "false");
    complete_value_slot();
    return *this;
}

JsonWriter& JsonWriter::value(int val)
{
    return value(static_cast<std::int64_t>(val));
}

JsonWriter& JsonWriter::value(unsigned int val)
{
    return value(static_cast<std::uint64_t>(val));
}

JsonWriter& JsonWriter::value(std::int64_t val)
{
    prepare_value_slot();
    std::array<char, 32> buf{};
    const auto res = std::to_chars(buf.data(), buf.data() + buf.size(), val);
    if (res.ec != std::errc())
    {
        throw JsonException("Failed to serialize integer value");
    }
    write_raw(std::string_view(buf.data(), static_cast<std::size_t>(res.ptr - buf.data())));
    complete_value_slot();
    return *this;
}

JsonWriter& JsonWriter::value(std::uint64_t val)
{
    prepare_value_slot();
    std::array<char, 32> buf{};
    const auto res = std::to_chars(buf.data(), buf.data() + buf.size(), val);
    if (res.ec != std::errc())
    {
        throw JsonException("Failed to serialize unsigned integer value");
    }
    write_raw(std::string_view(buf.data(), static_cast<std::size_t>(res.ptr - buf.data())));
    complete_value_slot();
    return *this;
}

JsonWriter& JsonWriter::value(double val)
{
    prepare_value_slot();
    write_double(val);
    complete_value_slot();
    return *this;
}

JsonWriter& JsonWriter::value(const char* val)
{
    if (val == nullptr)
    {
        return null_value();
    }
    return value(std::string_view(val));
}

JsonWriter& JsonWriter::value(std::string_view val)
{
    prepare_value_slot();
    write_escaped_string(val);
    complete_value_slot();
    return *this;
}

JsonWriter& JsonWriter::value(const std::string& val)
{
    return value(std::string_view(val));
}

JsonWriter& JsonWriter::value(const JsonValue& val)
{
    switch (val.type())
    {
        case JsonType::Null:
            return null_value();
        case JsonType::Boolean:
            return value(val.as_bool());
        case JsonType::Integer:
            return value(val.as_int());
        case JsonType::UnsignedInteger:
            return value(val.as_uint());
        case JsonType::Double:
            return value(val.as_double());
        case JsonType::String:
            return value(val.as_string());
        case JsonType::Array:
        {
            begin_array();
            for (const JsonValue& elem : val.as_array())
            {
                value(elem);
            }
            return end_array();
        }
        case JsonType::Object:
        {
            begin_object();
            const JsonObject& obj = val.as_object();
            if (options.sort_keys)
            {
                std::vector<const JsonObject::value_type*> sorted;
                sorted.reserve(obj.size());
                for (const auto& entry : obj)
                {
                    sorted.push_back(&entry);
                }
                std::sort(
                    sorted.begin(),
                    sorted.end(),
                    [](const JsonObject::value_type* a, const JsonObject::value_type* b)
                    {
                        return a->first < b->first;
                    });
                for (const auto* entry : sorted)
                {
                    key(entry->first);
                    value(entry->second);
                }
            }
            else
            {
                for (const auto& entry : obj)
                {
                    key(entry.first);
                    value(entry.second);
                }
            }
            return end_object();
        }
    }
    return *this;
}

void JsonWriter::finish()
{
    if (!is_complete())
    {
        throw JsonException("JsonWriter::finish() called before JSON document is complete");
    }
}

bool JsonWriter::is_complete() const noexcept
{
    return root_finished && stack.empty();
}

} // namespace json
