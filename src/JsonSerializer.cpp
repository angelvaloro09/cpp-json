#include "json/JsonValue.hpp"
#include "json/JsonWriter.hpp"

#include <fstream>
#include <ostream>
#include <string>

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
