#include "json/JsonParser.hpp"

#include <charconv>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>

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
