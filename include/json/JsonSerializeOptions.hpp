#pragma once

#include "JsonEncoding.hpp"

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
