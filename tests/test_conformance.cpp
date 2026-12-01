#include "json/Json.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace
{

void expect_accept(std::string_view name, std::string_view input, const json::JsonParseOptions& opts = {})
{
    try
    {
        (void)json::JsonParser::parse(input, opts);
    }
    catch (const std::exception& e)
    {
        std::cerr << "[FAIL] Expected ACCEPT for case '" << name << "', got: " << e.what() << "\n";
        std::abort();
    }
}

void expect_reject(std::string_view name, std::string_view input, const json::JsonParseOptions& opts = {})
{
    try
    {
        (void)json::JsonParser::parse(input, opts);
    }
    catch (const json::JsonParseException&)
    {
        return;
    }
    catch (const std::exception& e)
    {
        std::cerr << "[FAIL] Expected JsonParseException for case '" << name
                  << "', got other exception: " << e.what() << "\n";
        std::abort();
    }

    std::cerr << "[FAIL] Expected REJECT for case '" << name << "', but input was accepted.\n";
    std::abort();
}

void test_conformance_accept()
{
    expect_accept("y_empty_array", "[]");
    expect_accept("y_empty_object", "{}");
    expect_accept("y_empty_string", "\"\"");
    expect_accept("y_root_null", "null");
    expect_accept("y_root_true", "true");
    expect_accept("y_root_false", "false");
    expect_accept("y_root_int", "42");
    expect_accept("y_root_neg_zero", "-0");
    expect_accept("y_whitespace_surrounding", " \t\r\n [ 1 , 2 ] \r\n\t ");

    // Boundary numbers
    expect_accept("y_int64_min", "-9223372036854775808");
    expect_accept("y_int64_max", "9223372036854775807");
    expect_accept("y_uint64_max", "18446744073709551615");
    expect_accept("y_double_tiny", "1e-308");
    expect_accept("y_double_huge", "1e308");
    expect_accept("y_double_frac_exp", "-123.456E+12");

    // Escapes & Unicode
    expect_accept("y_all_basic_escapes", R"("\"\\\/\b\f\n\r\t")");
    expect_accept("y_surrogate_pair_g_clef", R"("\uD834\uDD1E")");
    expect_accept("y_unicode_noncharacter_ffff", R"("\uFFFF")");
    expect_accept("y_unicode_nul_escape", R"("\u0000")");
    expect_accept("y_utf8_bom", "\xEF\xBB\xBF{\"ok\":true}");

    // Deep nesting up to max_depth (64)
    std::string depth_64(64, '[');
    depth_64.append("1");
    depth_64.append(64, ']');
    expect_accept("y_depth_64", depth_64);

    // Duplicate object keys: last wins per common RFC 8259 practice
    const json::JsonValue dup = json::JsonParser::parse(R"({"a":1,"a":2})");
    assert(dup.at("a").as_int() == 2);
    assert(dup.size() == 1);

    // Insertion order preserved & order-independent equality
    const json::JsonValue p1 = json::JsonParser::parse(R"({"z":1,"a":2,"m":3})");
    const json::JsonValue p2 = json::JsonParser::parse(R"({"a":2,"m":3,"z":1})");
    assert(p1 == p2);
    assert(p1.dump() == R"({"z":1,"a":2,"m":3})");
}

void test_conformance_reject()
{
    expect_reject("n_empty_input", "");
    expect_reject("n_only_whitespace", "   \n\t\r ");
    expect_reject("n_leading_comma", "[,1]");
    expect_reject("n_trailing_comma_array", "[1,]");
    expect_reject("n_trailing_comma_object", "{\"a\":1,}");
    expect_reject("n_double_comma", "[1,,2]");
    expect_reject("n_missing_colon", "{\"a\" 1}");
    expect_reject("n_numeric_key", "{1:2}");
    expect_reject("n_single_quoted_string", "'hello'");
    expect_reject("n_single_quoted_key", "{'a':1}");
    expect_reject("n_unquoted_key", "{a:1}");

    // Numbers rejected by RFC 8259
    expect_reject("n_leading_plus", "+1");
    expect_reject("n_leading_zero_int", "01");
    expect_reject("n_neg_leading_zero", "-01");
    expect_reject("n_lone_minus", "-");
    expect_reject("n_leading_dot", ".5");
    expect_reject("n_neg_leading_dot", "-.5");
    expect_reject("n_trailing_dot", "1.");
    expect_reject("n_incomplete_exp", "1e");
    expect_reject("n_incomplete_exp_plus", "1e+");
    expect_reject("n_hex_number", "0x10");
    expect_reject("n_nan_literal", "NaN");
    expect_reject("n_infinity_literal", "Infinity");

    // Strings & escapes
    expect_reject("n_unclosed_string", "\"abc");
    expect_reject("n_unescaped_tab", "\"a\tb\"");
    expect_reject("n_unescaped_newline", "\"a\nb\"");
    expect_reject("n_unescaped_nul", std::string_view("\"a\0b\"", 5));
    expect_reject("n_invalid_escape_x", "\"\\x41\"");
    expect_reject("n_invalid_escape_a", "\"\\a\"");
    expect_reject("n_incomplete_u4", "\"\\u123\"");
    expect_reject("n_invalid_u4_hex", "\"\\u12G4\"");
    expect_reject("n_lone_high_surrogate", "\"\\uD800\"");
    expect_reject("n_lone_low_surrogate", "\"\\uDC00\"");
    expect_reject("n_high_surrogate_followed_by_bmp", "\"\\uD800\\u0041\"");

    // Raw UTF-8 validation
    expect_reject("n_utf8_lone_cont", "\"\x80\"");
    expect_reject("n_utf8_overlong_2", "\"\xC0\x80\"");
    expect_reject("n_utf8_overlong_3", "\"\xE0\x80\xAF\"");
    expect_reject("n_utf8_surrogate", "\"\xED\xA0\x80\"");
    expect_reject("n_utf8_above_max", "\"\xF4\x90\x80\x80\"");
    expect_reject("n_utf8_ff", "\"\xFF\"");
    expect_reject("n_utf8_truncated", "\"\xF0\x9F\x9A\"");

    // Structural & trailing data
    expect_reject("n_unclosed_array", "[1, 2");
    expect_reject("n_unclosed_object", "{\"a\": 1");
    expect_reject("n_extra_bracket", "[1]]");
    expect_reject("n_mismatched_close", "[1}");
    expect_reject("n_trailing_value", "1 2");
    expect_reject("n_trailing_garbage", "{} garbage");

    // Depth overflow (65 > default 64)
    std::string depth_65(65, '[');
    depth_65.append("1");
    depth_65.append(65, ']');
    expect_reject("n_depth_65", depth_65);
}

} // namespace

int main()
{
    test_conformance_accept();
    test_conformance_reject();

    std::cout << "All cpp-json conformance tests passed.\n";
    return 0;
}
