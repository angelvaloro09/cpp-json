#pragma once

#include <string>
#include <string_view>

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
