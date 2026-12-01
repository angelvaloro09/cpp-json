#include "json/JsonEncoding.hpp"
#include "json/JsonExceptions.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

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
