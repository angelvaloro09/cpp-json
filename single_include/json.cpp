// Amalgamated implementation unit for cpp-json

#include "json.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <limits>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>

// --- JsonEncoding.cpp ---
namespace json
{
namespace
{

constexpr std::array<std::uint16_t, 32> cp1252_table = {
    0x20ACu, 0x0081u, 0x201Au, 0x0192u, 0x201Eu, 0x2026u, 0x2020u, 0x2021u,
    0x02C6u, 0x2030u, 0x0160u, 0x2039u, 0x0152u, 0x008Du, 0x017Du, 0x008Fu,
    0x0090u, 0x2018u, 0x2019u, 0x201Cu, 0x201Du, 0x2022u, 0x2013u, 0x2014u,
    0x02DCu, 0x2122u, 0x0161u, 0x203Au, 0x0153u, 0x009Du, 0x017Eu, 0x0178u
};

void append_utf8_codepoint(std::string& out, std::uint32_t codepoint)
{
    if (codepoint <= 0x7Fu)
    {
        out.push_back(static_cast<char>(codepoint));
    }
    else if (codepoint <= 0x7FFu)
    {
        out.push_back(static_cast<char>(0xC0u | ((codepoint >> 6) & 0x1Fu)));
        out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    }
    else if (codepoint <= 0xFFFFu)
    {
        out.push_back(static_cast<char>(0xE0u | ((codepoint >> 12) & 0x0Fu)));
        out.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    }
    else
    {
        out.push_back(static_cast<char>(0xF0u | ((codepoint >> 18) & 0x07u)));
        out.push_back(static_cast<char>(0x80u | ((codepoint >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    }
}

bool decode_next_utf8(
    std::string_view bytes,
    std::size_t& index,
    std::uint32_t& codepoint) noexcept
{
    if (index >= bytes.size())
    {
        return false;
    }

    const unsigned char b0 = static_cast<unsigned char>(bytes[index]);
    if (b0 <= 0x7Fu)
    {
        codepoint = b0;
        ++index;
        return true;
    }

    auto is_cont = [](unsigned char b) noexcept -> bool
    {
        return (b & 0xC0u) == 0x80u;
    };

    if (b0 >= 0xC2u && b0 <= 0xDFu)
    {
        if (index + 1 >= bytes.size())
        {
            return false;
        }
        const unsigned char b1 = static_cast<unsigned char>(bytes[index + 1]);
        if (!is_cont(b1))
        {
            return false;
        }
        codepoint = ((static_cast<std::uint32_t>(b0) & 0x1Fu) << 6) |
                    (static_cast<std::uint32_t>(b1) & 0x3Fu);
        index += 2;
        return true;
    }

    if (b0 >= 0xE0u && b0 <= 0xEFu)
    {
        if (index + 2 >= bytes.size())
        {
            return false;
        }
        const unsigned char b1 = static_cast<unsigned char>(bytes[index + 1]);
        const unsigned char b2 = static_cast<unsigned char>(bytes[index + 2]);
        if (!is_cont(b1) || !is_cont(b2))
        {
            return false;
        }
        if (b0 == 0xE0u && b1 < 0xA0u)
        {
            return false; // Overlong encoding
        }
        if (b0 == 0xEDu && b1 >= 0xA0u)
        {
            return false; // UTF-16 surrogate range U+D800..U+DFFF
        }
        codepoint = ((static_cast<std::uint32_t>(b0) & 0x0Fu) << 12) |
                    ((static_cast<std::uint32_t>(b1) & 0x3Fu) << 6) |
                    (static_cast<std::uint32_t>(b2) & 0x3Fu);
        index += 3;
        return true;
    }

    if (b0 >= 0xF0u && b0 <= 0xF4u)
    {
        if (index + 3 >= bytes.size())
        {
            return false;
        }
        const unsigned char b1 = static_cast<unsigned char>(bytes[index + 1]);
        const unsigned char b2 = static_cast<unsigned char>(bytes[index + 2]);
        const unsigned char b3 = static_cast<unsigned char>(bytes[index + 3]);
        if (!is_cont(b1) || !is_cont(b2) || !is_cont(b3))
        {
            return false;
        }
        if (b0 == 0xF0u && b1 < 0x90u)
        {
            return false; // Overlong encoding
        }
        if (b0 == 0xF4u && b1 > 0x8Fu)
        {
            return false; // Above U+10FFFF
        }
        codepoint = ((static_cast<std::uint32_t>(b0) & 0x07u) << 18) |
                    ((static_cast<std::uint32_t>(b1) & 0x3Fu) << 12) |
                    ((static_cast<std::uint32_t>(b2) & 0x3Fu) << 6) |
                    (static_cast<std::uint32_t>(b3) & 0x3Fu);
        index += 4;
        return true;
    }

    return false;
}

std::uint16_t read_u16(std::string_view bytes, std::size_t offset, bool little_endian) noexcept
{
    const unsigned char b0 = static_cast<unsigned char>(bytes[offset]);
    const unsigned char b1 = static_cast<unsigned char>(bytes[offset + 1]);
    return little_endian
        ? static_cast<std::uint16_t>(b0 | (static_cast<std::uint16_t>(b1) << 8))
        : static_cast<std::uint16_t>((static_cast<std::uint16_t>(b0) << 8) | b1);
}

std::uint32_t read_u32(std::string_view bytes, std::size_t offset, bool little_endian) noexcept
{
    const std::uint32_t b0 = static_cast<unsigned char>(bytes[offset]);
    const std::uint32_t b1 = static_cast<unsigned char>(bytes[offset + 1]);
    const std::uint32_t b2 = static_cast<unsigned char>(bytes[offset + 2]);
    const std::uint32_t b3 = static_cast<unsigned char>(bytes[offset + 3]);
    return little_endian
        ? (b0 | (b1 << 8) | (b2 << 16) | (b3 << 24))
        : ((b0 << 24) | (b1 << 16) | (b2 << 8) | b3);
}

void write_u16(std::string& out, std::uint16_t value, bool little_endian)
{
    if (little_endian)
    {
        out.push_back(static_cast<char>(value & 0xFFu));
        out.push_back(static_cast<char>((value >> 8) & 0xFFu));
    }
    else
    {
        out.push_back(static_cast<char>((value >> 8) & 0xFFu));
        out.push_back(static_cast<char>(value & 0xFFu));
    }
}

void write_u32(std::string& out, std::uint32_t value, bool little_endian)
{
    if (little_endian)
    {
        out.push_back(static_cast<char>(value & 0xFFu));
        out.push_back(static_cast<char>((value >> 8) & 0xFFu));
        out.push_back(static_cast<char>((value >> 16) & 0xFFu));
        out.push_back(static_cast<char>((value >> 24) & 0xFFu));
    }
    else
    {
        out.push_back(static_cast<char>((value >> 24) & 0xFFu));
        out.push_back(static_cast<char>((value >> 16) & 0xFFu));
        out.push_back(static_cast<char>((value >> 8) & 0xFFu));
        out.push_back(static_cast<char>(value & 0xFFu));
    }
}

std::string decode_utf16(std::string_view bytes, bool little_endian)
{
    if (bytes.size() >= 2)
    {
        const std::uint16_t bom = read_u16(bytes, 0, little_endian);
        if (bom == 0xFEFFu)
        {
            bytes.remove_prefix(2);
        }
    }

    if ((bytes.size() % 2) != 0)
    {
        throw JsonException("Invalid UTF-16 byte length (must be even)");
    }

    std::string out;
    out.reserve(bytes.size());

    for (std::size_t i = 0; i < bytes.size(); i += 2)
    {
        const std::uint16_t unit = read_u16(bytes, i, little_endian);
        if (unit >= 0xD800u && unit <= 0xDBFFu)
        {
            if (i + 2 >= bytes.size())
            {
                throw JsonException("Truncated UTF-16 surrogate pair");
            }
            const std::uint16_t low = read_u16(bytes, i + 2, little_endian);
            if (low < 0xDC00u || low > 0xDFFFu)
            {
                throw JsonException("Invalid UTF-16 low surrogate");
            }
            const std::uint32_t codepoint =
                0x10000u +
                ((static_cast<std::uint32_t>(unit) - 0xD800u) << 10) +
                (static_cast<std::uint32_t>(low) - 0xDC00u);
            append_utf8_codepoint(out, codepoint);
            i += 2;
        }
        else if (unit >= 0xDC00u && unit <= 0xDFFFu)
        {
            throw JsonException("Unexpected lone UTF-16 low surrogate");
        }
        else
        {
            append_utf8_codepoint(out, static_cast<std::uint32_t>(unit));
        }
    }
    return out;
}

std::string decode_utf32(std::string_view bytes, bool little_endian)
{
    if (bytes.size() >= 4)
    {
        const std::uint32_t bom = read_u32(bytes, 0, little_endian);
        if (bom == 0x0000FEFFu)
        {
            bytes.remove_prefix(4);
        }
    }

    if ((bytes.size() % 4) != 0)
    {
        throw JsonException("Invalid UTF-32 byte length (must be a multiple of 4)");
    }

    std::string out;
    out.reserve(bytes.size() / 2);

    for (std::size_t i = 0; i < bytes.size(); i += 4)
    {
        const std::uint32_t codepoint = read_u32(bytes, i, little_endian);
        if (codepoint > 0x10FFFFu || (codepoint >= 0xD800u && codepoint <= 0xDFFFu))
        {
            throw JsonException("Invalid Unicode codepoint in UTF-32 input");
        }
        append_utf8_codepoint(out, codepoint);
    }
    return out;
}

std::optional<unsigned char> encode_cp1252_byte(std::uint32_t codepoint) noexcept
{
    if (codepoint <= 0x7Fu || (codepoint >= 0xA0u && codepoint <= 0xFFu))
    {
        return static_cast<unsigned char>(codepoint);
    }
    for (std::size_t i = 0; i < cp1252_table.size(); ++i)
    {
        if (cp1252_table[i] == codepoint)
        {
            return static_cast<unsigned char>(0x80u + i);
        }
    }
    return std::nullopt;
}

} // namespace

JsonEncoding detect_encoding(std::string_view raw_bytes) noexcept
{
    auto byte_at = [&](std::size_t idx) noexcept -> unsigned char
    {
        return static_cast<unsigned char>(raw_bytes[idx]);
    };

    if (raw_bytes.size() >= 4)
    {
        const unsigned char b0 = byte_at(0);
        const unsigned char b1 = byte_at(1);
        const unsigned char b2 = byte_at(2);
        const unsigned char b3 = byte_at(3);

        if (b0 == 0xFFu && b1 == 0xFEu && b2 == 0x00u && b3 == 0x00u)
        {
            return JsonEncoding::Utf32Le;
        }
        if (b0 == 0x00u && b1 == 0x00u && b2 == 0xFEu && b3 == 0xFFu)
        {
            return JsonEncoding::Utf32Be;
        }
    }

    if (raw_bytes.size() >= 3 &&
        byte_at(0) == 0xEFu && byte_at(1) == 0xBBu && byte_at(2) == 0xBFu)
    {
        return JsonEncoding::Utf8;
    }

    if (raw_bytes.size() >= 2)
    {
        const unsigned char b0 = byte_at(0);
        const unsigned char b1 = byte_at(1);
        if (b0 == 0xFFu && b1 == 0xFEu)
        {
            return JsonEncoding::Utf16Le;
        }
        if (b0 == 0xFEu && b1 == 0xFFu)
        {
            return JsonEncoding::Utf16Be;
        }
    }

    // RFC 4627 null-byte pattern heuristic for BOM-less UTF-16 / UTF-32 JSON
    if (raw_bytes.size() >= 4)
    {
        const unsigned char b0 = byte_at(0);
        const unsigned char b1 = byte_at(1);
        const unsigned char b2 = byte_at(2);
        const unsigned char b3 = byte_at(3);

        if (b0 == 0x00u && b1 == 0x00u && b2 == 0x00u && b3 != 0x00u)
        {
            return JsonEncoding::Utf32Be;
        }
        if (b0 != 0x00u && b1 == 0x00u && b2 == 0x00u && b3 == 0x00u)
        {
            return JsonEncoding::Utf32Le;
        }
        if (b0 == 0x00u && b1 != 0x00u && b2 == 0x00u && b3 != 0x00u)
        {
            return JsonEncoding::Utf16Be;
        }
        if (b0 != 0x00u && b1 == 0x00u && b2 != 0x00u && b3 == 0x00u)
        {
            return JsonEncoding::Utf16Le;
        }
    }

    return JsonEncoding::Utf8;
}

bool is_valid_utf8(std::string_view bytes) noexcept
{
    std::size_t index = 0;
    std::uint32_t codepoint = 0;
    while (index < bytes.size())
    {
        if (!decode_next_utf8(bytes, index, codepoint))
        {
            return false;
        }
    }
    return true;
}

std::string to_utf8(std::string_view raw_bytes, JsonEncoding encoding)
{
    if (encoding == JsonEncoding::Auto)
    {
        encoding = detect_encoding(raw_bytes);
    }

    switch (encoding)
    {
        case JsonEncoding::Auto:
        case JsonEncoding::Utf8:
        {
            if (raw_bytes.size() >= 3 &&
                static_cast<unsigned char>(raw_bytes[0]) == 0xEFu &&
                static_cast<unsigned char>(raw_bytes[1]) == 0xBBu &&
                static_cast<unsigned char>(raw_bytes[2]) == 0xBFu)
            {
                raw_bytes.remove_prefix(3);
            }
            if (!is_valid_utf8(raw_bytes))
            {
                throw JsonException("Invalid UTF-8 byte sequence");
            }
            return std::string(raw_bytes);
        }

        case JsonEncoding::Utf16Le:
            return decode_utf16(raw_bytes, true);

        case JsonEncoding::Utf16Be:
            return decode_utf16(raw_bytes, false);

        case JsonEncoding::Utf32Le:
            return decode_utf32(raw_bytes, true);

        case JsonEncoding::Utf32Be:
            return decode_utf32(raw_bytes, false);

        case JsonEncoding::Latin1:
        {
            std::string out;
            out.reserve(raw_bytes.size());
            for (unsigned char ch : raw_bytes)
            {
                append_utf8_codepoint(out, static_cast<std::uint32_t>(ch));
            }
            return out;
        }

        case JsonEncoding::Windows1252:
        {
            std::string out;
            out.reserve(raw_bytes.size());
            for (unsigned char ch : raw_bytes)
            {
                const std::uint32_t cp = (ch >= 0x80u && ch <= 0x9Fu)
                    ? static_cast<std::uint32_t>(cp1252_table[ch - 0x80u])
                    : static_cast<std::uint32_t>(ch);
                append_utf8_codepoint(out, cp);
            }
            return out;
        }
    }

    return std::string(raw_bytes);
}

std::string from_utf8(
    std::string_view utf8,
    JsonEncoding target_encoding,
    bool include_bom)
{
    if (target_encoding == JsonEncoding::Auto)
    {
        target_encoding = JsonEncoding::Utf8;
    }

    if (!is_valid_utf8(utf8))
    {
        throw JsonException("Invalid UTF-8 byte sequence");
    }

    std::string out;
    if (include_bom)
    {
        switch (target_encoding)
        {
            case JsonEncoding::Utf8:
                out.push_back(static_cast<char>(0xEFu));
                out.push_back(static_cast<char>(0xBBu));
                out.push_back(static_cast<char>(0xBFu));
                break;
            case JsonEncoding::Utf16Le:
                write_u16(out, 0xFEFFu, true);
                break;
            case JsonEncoding::Utf16Be:
                write_u16(out, 0xFEFFu, false);
                break;
            case JsonEncoding::Utf32Le:
                write_u32(out, 0x0000FEFFu, true);
                break;
            case JsonEncoding::Utf32Be:
                write_u32(out, 0x0000FEFFu, false);
                break;
            case JsonEncoding::Auto:
            case JsonEncoding::Latin1:
            case JsonEncoding::Windows1252:
                break;
        }
    }

    if (target_encoding == JsonEncoding::Utf8)
    {
        out.append(utf8);
        return out;
    }

    std::size_t index = 0;
    std::uint32_t cp = 0;
    while (index < utf8.size())
    {
        if (!decode_next_utf8(utf8, index, cp))
        {
            throw JsonException("Invalid UTF-8 byte sequence");
        }

        switch (target_encoding)
        {
            case JsonEncoding::Utf16Le:
            case JsonEncoding::Utf16Be:
            {
                const bool le = (target_encoding == JsonEncoding::Utf16Le);
                if (cp <= 0xFFFFu)
                {
                    write_u16(out, static_cast<std::uint16_t>(cp), le);
                }
                else
                {
                    const std::uint32_t adjusted = cp - 0x10000u;
                    const std::uint16_t high = static_cast<std::uint16_t>(0xD800u + (adjusted >> 10));
                    const std::uint16_t low = static_cast<std::uint16_t>(0xDC00u + (adjusted & 0x3FFu));
                    write_u16(out, high, le);
                    write_u16(out, low, le);
                }
                break;
            }

            case JsonEncoding::Utf32Le:
                write_u32(out, cp, true);
                break;

            case JsonEncoding::Utf32Be:
                write_u32(out, cp, false);
                break;

            case JsonEncoding::Latin1:
                if (cp > 0xFFu)
                {
                    throw JsonException("Unicode codepoint cannot be represented in Latin-1");
                }
                out.push_back(static_cast<char>(static_cast<unsigned char>(cp)));
                break;

            case JsonEncoding::Windows1252:
            {
                const auto encoded = encode_cp1252_byte(cp);
                if (!encoded.has_value())
                {
                    throw JsonException("Unicode codepoint cannot be represented in Windows-1252");
                }
                out.push_back(static_cast<char>(*encoded));
                break;
            }

            case JsonEncoding::Auto:
            case JsonEncoding::Utf8:
                break;
        }
    }

    return out;
}

} // namespace json

// --- JsonValue.cpp ---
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

// --- JsonParser.cpp ---
namespace json
{
namespace
{

void append_utf8(std::string& out, std::uint32_t codepoint)
{
    if (codepoint <= 0x7Fu)
    {
        out.push_back(static_cast<char>(codepoint));
    }
    else if (codepoint <= 0x7FFu)
    {
        out.push_back(static_cast<char>(0xC0u | ((codepoint >> 6) & 0x1Fu)));
        out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    }
    else if (codepoint <= 0xFFFFu)
    {
        out.push_back(static_cast<char>(0xE0u | ((codepoint >> 12) & 0x0Fu)));
        out.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    }
    else
    {
        out.push_back(static_cast<char>(0xF0u | ((codepoint >> 18) & 0x07u)));
        out.push_back(static_cast<char>(0x80u | ((codepoint >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    }
}

bool is_digit(char ch) noexcept
{
    return ch >= '0' && ch <= '9';
}

bool is_whitespace(char ch) noexcept
{
    return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r';
}

class Parser
{
private:
    std::string_view input;
    JsonParseOptions options;
    std::size_t pos = 0;
    std::size_t line = 1;
    std::size_t column = 1;

    bool at_end() const noexcept
    {
        return pos >= input.size();
    }

    char peek() const noexcept
    {
        return at_end() ? '\0' : input[pos];
    }

    char peek_next() const noexcept
    {
        return (pos + 1 < input.size()) ? input[pos + 1] : '\0';
    }

    char advance() noexcept
    {
        const char ch = input[pos++];
        if (ch == '\n')
        {
            ++line;
            column = 1;
        }
        else
        {
            ++column;
        }
        return ch;
    }

    [[noreturn]] void fail(const std::string& message) const
    {
        throw JsonParseException(message, line, column, pos);
    }

    void skip_trivia()
    {
        while (!at_end())
        {
            const char ch = peek();
            if (is_whitespace(ch))
            {
                advance();
                continue;
            }

            if (options.allow_comments && ch == '/')
            {
                const char next = peek_next();
                if (next == '/')
                {
                    advance();
                    advance();
                    while (!at_end() && peek() != '\n')
                    {
                        advance();
                    }
                    continue;
                }
                if (next == '*')
                {
                    const std::size_t start_line = line;
                    const std::size_t start_col = column;
                    const std::size_t start_pos = pos;
                    advance();
                    advance();
                    bool closed = false;
                    while (!at_end())
                    {
                        if (peek() == '*' && peek_next() == '/')
                        {
                            advance();
                            advance();
                            closed = true;
                            break;
                        }
                        advance();
                    }
                    if (!closed)
                    {
                        throw JsonParseException(
                            "Unterminated block comment",
                            start_line,
                            start_col,
                            start_pos);
                    }
                    continue;
                }
            }

            break;
        }
    }

    std::uint16_t parse_hex4()
    {
        std::uint16_t value = 0;
        for (int i = 0; i < 4; ++i)
        {
            if (at_end())
            {
                fail("Incomplete \\uXXXX escape sequence");
            }
            const char ch = advance();
            value = static_cast<std::uint16_t>(value << 4);
            if (ch >= '0' && ch <= '9')
            {
                value = static_cast<std::uint16_t>(value | static_cast<std::uint16_t>(ch - '0'));
            }
            else if (ch >= 'a' && ch <= 'f')
            {
                value = static_cast<std::uint16_t>(value | static_cast<std::uint16_t>(ch - 'a' + 10));
            }
            else if (ch >= 'A' && ch <= 'F')
            {
                value = static_cast<std::uint16_t>(value | static_cast<std::uint16_t>(ch - 'A' + 10));
            }
            else
            {
                fail("Invalid hexadecimal digit in \\uXXXX escape sequence");
            }
        }
        return value;
    }

    std::string parse_string()
    {
        if (peek() != '"')
        {
            fail("Expected '\"'");
        }
        advance();

        std::string result;
        while (!at_end())
        {
            const char ch = advance();
            if (ch == '"')
            {
                return result;
            }

            if (static_cast<unsigned char>(ch) < 0x20u)
            {
                fail("Unescaped control character in string");
            }

            if (ch != '\\')
            {
                const unsigned char b0 = static_cast<unsigned char>(ch);
                if (b0 <= 0x7Fu)
                {
                    result.push_back(ch);
                    continue;
                }

                auto read_cont = [&]() -> unsigned char
                {
                    if (at_end())
                    {
                        fail("Truncated UTF-8 sequence in string");
                    }
                    const unsigned char bx = static_cast<unsigned char>(advance());
                    if ((bx & 0xC0u) != 0x80u)
                    {
                        fail("Invalid UTF-8 continuation byte in string");
                    }
                    return bx;
                };

                if (b0 >= 0xC2u && b0 <= 0xDFu)
                {
                    const unsigned char b1 = read_cont();
                    result.push_back(static_cast<char>(b0));
                    result.push_back(static_cast<char>(b1));
                }
                else if (b0 >= 0xE0u && b0 <= 0xEFu)
                {
                    const unsigned char b1 = read_cont();
                    const unsigned char b2 = read_cont();
                    if ((b0 == 0xE0u && b1 < 0xA0u) || (b0 == 0xEDu && b1 >= 0xA0u))
                    {
                        fail("Invalid UTF-8 sequence in string");
                    }
                    result.push_back(static_cast<char>(b0));
                    result.push_back(static_cast<char>(b1));
                    result.push_back(static_cast<char>(b2));
                }
                else if (b0 >= 0xF0u && b0 <= 0xF4u)
                {
                    const unsigned char b1 = read_cont();
                    const unsigned char b2 = read_cont();
                    const unsigned char b3 = read_cont();
                    if ((b0 == 0xF0u && b1 < 0x90u) || (b0 == 0xF4u && b1 > 0x8Fu))
                    {
                        fail("Invalid UTF-8 sequence in string");
                    }
                    result.push_back(static_cast<char>(b0));
                    result.push_back(static_cast<char>(b1));
                    result.push_back(static_cast<char>(b2));
                    result.push_back(static_cast<char>(b3));
                }
                else
                {
                    fail("Invalid UTF-8 leading byte in string");
                }
                continue;
            }

            if (at_end())
            {
                fail("Unterminated escape sequence in string");
            }

            const char esc = advance();
            switch (esc)
            {
                case '"':
                    result.push_back('"');
                    break;
                case '\\':
                    result.push_back('\\');
                    break;
                case '/':
                    result.push_back('/');
                    break;
                case 'b':
                    result.push_back('\b');
                    break;
                case 'f':
                    result.push_back('\f');
                    break;
                case 'n':
                    result.push_back('\n');
                    break;
                case 'r':
                    result.push_back('\r');
                    break;
                case 't':
                    result.push_back('\t');
                    break;
                case 'u':
                {
                    const std::uint16_t first = parse_hex4();
                    if (first >= 0xD800u && first <= 0xDBFFu)
                    {
                        if (at_end() || peek() != '\\' || peek_next() != 'u')
                        {
                            fail("High surrogate not followed by low surrogate");
                        }
                        advance();
                        advance();
                        const std::uint16_t second = parse_hex4();
                        if (second < 0xDC00u || second > 0xDFFFu)
                        {
                            fail("Invalid low surrogate code unit");
                        }
                        const std::uint32_t codepoint =
                            0x10000u +
                            ((static_cast<std::uint32_t>(first) - 0xD800u) << 10) +
                            (static_cast<std::uint32_t>(second) - 0xDC00u);
                        append_utf8(result, codepoint);
                    }
                    else if (first >= 0xDC00u && first <= 0xDFFFu)
                    {
                        fail("Unexpected lone low surrogate code unit");
                    }
                    else
                    {
                        append_utf8(result, static_cast<std::uint32_t>(first));
                    }
                    break;
                }
                default:
                    fail(std::string("Invalid escape sequence '\\") + esc + "'");
            }
        }

        fail("Unterminated string literal");
    }

    JsonValue parse_literal(std::string_view expected, JsonValue value)
    {
        for (char expected_ch : expected)
        {
            if (at_end() || peek() != expected_ch)
            {
                fail(std::string("Invalid literal (expected '") + std::string(expected) + "')");
            }
            advance();
        }
        return value;
    }

    JsonValue parse_number()
    {
        const std::size_t start_pos = pos;
        const std::size_t start_line = line;
        const std::size_t start_col = column;

        if (peek() == '-')
        {
            advance();
        }

        if (at_end() || !is_digit(peek()))
        {
            fail("Invalid number: expected digit");
        }

        if (peek() == '0')
        {
            advance();
            if (!at_end() && is_digit(peek()))
            {
                fail("Invalid number: leading zeros are not allowed");
            }
        }
        else
        {
            while (!at_end() && is_digit(peek()))
            {
                advance();
            }
        }

        bool is_float = false;
        if (!at_end() && peek() == '.')
        {
            is_float = true;
            advance();
            if (at_end() || !is_digit(peek()))
            {
                fail("Invalid number: expected digit after decimal point");
            }
            while (!at_end() && is_digit(peek()))
            {
                advance();
            }
        }

        if (!at_end() && (peek() == 'e' || peek() == 'E'))
        {
            is_float = true;
            advance();
            if (!at_end() && (peek() == '+' || peek() == '-'))
            {
                advance();
            }
            if (at_end() || !is_digit(peek()))
            {
                fail("Invalid number: expected digit in exponent");
            }
            while (!at_end() && is_digit(peek()))
            {
                advance();
            }
        }

        const char* begin = input.data() + start_pos;
        const char* end = input.data() + pos;

        if (!is_float)
        {
            std::int64_t int_val = 0;
            const auto res = std::from_chars(begin, end, int_val);
            if (res.ec == std::errc() && res.ptr == end)
            {
                return JsonValue(int_val);
            }
            if (res.ec == std::errc::result_out_of_range && input[start_pos] != '-')
            {
                std::uint64_t uint_val = 0;
                const auto ures = std::from_chars(begin, end, uint_val);
                if (ures.ec == std::errc() && ures.ptr == end)
                {
                    return JsonValue(uint_val);
                }
                if (ures.ec != std::errc::result_out_of_range)
                {
                    throw JsonParseException(
                        "Failed to parse unsigned integer",
                        start_line,
                        start_col,
                        start_pos);
                }
            }
            else if (res.ec != std::errc::result_out_of_range)
            {
                throw JsonParseException("Failed to parse integer", start_line, start_col, start_pos);
            }
        }

        double double_val = 0.0;
        const auto res = std::from_chars(begin, end, double_val);
        if (res.ec == std::errc::result_out_of_range)
        {
            throw JsonParseException("Number out of double range", start_line, start_col, start_pos);
        }
        if (res.ec != std::errc() || res.ptr != end)
        {
            throw JsonParseException("Failed to parse floating-point number", start_line, start_col, start_pos);
        }
        return JsonValue(double_val);
    }

    JsonValue parse_array(std::size_t depth)
    {
        if (depth >= options.max_depth)
        {
            fail("Maximum JSON nesting depth exceeded");
        }

        advance(); // '['
        skip_trivia();

        JsonArray arr;
        if (!at_end() && peek() == ']')
        {
            advance();
            return JsonValue(std::move(arr));
        }

        while (true)
        {
            arr.push_back(parse_value(depth + 1));
            skip_trivia();

            if (at_end())
            {
                fail("Unterminated array (expected ',' or ']')");
            }

            if (peek() == ']')
            {
                advance();
                return JsonValue(std::move(arr));
            }

            if (peek() != ',')
            {
                fail("Expected ',' or ']' in array");
            }
            const std::size_t comma_line = line;
            const std::size_t comma_col = column;
            const std::size_t comma_pos = pos;
            advance();
            skip_trivia();

            if (!at_end() && peek() == ']')
            {
                if (options.allow_trailing_commas)
                {
                    advance();
                    return JsonValue(std::move(arr));
                }
                throw JsonParseException(
                    "Trailing comma in array is not allowed",
                    comma_line,
                    comma_col,
                    comma_pos);
            }
        }
    }

    JsonValue parse_object(std::size_t depth)
    {
        if (depth >= options.max_depth)
        {
            fail("Maximum JSON nesting depth exceeded");
        }

        advance(); // '{'
        skip_trivia();

        JsonObject obj;
        if (!at_end() && peek() == '}')
        {
            advance();
            return JsonValue(std::move(obj));
        }

        while (true)
        {
            if (at_end() || peek() != '"')
            {
                fail("Expected string key in object");
            }
            std::string key = parse_string();
            skip_trivia();

            if (at_end() || peek() != ':')
            {
                fail("Expected ':' after object key");
            }
            advance();
            skip_trivia();

            JsonValue val = parse_value(depth + 1);
            obj.insert_or_assign(std::move(key), std::move(val));
            skip_trivia();

            if (at_end())
            {
                fail("Unterminated object (expected ',' or '}')");
            }

            if (peek() == '}')
            {
                advance();
                return JsonValue(std::move(obj));
            }

            if (peek() != ',')
            {
                fail("Expected ',' or '}' in object");
            }
            const std::size_t comma_line = line;
            const std::size_t comma_col = column;
            const std::size_t comma_pos = pos;
            advance();
            skip_trivia();

            if (!at_end() && peek() == '}')
            {
                if (options.allow_trailing_commas)
                {
                    advance();
                    return JsonValue(std::move(obj));
                }
                throw JsonParseException(
                    "Trailing comma in object is not allowed",
                    comma_line,
                    comma_col,
                    comma_pos);
            }
        }
    }

    JsonValue parse_value(std::size_t depth)
    {
        skip_trivia();
        if (at_end())
        {
            fail("Unexpected end of input");
        }

        const char ch = peek();
        switch (ch)
        {
            case 'n':
                return parse_literal("null", JsonValue(nullptr));
            case 't':
                return parse_literal("true", JsonValue(true));
            case 'f':
                return parse_literal("false", JsonValue(false));
            case '"':
                return JsonValue(parse_string());
            case '[':
                return parse_array(depth);
            case '{':
                return parse_object(depth);
            default:
                if (ch == '-' || is_digit(ch))
                {
                    return parse_number();
                }
                fail(std::string("Unexpected character '") + ch + "'");
        }
    }

public:
    Parser(std::string_view input_view, const JsonParseOptions& parse_options) noexcept
        : input(input_view), options(parse_options)
    {
    }

    JsonValue parse_document()
    {
        if (input.size() >= 3 &&
            static_cast<unsigned char>(input[0]) == 0xEFu &&
            static_cast<unsigned char>(input[1]) == 0xBBu &&
            static_cast<unsigned char>(input[2]) == 0xBFu)
        {
            pos = 3;
        }

        JsonValue root = parse_value(0);
        skip_trivia();
        if (!at_end())
        {
            fail("Unexpected trailing characters after JSON value");
        }
        return root;
    }
};

} // namespace

JsonValue JsonParser::parse(std::string_view input, const JsonParseOptions& options)
{
    Parser parser(input, options);
    return parser.parse_document();
}

JsonValue JsonParser::parse_bytes(
    std::string_view raw_bytes,
    JsonEncoding encoding,
    const JsonParseOptions& options)
{
    const std::string utf8 = to_utf8(raw_bytes, encoding);
    return parse(utf8, options);
}

JsonValue JsonParser::parse_file(
    const std::string& file_path,
    const JsonParseOptions& options,
    JsonEncoding encoding)
{
    std::ifstream file(file_path, std::ios::binary);
    if (!file.is_open())
    {
        throw JsonFileException(file_path, "cannot open file");
    }

    std::ostringstream buffer;
    buffer << file.rdbuf();
    if (file.bad())
    {
        throw JsonFileException(file_path, "I/O error while reading file");
    }

    return parse_bytes(buffer.str(), encoding, options);
}

} // namespace json

// --- JsonWriter.cpp ---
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

// --- JsonSerializer.cpp ---
namespace json
{

std::string JsonValue::dump(int indent) const
{
    JsonSerializeOptions opts;
    opts.indent = indent;
    return dump(opts);
}

std::string JsonValue::dump(const JsonSerializeOptions& options) const
{
    if (options.encoding == JsonEncoding::Utf8 || options.encoding == JsonEncoding::Auto)
    {
        std::string out;
        JsonWriter writer(out, options);
        writer.value(*this);
        writer.finish();
        return out;
    }

    JsonSerializeOptions utf8_opts = options;
    utf8_opts.encoding = JsonEncoding::Utf8;
    utf8_opts.include_bom = false;

    std::string utf8_out;
    JsonWriter writer(utf8_out, utf8_opts);
    writer.value(*this);
    writer.finish();

    return from_utf8(utf8_out, options.encoding, options.include_bom);
}

std::string JsonValue::dump_ascii(int indent) const
{
    JsonSerializeOptions opts;
    opts.indent = indent;
    opts.escape_non_ascii = true;
    return dump(opts);
}

std::string JsonValue::dump_encoded(
    JsonEncoding encoding,
    int indent,
    bool include_bom) const
{
    JsonSerializeOptions opts;
    opts.encoding = encoding;
    opts.indent = indent;
    opts.include_bom = include_bom;
    return dump(opts);
}

void JsonValue::dump_to(std::ostream& out, const JsonSerializeOptions& options) const
{
    if (options.encoding == JsonEncoding::Utf8 || options.encoding == JsonEncoding::Auto)
    {
        JsonWriter writer(out, options);
        writer.value(*this);
        writer.finish();
        return;
    }

    const std::string encoded = dump(options);
    out.write(encoded.data(), static_cast<std::streamsize>(encoded.size()));
}

void JsonValue::dump_to_file(
    const std::string& file_path,
    const JsonSerializeOptions& options) const
{
    std::ofstream file(file_path, std::ios::binary | std::ios::trunc);
    if (!file.is_open())
    {
        throw JsonFileException(file_path, "cannot open file for writing");
    }

    dump_to(file, options);
    file.flush();
    if (file.fail())
    {
        throw JsonFileException(file_path, "I/O error while writing file");
    }
}

std::ostream& operator<<(std::ostream& out, const JsonValue& value)
{
    value.dump_to(out);
    return out;
}

} // namespace json
