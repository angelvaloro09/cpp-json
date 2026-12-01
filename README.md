# cpp-json

A lightweight, zero-dependency **C++17** library for parsing, inspecting, mapping to C++ classes, and serializing JSON in strict compliance with **RFC 8259**.

## Table of Contents

- [Key Features](#key-features)
- [Why cpp-json?](#why-cpp-json)
- [Requirements](#requirements)
- [Building & Testing](#building--testing)
- [Quick Start](#quick-start)
- [Integrating into Your Project](#integrating-into-your-project)
- [Usage Guide](#usage-guide)
  - [Parsing Strings, Raw Bytes, and Files](#parsing-strings-raw-bytes-and-files)
  - [Character Encodings (UTF-8 / UTF-16 / UTF-32 / Latin-1 / Windows-1252)](#character-encodings-utf-8--utf-16--utf-32--latin-1--windows-1252)
  - [Strict vs. Relaxed Parsing](#strict-vs-relaxed-parsing)
  - [Type Inspection and Safe Extraction](#type-inspection-and-safe-extraction)
  - [Mapping JSON to Classes and STL Containers (JsonCodec)](#mapping-json-to-classes-and-stl-containers-jsoncodec)
  - [JSON Pointer (RFC 6901)](#json-pointer-rfc-6901)
  - [Constructing and Mutating Values](#constructing-and-mutating-values)
  - [Serialization & Streaming (JsonWriter)](#serialization--streaming-jsonwriter)
  - [Error Handling](#error-handling)
- [Benchmarks & Examples](#benchmarks--examples)
- [API Reference](#api-reference)
- [License](#license)

## Key Features

- **Pure C++17, Zero External Dependencies**: Uses only the C++17 standard library (`std::variant`, `std::optional`, `std::string_view`, `<charconv>`).
- **Compact Memory Footprint & Insertion Order**: `sizeof(JsonValue) == 16` bytes on 64-bit platforms; `JsonObject` stores entries in contiguous memory preserving insertion order (with optional `sort_keys` during serialization).
- **Explicit Numeric Types**: Distinguishes signed 64-bit integers (`std::int64_t`), unsigned 64-bit integers (`std::uint64_t`), and floating-point values (`double`) without silent truncation.
- **Safe, Explicit Accessors**:
  - `at()` throws descriptive exceptions on missing keys or out-of-range indices instead of silently inserting `null` entries.
  - `try_as_*()`, `try_get<T>()`, and `get_or<T>()` handle `null` or optional fields cleanly with `std::optional`.
- **Opt-In Class & STL Mapping (`<json/JsonCodec.hpp>`)**: Deserialize directly into STL containers (`std::vector`, `std::optional`, `std::array`, `std::map`, `std::unordered_map`) and custom classes/structs via `as<T>()` and `try_as<T>()`, without paying template compile-time costs when unused.
- **Multi-Encoding Support & Strict UTF-8**: Validates raw UTF-8 sequences per RFC 3629, decodes `\uXXXX` escapes (including UTF-16 surrogate pairs), and transcodes UTF-16 LE/BE, UTF-32 LE/BE, ISO-8859-1 (Latin-1), and Windows-1252 at the I/O boundary.
- **JSON Pointer (RFC 6901)**: Navigate nested documents concisely with `at_pointer()` and `contains_pointer()`.
- **Locale-Independent Numbers**: Parses and serializes numbers via `std::from_chars` / `std::to_chars`, unaffected by global C/C++ locale settings.
- **Strict RFC 8259 by Default**: Rejects trailing commas, comments, leading zeros, and trailing tokens by default, with opt-in `JsonParseOptions`.
- **Actionable Parse Diagnostics**: `JsonParseException` reports 1-based `line()`, 1-based `column()`, and 0-based `offset()`.
- **Compact, Pretty, Stream & File Serialization**: `dump()`, `dump_ascii()`, `dump_encoded()`, `dump_to()`, `dump_to_file()`, `operator<<`, `JsonSerializeOptions` (tab/space indent, `sort_keys`, `escape_solidus`, `NonFinitePolicy`), type-preserving `double` round-trip (`1.0` -> `"1.0"`), and DOM-less streaming `JsonWriter`.

## Why cpp-json?

| Aspect | `cpp-json` | `nlohmann/json` |
| :--- | :--- | :--- |
| **Compile times** | Precompiled static library (`libjson.a`) or slim 2-file amalgamation | ~25k-line template-heavy header recompiled per TU |
| **`sizeof(JsonValue)` (64-bit)** | **16 bytes** | 16 bytes (node pointers + `std::map` overhead per key) |
| **Object key order** | **Preserves insertion order** (with optional `sort_keys = true`) | Sorted (`std::map`) unless using separate `ordered_json` |
| **Safe missing-key lookup** | `at()` throws; `try_as<T>()` / `get_or<T>()` never mutate | Non-const `j["typo"]` silently inserts `null` |
| **Numeric safety** | `as_int()` never truncates `double`; `1.0` round-trips as `"1.0"` | `get<int>()` silently truncates `3.9` to `3` |
| **Encapsulated classes** | `JsonCodec<T>` supports constructors with invariants | Macros require default-constructible mutable fields |
| **Security & diagnostics** | Built-in `max_depth`, `line()`, `column()`, `offset()` | No `max_depth` in `parse()`, byte offset only |
| **Streaming & encodings** | DOM-less `JsonWriter` + UTF-16/32, Latin-1, Windows-1252 | UTF-8 only; no DOM-less streaming writer |

*(If you specifically need binary formats like CBOR/MessagePack/BSON or JSON Patch, `nlohmann/json` remains a great choice.)*

## Requirements

- A **C++17** compatible compiler (`g++`, `clang++`, or MSVC)
- GNU `make` and `ar`, **or** `cmake` (>= 3.14)

## Building & Testing

### Using Make

```bash
# Build static library (build/libjson.a)
make

# Build and run unit + RFC 8259 conformance tests
make test

# Build example programs
make examples

# Run throughput & memory-footprint benchmarks
make bench

# Generate and test the 2-file amalgamation (single_include/json.hpp + json.cpp)
make test-amalgamated

# Remove build artifacts
make clean
```

### Using CMake

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Quick Start

```cpp
#include <iostream>
#include <json/Json.hpp>

int main()
{
    const std::string raw = R"({
        "graph": { "directed": false, "weighted": true },
        "vertices": [
            { "id": 0, "name": "A" },
            { "id": 1, "name": "B" }
        ],
        "adjacency_matrix": [
            [null, 2],
            [2, null]
        ]
    })";

    // Parse strictly according to RFC 8259
    json::JsonValue root = json::JsonParser::parse(raw);

    const json::JsonValue& graph = root.at("graph");
    bool directed = graph.at("directed").as_bool();
    std::string label = graph.get_or<std::string>("label", "Untitled");

    // Navigate directly with JSON Pointer (RFC 6901)
    std::cout << "First vertex: " << root.at_pointer("/vertices/0/name").as_string() << "\n";

    const auto& matrix = root.at("adjacency_matrix").as_array();
    if (auto weight = matrix[0][1].try_as_int())
    {
        std::cout << "Edge (0 -> 1) weight = " << *weight
                  << ", directed = " << std::boolalpha << directed
                  << ", label = " << label << "\n";
    }

    // Build and serialize a JSON payload
    json::JsonValue summary = json::JsonValue::object({
        {"status", "ok"},
        {"node_count", root.at("vertices").size()},
        {"nodes", json::JsonValue::array({"A", "B"})},
        {"extra", nullptr}
    });

    std::cout << summary.dump(2) << "\n";
    return 0;
}
```

## Integrating into Your Project

### Repository Layout

```text
cpp-json/
├── include/json/      # Public C++17 headers (Json.hpp + opt-in JsonCodec.hpp)
├── src/               # Encoding, value model, parser, writer, and serializer
├── single_include/    # 2-file amalgamated distribution (json.hpp + json.cpp)
├── tests/             # Unit & RFC 8259 conformance tests
├── examples/          # Ready-to-compile example programs
├── benchmarks/        # Throughput & memory-footprint benchmark
├── docs/API.md        # Detailed API reference
├── CMakeLists.txt     # CMake / FetchContent build
└── Makefile           # Builds libjson.a, tests, examples, and benchmarks
```

### Option 1: CMake `FetchContent`

```cmake
include(FetchContent)
FetchContent_Declare(
    cpp_json
    GIT_REPOSITORY https://github.com/angelvaloro09/cpp-json.git
    GIT_TAG        v1.0.0
)
set(CPP_JSON_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(CPP_JSON_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(cpp_json)

target_link_libraries(your_target PRIVATE cpp_json::json)
```

### Option 2: Two-File Amalgamation (Drop-In)

Copy `single_include/json.hpp` and `single_include/json.cpp` directly into your project:

```bash
g++ -std=c++17 main.cpp json.cpp -Ipath/to/single_include -o app
```

### Option 3: Static Library (`make`)

After running `make`, add `cpp-json/include` to your include path and link against `cpp-json/build/libjson.a`:

```bash
g++ -std=c++17 main.cpp -I/path/to/cpp-json/include -L/path/to/cpp-json/build -ljson -o app
```

## Usage Guide

### Parsing Strings, Raw Bytes, and Files

- `json::JsonParser::parse(std::string_view)`: parses UTF-8 JSON directly without copying the input buffer (strips leading UTF-8 BOM if present).
- `json::JsonParser::parse_bytes(std::string_view, JsonEncoding)`: auto-detects or transcodes raw bytes in other encodings to UTF-8 before parsing.
- `json::JsonParser::parse_file(path, options, encoding)`: reads a file in binary mode and delegates to `parse_bytes()`.

```cpp
json::JsonValue from_mem = json::JsonParser::parse(R"({"active": true, "count": 42})");
json::JsonValue from_disk = json::JsonParser::parse_file("config.json");
```

### Character Encodings (UTF-8 / UTF-16 / UTF-32 / Latin-1 / Windows-1252)

`JsonValue` stores all strings internally as validated UTF-8. Legacy and wide Unicode encodings are supported at the input/output boundary via `json::JsonEncoding`:

```cpp
// Auto-detect UTF-8 / UTF-16 LE/BE / UTF-32 LE/BE (via BOM or RFC 4627 pattern)
json::JsonValue doc = json::JsonParser::parse_bytes(raw_network_bytes);

// Explicitly decode ISO-8859-1 (Latin-1) or Windows-1252 payloads
json::JsonValue legacy = json::JsonParser::parse_bytes(
    latin1_bytes,
    json::JsonEncoding::Latin1);

// Export back to UTF-16 LE with BOM, or pure ASCII with \uXXXX escapes
std::string utf16 = doc.dump_encoded(json::JsonEncoding::Utf16Le, -1, true);
std::string ascii = doc.dump_ascii(2);
```

### Strict vs. Relaxed Parsing

By default, `JsonParser` enforces RFC 8259 strictly. You can customize behavior with `json::JsonParseOptions`:

```cpp
json::JsonParseOptions options;
options.max_depth = 32;               // Default: 64
options.allow_trailing_commas = true; // Default: false
options.allow_comments = true;        // Default: false (enables // and /* */)

json::JsonValue doc = json::JsonParser::parse(R"({
    // Local configuration
    "items": [1, 2, 3,],
})", options);
```

### Type Inspection and Safe Extraction

Every `JsonValue` stores one of eight `JsonType` variants: `Null`, `Boolean`, `Integer`, `UnsignedInteger`, `Double`, `String`, `Array`, or `Object`.

- **Type predicates**: `is_null()`, `is_bool()`, `is_int()`, `is_uint()`, `is_double()`, `is_number()`, `is_string()`, `is_array()`, `is_object()`.
- **Strict getters** (throw `JsonTypeException` on type mismatch):
  - `as_bool()`
  - `as_int()` — returns `std::int64_t` (also accepts non-negative `UnsignedInteger` `<= INT64_MAX`; **never** truncates `Double`).
  - `as_uint()` — returns `std::uint64_t` (also accepts non-negative `Integer` `>= 0`).
  - `as_double()` / `as_number()` — accepts `Integer`, `UnsignedInteger`, or `Double`.
  - `as_string()`, `as_array()`, `as_object()`.
- **Optional getters** (return `std::nullopt` on `null`, overflow, or mismatched type):
  - `try_as_bool()`, `try_as_int()`, `try_as_uint()`, `try_as_double()`, `try_as_string()`.
  - `try_get<T>()` supports `bool`, `int`, `unsigned int`, `std::int64_t`, `std::uint64_t`, `double`, and `std::string`.
- **Defaulted object lookup**:
  - `obj.get_or<T>(key, default_value)` returns `default_value` when `key` is missing or its value is `null`. If the key exists with a non-null value of an incompatible type, it still throws `JsonTypeException`.
- **Container access**:
  - `contains(key)` returns `false` if the key is absent or the value is not an object.
  - `at(key)` throws `JsonKeyNotFoundException` if missing (never inserts keys).
  - `at(index)` and `operator[](index)` throw `JsonIndexOutOfRangeException` if out of bounds.

> **Note on string literals**: `JsonValue("hello")` invokes `JsonValue(const char*)` and stores a `String`, preventing C++'s implicit `const char*` to `bool` conversion.

### Mapping JSON to Classes and STL Containers (`JsonCodec`)

Include `<json/JsonCodec.hpp>` to unlock `val.as<T>()`, `val.try_as<T>()`, `json::from_json<T>(val)`, and `json::to_json(obj)`.

Built-in support includes `bool`, `int`, `unsigned int`, `std::int64_t`, `std::uint64_t`, `float`, `double`, `std::string`, `std::optional<T>`, `std::vector<T>`, `std::array<T, N>`, `std::map<std::string, T>`, and `std::unordered_map<std::string, T>`.

For custom structs and encapsulated classes, you can use `JSON_DEFINE_TYPE` (or `JSON_DEFINE_TYPE_OMIT_NULLS` to omit `std::nullopt` keys during serialization) for simple DTOs, or specialize `json::JsonCodec<T>` for classes with constructors and invariants:

```cpp
#include <optional>
#include <string>
#include <vector>
#include <json/Json.hpp>
#include <json/JsonCodec.hpp>

struct NamedResource
{
    std::string name;
    std::string url;
};

struct ItemSlot
{
    int slot;
    NamedResource item;
    std::optional<std::string> note; // Missing or null -> std::nullopt
};

JSON_DEFINE_TYPE(NamedResource, name, url);
JSON_DEFINE_TYPE(ItemSlot, slot, item, note);

class Inventory
{
private:
    std::string owner_;
    std::vector<ItemSlot> items_;

public:
    Inventory(std::string owner, std::vector<ItemSlot> items)
        : owner_(std::move(owner)), items_(std::move(items)) {}

    const std::string& owner() const noexcept { return owner_; }
    const std::vector<ItemSlot>& items() const noexcept { return items_; }
};

namespace json
{
template <>
struct JsonCodec<Inventory>
{
    static Inventory from_json(const JsonValue& j)
    {
        return Inventory(
            j.at("owner").as<std::string>(),
            j.at("items").as<std::vector<ItemSlot>>());
    }

    static JsonValue to_json(const Inventory& inv)
    {
        return JsonValue::object({
            {"owner", inv.owner()},
            {"items", json::to_json(inv.items())}
        });
    }
};
} // namespace json

int main()
{
    const json::JsonValue doc = json::JsonParser::parse(R"({
        "owner": "player-1",
        "items": [{"slot": 1, "item": {"name": "potion", "url": "/items/1"}}]
    })");

    Inventory inv = doc.as<Inventory>();
    std::string exported = json::to_json(inv).dump(2);
    (void)exported;
    return 0;
}
```

### JSON Pointer (RFC 6901)

Query deeply nested values using `/` path segments (with `~1` for `/` and `~0` for `~`):

```cpp
const std::string& name = root.at_pointer("/vertices/0/name").as_string();
if (root.contains_pointer("/adjacency_matrix/0/1"))
{
    int weight = root.at_pointer("/adjacency_matrix/0/1").as<int>();
    (void)weight;
}
```

### Constructing and Mutating Values

```cpp
json::JsonValue payload = json::JsonValue::object({
    {"name", "graph-1"},
    {"directed", true},
    {"weights", json::JsonValue::array({1, 4, 7})}
});

payload.set("max_nodes", 20);
payload.at("weights").push_back(12);
```

### Serialization & Streaming (`JsonWriter`)

#### DOM Serialization (`dump`, `dump_to`, `dump_to_file`, `operator<<`)

Finite `double` values always include a decimal point or exponent (e.g., `1.0` serializes as `"1.0"`), preserving `JsonType::Double` across parse/dump round-trips.

```cpp
std::string compact = payload.dump();       // Single-line compact UTF-8 JSON
std::string pretty  = payload.dump(2);      // Indented with 2 spaces per level
std::string ascii   = payload.dump_ascii(); // Escapes all non-ASCII chars as \uXXXX

// Stream directly to std::ostream or a file without extra string copies
std::cout << payload << "\n";
payload.dump_to_file("output.json");

// Fine-grained formatting with JsonSerializeOptions
json::JsonSerializeOptions opts;
opts.indent = 1;
opts.indent_char = '\t';
opts.escape_solidus = true;                 // '/' -> "\/"
opts.non_finite = json::NonFinitePolicy::Null; // NaN/Inf -> "null" (default: Throw)
std::string custom = payload.dump(opts);
```

#### DOM-less Streaming Writer (`JsonWriter`)

Use `json::JsonWriter` to stream large JSON documents directly to a `std::ostream` or `std::string` in $O(\text{depth})$ memory without allocating a DOM tree:

```cpp
json::JsonWriter writer(std::cout, 2);
writer.begin_object()
      .key("directed").value(false)
      .key("nodes").begin_array().value("A").value("B").end_array()
      .key("extra").null_value()
      .end_object();
writer.finish();
```

### Error Handling

All exceptions inherit from `json::JsonException` (`std::runtime_error`):

| Exception | When It Is Thrown | Extra Accessors |
| :--- | :--- | :--- |
| `JsonException` | Base class; also thrown on encoding, pointer syntax, or serialization (`NaN`/`Inf`) errors. | `what()` |
| `JsonParseException` | Syntax error, invalid UTF-8/escape/surrogate, depth limit exceeded, trailing data. | `line()`, `column()`, `offset()` |
| `JsonTypeException` | Strict getter, numeric range check, or container operation called on incompatible type. | `expected_type()`, `actual_type()` |
| `JsonKeyNotFoundException` | `at(key)` called for a key not present in the object. | `key()` |
| `JsonIndexOutOfRangeException` | `at(index)` or `operator[](index)` out of array bounds. | `index()`, `size()` |
| `JsonFileException` | `parse_file()` failed to open or read the target file. | `path()` |

## Benchmarks & Examples

- **Examples**: Ready-to-run sources in [examples/](examples/) (`basic.cpp`, `class_mapping.cpp`, `streaming_writer.cpp`). Build all with `make examples`.
- **Benchmarks**: Run `make bench` to measure `sizeof(JsonValue)`, parse throughput, compact/pretty `dump()`, and `JsonWriter` throughput. Compile with `-DWITH_NLOHMANN` if `nlohmann/json` is installed to compare side-by-side.

## API Reference

For the complete list of classes, constructors, methods, codecs, and exception details, see [docs/API.md](docs/API.md).

## License

Licensed under the [MIT License](LICENSE).
