#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>
#include "JsonSerializeOptions.hpp"
#include "JsonValue.hpp"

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
