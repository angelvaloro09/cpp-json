#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include "JsonEncoding.hpp"
#include "JsonValue.hpp"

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
