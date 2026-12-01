# Changelog

All notable changes to this project will be documented in this file.

## [1.0.0] - 2026-12-01

### Added
- RFC 8259 strict JSON parser (`JsonParser`) with opt-in `JsonParseOptions` (`max_depth`, `allow_trailing_commas`, `allow_comments`) and line/column/offset diagnostics.
- Compact 16-byte `JsonValue` (on 64-bit platforms) with `Null`, `Boolean`, `Integer` (`int64_t`), `UnsignedInteger` (`uint64_t`), `Double`, `String`, `Array`, and insertion-ordered contiguous `JsonObject`.
- Safe accessors (`at`, `contains`, `try_as_*`, `try_get<T>`, `get_or<T>`) and JSON Pointer (`at_pointer`, `contains_pointer`, RFC 6901).
- Character encoding module (`JsonEncoding`) supporting UTF-8 validation (RFC 3629), BOM/heuristic auto-detection, UTF-16 LE/BE, UTF-32 LE/BE, ISO-8859-1 (Latin-1), and Windows-1252.
- Opt-in class and STL container mapping (`<json/JsonCodec.hpp>`) with `as<T>()`, `try_as<T>()`, `to_json()`, `JSON_DEFINE_TYPE`, and `JSON_DEFINE_TYPE_OMIT_NULLS`.
- Streaming DOM-less `JsonWriter`, `JsonSerializeOptions` (`sort_keys`, `indent_char`, `escape_solidus`, `escape_non_ascii`, `NonFinitePolicy`), `dump_to()`, `dump_to_file()`, `operator<<`, and type-preserving `double` round-trip serialization.
- Two-file amalgamated distribution (`single_include/json.hpp` + `single_include/json.cpp`), CMake `FetchContent` support, RFC 8259 conformance tests, examples, and benchmarks.
