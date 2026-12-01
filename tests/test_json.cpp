#ifdef CPP_JSON_AMALGAMATED
#include "json.hpp"
#else
#include "json/Json.hpp"
#include "json/JsonCodec.hpp"
#endif

#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

struct TestNamedResource
{
    std::string name;
    std::string url;
};

struct TestPokemonTypeSlot
{
    int slot;
    TestNamedResource type;
};

struct TestPokemonSprites
{
    std::optional<std::string> front_default;
    std::optional<std::string> front_shiny;
};

JSON_DEFINE_TYPE(TestNamedResource, name, url);
JSON_DEFINE_TYPE(TestPokemonTypeSlot, slot, type);
JSON_DEFINE_TYPE(TestPokemonSprites, front_default, front_shiny);

struct TestOptionalConfig
{
    int id;
    std::optional<std::string> nickname;
    std::optional<int> rank;
};

JSON_DEFINE_TYPE_OMIT_NULLS(TestOptionalConfig, id, nickname, rank);

class TestPokemon
{
private:
    int id_;
    std::string name_;
    int weight_;
    std::optional<int> base_experience_;
    TestPokemonSprites sprites_;
    std::vector<TestPokemonTypeSlot> types_;

public:
    TestPokemon(
        int id,
        std::string name,
        int weight,
        std::optional<int> base_experience,
        TestPokemonSprites sprites,
        std::vector<TestPokemonTypeSlot> types)
        : id_(id),
          name_(std::move(name)),
          weight_(weight),
          base_experience_(base_experience),
          sprites_(std::move(sprites)),
          types_(std::move(types))
    {
    }

    int id() const noexcept { return id_; }
    const std::string& name() const noexcept { return name_; }
    int weight() const noexcept { return weight_; }
    const std::optional<int>& base_experience() const noexcept { return base_experience_; }
    const TestPokemonSprites& sprites() const noexcept { return sprites_; }
    const std::vector<TestPokemonTypeSlot>& types() const noexcept { return types_; }
};

namespace json
{

template <>
struct JsonCodec<TestPokemon>
{
    static TestPokemon from_json(const JsonValue& j)
    {
        return TestPokemon(
            j.at("id").as<int>(),
            j.at("name").as<std::string>(),
            j.at("weight").as<int>(),
            j.contains("base_experience")
                ? j.at("base_experience").as<std::optional<int>>()
                : std::nullopt,
            j.at("sprites").as<TestPokemonSprites>(),
            j.at("types").as<std::vector<TestPokemonTypeSlot>>()
        );
    }

    static JsonValue to_json(const TestPokemon& p)
    {
        return JsonValue::object({
            {"id", p.id()},
            {"name", p.name()},
            {"weight", p.weight()},
            {"base_experience", json::to_json(p.base_experience())},
            {"sprites", json::to_json(p.sprites())},
            {"types", json::to_json(p.types())}
        });
    }
};

} // namespace json

namespace
{

void test_primitives()
{
    assert(json::JsonParser::parse("null").is_null());
    assert(json::JsonParser::parse("true").as_bool() == true);
    assert(json::JsonParser::parse("false").as_bool() == false);

    const auto int_val = json::JsonParser::parse("-42");
    assert(int_val.is_int());
    assert(int_val.as_int() == -42);
    assert(int_val.as_double() == -42.0);

    const auto dbl_val = json::JsonParser::parse("3.5e2");
    assert(dbl_val.is_double());
    assert(!dbl_val.is_int());
    assert(dbl_val.as_double() == 350.0);

    const auto str_val = json::JsonParser::parse("\"hola\\n\\\"mundo\\\"\"");
    assert(str_val.is_string());
    assert(str_val.as_string() == "hola\n\"mundo\"");

    // Ensure const char* constructor does not convert implicitly to bool
    json::JsonValue lit("texto");
    assert(lit.is_string());
    assert(!lit.is_bool());
    assert(lit.as_string() == "texto");
}

void test_uint64_support()
{
    const std::string max_u64_str = "18446744073709551615";
    const auto u64_val = json::JsonParser::parse(max_u64_str);
    assert(u64_val.is_uint());
    assert(!u64_val.is_int());
    assert(u64_val.is_number());
    assert(u64_val.as_uint() == std::numeric_limits<std::uint64_t>::max());
    assert(!u64_val.try_as_int().has_value());
    assert(u64_val.dump() == max_u64_str);

    // Cross-type integer equality & conversions
    const json::JsonValue signed_five(5);
    const json::JsonValue unsigned_five(5u);
    assert(signed_five == unsigned_five);
    assert(signed_five.as_uint() == 5u);
    assert(unsigned_five.as_int() == 5);
    assert(unsigned_five.try_get<int>().value() == 5);
    assert(signed_five.try_get<unsigned int>().value() == 5u);

    // Negative int must fail as_uint()
    const json::JsonValue neg(-1);
    assert(!neg.try_as_uint().has_value());
    bool neg_threw = false;
    try
    {
        (void)neg.as_uint();
    }
    catch (const json::JsonTypeException&)
    {
        neg_threw = true;
    }
    assert(neg_threw);

    // uint64 above INT64_MAX must fail as_int()
    bool int_overflow_threw = false;
    try
    {
        (void)u64_val.as_int();
    }
    catch (const json::JsonTypeException&)
    {
        int_overflow_threw = true;
    }
    assert(int_overflow_threw);
}

void test_utf8_and_unicode_escapes()
{
    const auto utf8 = json::JsonParser::parse(R"({"vértices": "Árbol ñ 🚀"})");
    assert(utf8.at("vértices").as_string() == "Árbol ñ 🚀");

    // BMP \u00E9 ('é') + surrogate pair \uD83D\uDE80 (U+1F680 rocket emoji)
    const auto escaped = json::JsonParser::parse(R"({"txt":"v\u00E9rtices \uD83D\uDE80"})");
    const std::string expected = "v\xC3\xA9rtices \xF0\x9F\x9A\x80";
    assert(escaped.at("txt").as_string() == expected);

    // Strict raw UTF-8 validation in parse_string()
    auto expect_invalid_utf8 = [](std::string_view raw_json)
    {
        bool threw = false;
        try
        {
            (void)json::JsonParser::parse(raw_json);
        }
        catch (const json::JsonParseException&)
        {
            threw = true;
        }
        assert(threw);
    };

    expect_invalid_utf8("\"\x80\"");             // lone continuation byte
    expect_invalid_utf8("\"\xC0\xAF\"");         // overlong 2-byte
    expect_invalid_utf8("\"\xE0\x80\xAF\"");     // overlong 3-byte
    expect_invalid_utf8("\"\xED\xA0\x80\"");     // UTF-16 surrogate encoded in UTF-8
    expect_invalid_utf8("\"\xF4\x90\x80\x80\""); // > U+10FFFF
    expect_invalid_utf8("\"\xE2\x82\"");         // truncated 3-byte
}

void test_encodings_and_ascii_dump()
{
    const std::string utf8_json = R"({"key":"vértices € 🚀"})";
    const json::JsonValue original = json::JsonParser::parse(utf8_json);

    // dump_ascii escapes all non-ASCII characters while preserving round-trip equality
    const std::string ascii = original.dump_ascii();
    for (unsigned char ch : ascii)
    {
        assert(ch < 0x80u);
    }
    assert(ascii.find("\\u00e9") != std::string::npos);
    assert(ascii.find("\\u20ac") != std::string::npos);
    assert(ascii.find("\\ud83d\\ude80") != std::string::npos);
    assert(json::JsonParser::parse(ascii) == original);

    // UTF-16 LE / BE with & without BOM
    const std::string u16le_bom = original.dump_encoded(json::JsonEncoding::Utf16Le, -1, true);
    assert(json::detect_encoding(u16le_bom) == json::JsonEncoding::Utf16Le);
    assert(json::JsonParser::parse_bytes(u16le_bom) == original);

    const std::string u16be_nobom = original.dump_encoded(json::JsonEncoding::Utf16Be, -1, false);
    assert(json::detect_encoding(u16be_nobom) == json::JsonEncoding::Utf16Be);
    assert(json::JsonParser::parse_bytes(u16be_nobom) == original);

    // UTF-32 LE / BE
    const std::string u32le = original.dump_encoded(json::JsonEncoding::Utf32Le, -1, true);
    assert(json::detect_encoding(u32le) == json::JsonEncoding::Utf32Le);
    assert(json::JsonParser::parse_bytes(u32le) == original);

    const std::string u32be = original.dump_encoded(json::JsonEncoding::Utf32Be, -1, false);
    assert(json::detect_encoding(u32be) == json::JsonEncoding::Utf32Be);
    assert(json::JsonParser::parse_bytes(u32be) == original);

    // Latin-1 input ("vértices")
    const std::string latin1_raw = "{\"k\":\"v\xE9rtices\"}";
    const json::JsonValue from_latin1 = json::JsonParser::parse_bytes(
        latin1_raw,
        json::JsonEncoding::Latin1);
    assert(from_latin1.at("k").as_string() == "vértices");

    // Windows-1252 input (0x80 == Euro sign U+20AC)
    const std::string cp1252_raw = "{\"price\":\"\x80" "100\"}";
    const json::JsonValue from_cp1252 = json::JsonParser::parse_bytes(
        cp1252_raw,
        json::JsonEncoding::Windows1252);
    assert(from_cp1252.at("price").as_string() == "€100");
}

void test_graph_adjacency_matrix_and_pointers()
{
    const std::string raw = R"({
        "grafo": {
            "dirigido": false,
            "ponderado": true
        },
        "vértices": [
            {"id": 0, "nombre": "A"},
            {"id": 1, "nombre": "B"},
            {"id": 2, "nombre": "C"},
            {"id": 3, "nombre": "D"}
        ],
        "matriz_adyacencia": [
            [null, 2, 3, null],
            [2, null, null, 7],
            [3, null, null, 4],
            [null, 7, 2, null]
        ],
        "a/b": {
            "~tilde": 99
        }
    })";

    const json::JsonValue root = json::JsonParser::parse(raw);

    const json::JsonValue& grafo = root.at("grafo");
    assert(grafo.at("dirigido").as_bool() == false);
    assert(grafo.at("ponderado").as_bool() == true);
    assert(grafo.get_or<std::string>("etiqueta", "Sin nombre") == "Sin nombre");
    assert(grafo.get_or<bool>("dirigido", true) == false);

    // JSON Pointer (RFC 6901)
    assert(root.at_pointer("") == root);
    assert(root.at_pointer("/grafo/dirigido").as_bool() == false);
    assert(root.at_pointer("/vértices/0/nombre").as_string() == "A");
    assert(root.at_pointer("/matriz_adyacencia/0/1").as_int() == 2);
    assert(root.at_pointer("/a~1b/~0tilde").as_int() == 99);
    assert(root.contains_pointer("/vértices/3/id"));
    assert(!root.contains_pointer("/vértices/09/id")); // leading zero forbidden in RFC 6901
    assert(!root.contains_pointer("/missing/key"));

    bool bad_ptr = false;
    try
    {
        (void)root.at_pointer("no_leading_slash");
    }
    catch (const json::JsonException&)
    {
        bad_ptr = true;
    }
    assert(bad_ptr);

    // Nested STL matrix extraction via JsonCodec
    const auto matrix = root.at("matriz_adyacencia")
                            .as<std::vector<std::vector<std::optional<int>>>>();
    assert(matrix.size() == 4);
    assert(!matrix[0][0].has_value());
    assert(matrix[0][1].value() == 2);
    assert(matrix[1][3].value() == 7);
    assert(!matrix[2][1].has_value());
}

void test_class_codec_pokeapi_style()
{
    const std::string poke_json = R"({
        "id": 25,
        "name": "pikachu",
        "weight": 60,
        "base_experience": null,
        "ignored_extra_field": [1, 2, 3],
        "sprites": {
            "front_default": "https://img.example.com/25.png"
        },
        "types": [
            {
                "slot": 1,
                "type": {
                    "name": "electric",
                    "url": "https://pokeapi.co/api/v2/type/13/"
                }
            }
        ]
    })";

    const json::JsonValue doc = json::JsonParser::parse(poke_json);
    const TestPokemon pikachu = doc.as<TestPokemon>();

    assert(pikachu.id() == 25);
    assert(pikachu.name() == "pikachu");
    assert(pikachu.weight() == 60);
    assert(!pikachu.base_experience().has_value());
    assert(pikachu.sprites().front_default.value() == "https://img.example.com/25.png");
    assert(!pikachu.sprites().front_shiny.has_value());
    assert(pikachu.types().size() == 1);
    assert(pikachu.types()[0].slot == 1);
    assert(pikachu.types()[0].type.name == "electric");

    // Round-trip class -> JsonValue -> class
    const json::JsonValue encoded = json::to_json(pikachu);
    const TestPokemon decoded = encoded.as<TestPokemon>();
    assert(decoded.id() == pikachu.id());
    assert(decoded.name() == pikachu.name());
    assert(decoded.types()[0].type.url == pikachu.types()[0].type.url);

    // try_as<T>() returns nullopt on mismatched schema without throwing
    const json::JsonValue wrong = json::JsonValue::object({{"id", "not-an-int"}});
    assert(!wrong.try_as<TestPokemon>().has_value());

    // std::array<int, 3> and std::map<std::string, int>
    const auto arr = json::JsonParser::parse("[10, 20, 30]").as<std::array<int, 3>>();
    assert(arr[0] == 10 && arr[2] == 30);

    const auto mp = json::JsonParser::parse(R"({"a":1,"b":2})").as<std::map<std::string, int>>();
    assert(mp.at("a") == 1 && mp.at("b") == 2);
}

void test_strict_errors_and_diagnostics()
{
    bool threw = false;
    try
    {
        (void)json::JsonParser::parse("{\n  \"a\": [1, 2,]\n}");
    }
    catch (const json::JsonParseException& e)
    {
        threw = true;
        assert(e.line() == 2);
        assert(e.column() == 13);
    }
    assert(threw);

    auto expect_parse_error = [](std::string_view bad_json)
    {
        bool caught = false;
        try
        {
            (void)json::JsonParser::parse(bad_json);
        }
        catch (const json::JsonParseException&)
        {
            caught = true;
        }
        assert(caught);
    };

    expect_parse_error("{\"a\": 1,}");            // trailing comma in object
    expect_parse_error("// comment\n{}");         // comment in strict mode
    expect_parse_error("01");                     // leading zero
    expect_parse_error("+5");                     // leading plus
    expect_parse_error("1.");                     // trailing dot
    expect_parse_error(".5");                     // leading dot
    expect_parse_error("{\"a\": 1} extra");       // trailing token
    expect_parse_error("\"\\uD800\"");            // lone high surrogate
    expect_parse_error("\"\\uDC00\"");            // lone low surrogate
    expect_parse_error("\"line\nbreak\"");        // unescaped control char

    json::JsonParseOptions depth_opts;
    depth_opts.max_depth = 3;
    bool depth_threw = false;
    try
    {
        (void)json::JsonParser::parse("[[[[]]]]", depth_opts);
    }
    catch (const json::JsonParseException&)
    {
        depth_threw = true;
    }
    assert(depth_threw);
}

void test_relaxed_opt_in_mode()
{
    const std::string relaxed = R"({
        // line comment
        "grafo": {
            "dirigido": false,
            "ponderado": true, /* block comment */
        },
        "datos": [1, 2,],
    })";

    json::JsonParseOptions opts;
    opts.allow_comments = true;
    opts.allow_trailing_commas = true;

    const json::JsonValue doc = json::JsonParser::parse(relaxed, opts);
    assert(doc.at("grafo").at("dirigido").as_bool() == false);
    assert(doc.at("grafo").at("ponderado").as_bool() == true);
    assert(doc.at("datos").size() == 2);
    assert(doc.at("datos")[1].as_int() == 2);
}

void test_access_exceptions()
{
    const json::JsonValue obj = json::JsonValue::object({
        {"nombre", "A"},
        {"lista", json::JsonValue::array({10, 20})}
    });

    bool key_threw = false;
    try
    {
        (void)obj.at("inexistente");
    }
    catch (const json::JsonKeyNotFoundException& e)
    {
        key_threw = true;
        assert(e.key() == "inexistente");
    }
    assert(key_threw);

    bool type_threw = false;
    try
    {
        (void)obj.at("nombre").as_int();
    }
    catch (const json::JsonTypeException& e)
    {
        type_threw = true;
        assert(e.expected_type() == "integer");
        assert(e.actual_type() == "string");
    }
    assert(type_threw);

    bool index_threw = false;
    try
    {
        (void)obj.at("lista").at(5);
    }
    catch (const json::JsonIndexOutOfRangeException& e)
    {
        index_threw = true;
        assert(e.index() == 5);
        assert(e.size() == 2);
    }
    assert(index_threw);
}

void test_serialization_and_round_trip()
{
    const json::JsonValue original = json::JsonValue::object({
        {"dirigido", false},
        {"etiqueta", "línea 1\n\"cita\"\t\\"},
        {"nodos", json::JsonValue::array({"A", "B", "C"})},
        {"peso_extra", nullptr},
        {"pi", 3.14159}
    });

    const std::string compact = original.dump();
    const std::string pretty = original.dump(2);

    assert(compact.find('\n') == std::string::npos);
    assert(pretty.find('\n') != std::string::npos);

    const json::JsonValue parsed_compact = json::JsonParser::parse(compact);
    const json::JsonValue parsed_pretty = json::JsonParser::parse(pretty);

    assert(parsed_compact == original);
    assert(parsed_pretty == original);

    bool nan_threw = false;
    try
    {
        json::JsonValue bad(std::numeric_limits<double>::quiet_NaN());
        (void)bad.dump();
    }
    catch (const json::JsonException&)
    {
        nan_threw = true;
    }
    assert(nan_threw);
}

void test_parse_file()
{
    const std::string path = "build/test_sample.json";
    {
        std::ofstream out(path, std::ios::binary);
        assert(out.is_open());
        out << R"({"vértices":[{"id":0,"nombre":"A"}]})";
    }

    const json::JsonValue doc = json::JsonParser::parse_file(path);
    assert(doc.at("vértices")[0].at("nombre").as_string() == "A");
    std::remove(path.c_str());

    bool missing_threw = false;
    try
    {
        (void)json::JsonParser::parse_file("build/does_not_exist_12345.json");
    }
    catch (const json::JsonFileException& e)
    {
        missing_threw = true;
        assert(e.path() == "build/does_not_exist_12345.json");
    }
    assert(missing_threw);
}

void test_double_roundtrip_and_serialize_options()
{
    // Preserve Double type on round-trip (1.0 -> "1.0", not "1")
    assert(json::JsonValue(1.0).dump() == "1.0");
    assert(json::JsonValue(0.0).dump() == "0.0");
    assert(json::JsonValue(-0.0).dump() == "-0.0");
    const json::JsonValue reparsed_one = json::JsonParser::parse(json::JsonValue(1.0).dump());
    assert(reparsed_one.is_double());
    assert(reparsed_one.as_double() == 1.0);

    // Tab indentation + escape_solidus + escape_non_ascii
    const json::JsonValue doc = json::JsonValue::object({
        {"html", "</script>"},
        {"texto", "vértice"}
    });

    json::JsonSerializeOptions opts;
    opts.indent = 1;
    opts.indent_char = '\t';
    opts.escape_solidus = true;
    opts.escape_non_ascii = true;

    const std::string out = doc.dump(opts);
    assert(out.find("\t\"html\": \"<\\/script>\"") != std::string::npos);
    assert(out.find("\\u00e9") != std::string::npos);
    assert(json::JsonParser::parse(out) == doc);

    // NonFinitePolicy::Null vs Throw
    const json::JsonValue with_nan = json::JsonValue::array({
        1.5,
        std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::infinity()
    });
    json::JsonSerializeOptions null_opts;
    null_opts.non_finite = json::NonFinitePolicy::Null;
    assert(with_nan.dump(null_opts) == "[1.5,null,null]");
}

void test_stream_and_file_dump()
{
    const json::JsonValue doc = json::JsonValue::object({
        {"dirigido", false},
        {"nodos", json::JsonValue::array({"A", "B"})}
    });

    std::ostringstream oss;
    oss << doc;
    assert(oss.str() == doc.dump());

    std::ostringstream pretty_oss;
    json::JsonSerializeOptions opts;
    opts.indent = 2;
    doc.dump_to(pretty_oss, opts);
    assert(pretty_oss.str() == doc.dump(2));

    const std::string out_path = "build/test_output_dump.json";
    doc.dump_to_file(out_path, opts);
    const json::JsonValue loaded = json::JsonParser::parse_file(out_path);
    assert(loaded == doc);
    std::remove(out_path.c_str());

    bool bad_dir_threw = false;
    try
    {
        doc.dump_to_file("build/nonexistent_dir_xyz/file.json");
    }
    catch (const json::JsonFileException& e)
    {
        bad_dir_threw = true;
        assert(e.path() == "build/nonexistent_dir_xyz/file.json");
    }
    assert(bad_dir_threw);
}

void test_omit_nulls_codec()
{
    TestOptionalConfig cfg{7, std::nullopt, 3};
    const json::JsonValue j = json::to_json(cfg);
    assert(j.at("id").as<int>() == 7);
    assert(!j.contains("nickname")); // omitted when nullopt
    assert(j.at("rank").as<int>() == 3);

    const TestOptionalConfig restored = j.as<TestOptionalConfig>();
    assert(restored.id == 7);
    assert(!restored.nickname.has_value());
    assert(restored.rank.value() == 3);

    json::JsonValue manual = json::JsonValue::object();
    json::write_optional_field(manual, "a", std::optional<int>(std::nullopt), true);
    json::write_optional_field(manual, "b", std::optional<int>(std::nullopt), false);
    json::write_optional_field(manual, "c", std::optional<int>(42), true);
    assert(!manual.contains("a"));
    assert(manual.at("b").is_null());
    assert(manual.at("c").as_int() == 42);
}

void test_streaming_writer()
{
    std::ostringstream oss;
    json::JsonWriter writer(oss, 2);
    writer.begin_object()
          .key("dirigido").value(false)
          .key("nombre").value("Grafo A")
          .key("nodos").begin_array().value("A").value("B").end_array()
          .key("vacio").begin_object().end_object()
          .key("extra").value(nullptr)
          .key("sub").value(json::JsonValue::object({{"peso", 5}}))
          .end_object();
    writer.finish();
    assert(writer.is_complete());

    const json::JsonValue parsed = json::JsonParser::parse(oss.str());
    assert(parsed.at("dirigido").as_bool() == false);
    assert(parsed.at("nombre").as_string() == "Grafo A");
    assert(parsed.at("nodos").size() == 2);
    assert(parsed.at("vacio").empty());
    assert(parsed.at("extra").is_null());
    assert(parsed.at("sub").at("peso").as_int() == 5);

    // const char* overload writes string, not bool
    std::string direct;
    json::JsonWriter str_writer(direct);
    str_writer.begin_array().value("texto").value(true).value(1.0).end_array();
    str_writer.finish();
    assert(direct == R"(["texto",true,1.0])");

    // NonFinitePolicy::Null in JsonWriter
    std::string nan_out;
    json::JsonSerializeOptions null_opts;
    null_opts.non_finite = json::NonFinitePolicy::Null;
    json::JsonWriter nan_writer(nan_out, null_opts);
    nan_writer.value(std::numeric_limits<double>::quiet_NaN());
    nan_writer.finish();
    assert(nan_out == "null");

    // Invalid state transitions must throw JsonException
    auto expect_writer_error = [](auto fn)
    {
        bool threw = false;
        try
        {
            fn();
        }
        catch (const json::JsonException&)
        {
            threw = true;
        }
        assert(threw);
    };

    expect_writer_error([]()
    {
        std::string s;
        json::JsonWriter w(s);
        w.begin_array().key("bad");
    });

    expect_writer_error([]()
    {
        std::string s;
        json::JsonWriter w(s);
        w.begin_object().value(1);
    });

    expect_writer_error([]()
    {
        std::string s;
        json::JsonWriter w(s);
        w.begin_object().end_array();
    });

    expect_writer_error([]()
    {
        std::string s;
        json::JsonWriter w(s);
        w.begin_object().key("k").end_object();
    });

    expect_writer_error([]()
    {
        std::string s;
        json::JsonWriter w(s);
        w.begin_object();
        w.finish();
    });

    expect_writer_error([]()
    {
        std::string s;
        json::JsonWriter w(s);
        w.value(1).value(2);
    });
}

void test_compact_layout_and_insertion_order()
{
    static_assert(
        sizeof(void*) != 8 || sizeof(json::JsonValue) == 16,
        "JsonValue must stay compact (16 bytes on 64-bit)");

    // Insertion order preserved in JsonObject and default dump()
    const json::JsonValue obj = json::JsonParser::parse(R"({"z":1,"a":2,"m":3})");
    assert(obj.dump() == R"({"z":1,"a":2,"m":3})");

    // sort_keys = true sorts lexicographically on demand
    json::JsonSerializeOptions sorted_opts;
    sorted_opts.sort_keys = true;
    assert(obj.dump(sorted_opts) == R"({"a":2,"m":3,"z":1})");

    // Order-independent equality per RFC 8259
    const json::JsonValue reordered = json::JsonParser::parse(R"({"a":2,"m":3,"z":1})");
    assert(obj == reordered);
    assert(obj.as_object() == reordered.as_object());

    // emplace vs insert_or_assign vs erase
    json::JsonObject mutable_obj;
    assert(mutable_obj.emplace("first", 10).second == true);
    assert(mutable_obj.emplace("first", 99).second == false);
    assert(mutable_obj.at("first").as_int() == 10);
    assert(mutable_obj.insert_or_assign("first", 20).second == false);
    assert(mutable_obj.at("first").as_int() == 20);
    assert(mutable_obj.erase("first") == 1);
    assert(mutable_obj.erase("first") == 0);
}

} // namespace

int main()
{
    test_primitives();
    test_uint64_support();
    test_utf8_and_unicode_escapes();
    test_encodings_and_ascii_dump();
    test_graph_adjacency_matrix_and_pointers();
    test_class_codec_pokeapi_style();
    test_strict_errors_and_diagnostics();
    test_relaxed_opt_in_mode();
    test_access_exceptions();
    test_serialization_and_round_trip();
    test_parse_file();
    test_double_roundtrip_and_serialize_options();
    test_stream_and_file_dump();
    test_omit_nulls_codec();
    test_streaming_writer();
    test_compact_layout_and_insertion_order();

    std::cout << "All cpp-json tests passed.\n";
    return 0;
}
