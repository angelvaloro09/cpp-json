# cpp-json API Reference

All symbols live in `namespace json`.

## Headers

| Header | Contents |
| :--- | :--- |
| `<json/Json.hpp>` | Umbrella header including `JsonEncoding.hpp`, `JsonExceptions.hpp`, `JsonParser.hpp`, `JsonSerializeOptions.hpp`, `JsonValue.hpp`, and `JsonWriter.hpp`. |
| `<json/JsonValue.hpp>` | `JsonType`, `JsonArray`, `JsonObject`, `JsonCodec` forward declaration, and `JsonValue`. |
| `<json/JsonParser.hpp>` | `JsonParseOptions` and `JsonParser`. |
| `<json/JsonSerializeOptions.hpp>` | `NonFinitePolicy` and `JsonSerializeOptions`. |
| `<json/JsonWriter.hpp>` | Streaming DOM-less `JsonWriter`. |
| `<json/JsonEncoding.hpp>` | `JsonEncoding`, `detect_encoding()`, `is_valid_utf8()`, `to_utf8()`, and `from_utf8()`. |
| `<json/JsonExceptions.hpp>` | Exception hierarchy rooted at `JsonException`. |
| `<json/JsonCodec.hpp>` | Opt-in `as<T>()`, `try_as<T>()`, `to_json()`, `from_json<T>()`, `write_optional_field()`, STL `JsonCodec<T>` specializations, `JSON_DEFINE_TYPE`, and `JSON_DEFINE_TYPE_OMIT_NULLS`. |

---

## Types & Aliases

### `enum class JsonType`

```cpp
enum class JsonType
{
    Null,
    Boolean,
    Integer,
    UnsignedInteger,
    Double,
    String,
    Array,
    Object
};
```

### `json_type_name`

```cpp
const char* json_type_name(JsonType type) noexcept;
```

Returns `"null"`, `"boolean"`, `"integer"`, `"unsigned integer"`, `"double"`, `"string"`, `"array"`, or `"object"`.

### Container Types

```cpp
using JsonArray = std::vector<JsonValue>;
class JsonObject; // Insertion-ordered contiguous key-value container
```

`JsonObject` stores `std::pair<std::string, JsonValue>` entries in contiguous memory (`std::vector`), preserving insertion order while providing `begin()`, `end()`, `size()`, `empty()`, `clear()`, `reserve()`, `find()`, `contains()`, `insert_or_assign()`, `emplace()`, `erase()`, `at()`, and RFC 8259 order-independent `operator==` / `operator!=`.

---

## `JsonEncoding` (`<json/JsonEncoding.hpp>`)

```cpp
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
```

- `detect_encoding()`: checks UTF-32 / UTF-8 / UTF-16 BOMs and falls back to the RFC 4627 null-byte heuristic for BOM-less UTF-16/UTF-32 inputs, defaulting to `JsonEncoding::Utf8`.
- `is_valid_utf8()`: strict RFC 3629 UTF-8 validator (rejects overlong encodings, UTF-16 surrogates, out-of-range codepoints `> U+10FFFF`, and truncated/lone continuation bytes).
- `to_utf8()`: strips matching BOMs and transcodes to validated UTF-8 (throws `JsonException` on invalid byte sequences or truncated units).
- `from_utf8()`: transcodes validated UTF-8 to `target_encoding` (throws `JsonException` if input UTF-8 is invalid or a codepoint cannot be represented in `Latin1` / `Windows1252`).

---

## `class JsonValue`

### Constructors

| Signature | Resulting `JsonType` | Notes |
| :--- | :--- | :--- |
| `JsonValue() noexcept` | `Null` | Default-constructs JSON `null`. |
| `JsonValue(std::nullptr_t) noexcept` | `Null` | |
| `JsonValue(bool value) noexcept` | `Boolean` | |
| `JsonValue(int value) noexcept` | `Integer` | Stored as `std::int64_t`. |
| `JsonValue(unsigned int value) noexcept` | `UnsignedInteger` | Stored as `std::uint64_t`. |
| `JsonValue(std::int64_t value) noexcept` | `Integer` | |
| `JsonValue(std::uint64_t value) noexcept` | `UnsignedInteger` | |
| `JsonValue(double value) noexcept` | `Double` | |
| `JsonValue(const char* value)` | `String` (or `Null` if `nullptr`) | Prevents string literals from converting to `bool`. |
| `JsonValue(std::string_view value)` | `String` | |
| `JsonValue(std::string value) noexcept` | `String` | |
| `JsonValue(JsonArray value) noexcept` | `Array` | |
| `JsonValue(JsonObject value) noexcept` | `Object` | |

### Static Factories

```cpp
static JsonValue object(
    std::initializer_list<std::pair<const std::string, JsonValue>> init = {});

static JsonValue array(std::initializer_list<JsonValue> init = {});
```

### Type Inspection

```cpp
JsonType type() const noexcept;

bool is_null() const noexcept;
bool is_bool() const noexcept;
bool is_int() const noexcept;
bool is_uint() const noexcept;
bool is_double() const noexcept;
bool is_number() const noexcept;   // true for Integer, UnsignedInteger, or Double
bool is_string() const noexcept;
bool is_array() const noexcept;
bool is_object() const noexcept;
```

### Strict Value Accessors

Throw `JsonTypeException` if the stored value does not match the requested type (or overflows the target signed/unsigned integer range).

```cpp
bool as_bool() const;
std::int64_t as_int() const;       // Accepts Integer or UnsignedInteger <= INT64_MAX
std::uint64_t as_uint() const;     // Accepts UnsignedInteger or Integer >= 0
double as_double() const;          // Accepts Double, Integer, or UnsignedInteger
double as_number() const;          // Alias for as_double()
const std::string& as_string() const;
const JsonArray& as_array() const;
JsonArray& as_array();
const JsonObject& as_object() const;
JsonObject& as_object();
```

### Optional & Defaulted Accessors

```cpp
std::optional<bool> try_as_bool() const noexcept;
std::optional<std::int64_t> try_as_int() const noexcept;
std::optional<std::uint64_t> try_as_uint() const noexcept;
std::optional<double> try_as_double() const noexcept;
std::optional<std::string> try_as_string() const;

template <typename T>
std::optional<T> try_get() const;

template <typename T>
T get_or(const std::string& key, const T& default_value) const;
```

- `try_get<T>()` supports `{bool, int, unsigned int, std::int64_t, std::uint64_t, double, std::string}`.
- `get_or<T>()` requires `*this` to be an `Object`; returns `default_value` if `key` is missing or `Null`; throws `JsonTypeException` if present with an incompatible non-null type or out-of-range integer.

### Container & JSON Pointer Operations

```cpp
std::size_t size() const;
bool empty() const;
bool contains(const std::string& key) const;

const JsonValue& at(const std::string& key) const;
JsonValue& at(const std::string& key);

const JsonValue& at(std::size_t index) const;
JsonValue& at(std::size_t index);
const JsonValue& operator[](std::size_t index) const;

const JsonValue& at_pointer(std::string_view pointer) const;
JsonValue& at_pointer(std::string_view pointer);
bool contains_pointer(std::string_view pointer) const;

void set(const std::string& key, JsonValue value);
void push_back(JsonValue value);
```

- `at_pointer()` implements RFC 6901 (`""` returns `*this`, `~1` -> `/`, `~0` -> `~`, array indices `"0"` or `[1-9][0-9]*`). Throws `JsonException` on invalid pointer syntax, `JsonTypeException` when traversing a non-container, `JsonKeyNotFoundException` on missing keys, and `JsonIndexOutOfRangeException` on out-of-bounds indices.

### Serialization & Comparison

```cpp
std::string dump(int indent = -1) const;
std::string dump(const JsonSerializeOptions& options) const;
std::string dump_ascii(int indent = -1) const;
std::string dump_encoded(
    JsonEncoding encoding,
    int indent = -1,
    bool include_bom = false) const;

void dump_to(std::ostream& out, const JsonSerializeOptions& options = {}) const;
void dump_to_file(
    const std::string& file_path,
    const JsonSerializeOptions& options = {}) const;

std::ostream& operator<<(std::ostream& out, const JsonValue& value);

bool operator==(const JsonValue& other) const;
bool operator!=(const JsonValue& other) const;
```

- Finite `Double` values always emit a decimal point or exponent (e.g., `1.0` -> `"1.0"`), preserving `JsonType::Double` across parse/dump round-trips.
- `dump_to()` streams UTF-8 directly via `JsonWriter` without allocating a full-document string.
- `dump_to_file()` opens `file_path` in binary truncated mode and throws `JsonFileException` on I/O failure.
- `operator==` treats mathematically equal `Integer` and `UnsignedInteger` values (`>= 0`) as equal.

---

## `JsonSerializeOptions` & `JsonWriter`

### `struct JsonSerializeOptions` (`<json/JsonSerializeOptions.hpp>`)

```cpp
enum class NonFinitePolicy
{
    Throw,
    Null
};

struct JsonSerializeOptions
{
    int indent = -1;                              // -1 = compact, >= 0 = pretty
    char indent_char = ' ';                       // ' ' or '\t'
    bool escape_non_ascii = false;                // Escape codepoints > 0x7F as \uXXXX
    bool escape_solidus = false;                  // Escape '/' as "\/"
    bool sort_keys = false;                       // Sort object keys lexicographically
    JsonEncoding encoding = JsonEncoding::Utf8;
    bool include_bom = false;
    NonFinitePolicy non_finite = NonFinitePolicy::Throw;
};
```

### `class JsonWriter` (`<json/JsonWriter.hpp>`)

Streaming DOM-less JSON writer ($O(\text{depth})$ memory). Supports UTF-8 output directly to `std::ostream&` or `std::string&`.

```cpp
explicit JsonWriter(std::ostream& out, const JsonSerializeOptions& options = {});
JsonWriter(std::ostream& out, int indent);
explicit JsonWriter(std::string& out, const JsonSerializeOptions& options = {});
JsonWriter(std::string& out, int indent);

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
```

Throws `JsonException` on invalid state transitions (e.g., `key()` outside an object, value in an object without `key()`, mismatched `end_object()`/`end_array()`, multiple root values, or `finish()` while unclosed).

---

## `JsonCodec` (`<json/JsonCodec.hpp>`)

```cpp
template <typename T, typename Enable = void>
struct JsonCodec;

template <typename T>
JsonValue to_json(const T& value);

template <typename T>
T from_json(const JsonValue& value);

// Member templates on JsonValue (defined in JsonCodec.hpp):
template <typename T>
T JsonValue::as() const;

template <typename T>
std::optional<T> JsonValue::try_as() const;
```

### Built-In Specializations

- Scalars: `JsonValue`, `bool`, `int`, `unsigned int`, `std::int64_t`, `std::uint64_t`, `double`, `float`, `std::string`.
- Containers: `std::optional<T>`, `std::vector<T>`, `std::array<T, N>`, `std::map<std::string, T>`, `std::unordered_map<std::string, T>`.

### `JSON_DEFINE_TYPE(Type, ...)` & `JSON_DEFINE_TYPE_OMIT_NULLS(Type, ...)`

Generate a `json::JsonCodec<Type>` specialization for default-constructible structs/classes with up to 16 public fields. `std::optional<T>` fields become `std::nullopt` when missing or `null`. `JSON_DEFINE_TYPE_OMIT_NULLS` additionally omits empty `std::optional` fields during `to_json()`. Both require a trailing semicolon.

For manual codecs, `write_optional_field(obj, key, opt_val, omit_if_null = true)` provides the same omit-null behavior.

---

## `struct JsonParseOptions` & `class JsonParser`

```cpp
struct JsonParseOptions
{
    std::size_t max_depth = 64;
    bool allow_trailing_commas = false;
    bool allow_comments = false;
};

class JsonParser
{
public:
    static JsonValue parse(
        std::string_view input,
        const JsonParseOptions& options = {});

    static JsonValue parse_bytes(
        std::string_view raw_bytes,
        JsonEncoding encoding = JsonEncoding::Auto,
        const JsonParseOptions& options = {});

    static JsonValue parse_file(
        const std::string& file_path,
        const JsonParseOptions& options = {},
        JsonEncoding encoding = JsonEncoding::Auto);
};
```

- Integers in `[-2^63, 2^63 - 1]` are parsed as `JsonType::Integer`; integers in `[2^63, 2^64 - 1]` are parsed as `JsonType::UnsignedInteger`; larger integers or numbers with `.` / `e` / `E` are parsed as `JsonType::Double`.

---

## Exceptions

All exceptions derive from `JsonException : public std::runtime_error`:

- `JsonException(message)`
- `JsonParseException`: `line()`, `column()`, `offset()`
- `JsonTypeException`: `expected_type()`, `actual_type()`
- `JsonKeyNotFoundException`: `key()`
- `JsonIndexOutOfRangeException`: `index()`, `size()`
- `JsonFileException`: `path()`
