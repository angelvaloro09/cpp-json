#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>

namespace json
{

class JsonException : public std::runtime_error
{
public:
    explicit JsonException(const std::string& message)
        : std::runtime_error(message)
    {
    }
};

class JsonParseException : public JsonException
{
private:
    std::size_t error_line;
    std::size_t error_column;
    std::size_t error_offset;

public:
    JsonParseException(
        const std::string& message,
        std::size_t line,
        std::size_t column,
        std::size_t offset)
        : JsonException(
              "JSON parse error at line " + std::to_string(line) +
              ", column " + std::to_string(column) + ": " + message),
          error_line(line),
          error_column(column),
          error_offset(offset)
    {
    }

    std::size_t line() const noexcept
    {
        return error_line;
    }

    std::size_t column() const noexcept
    {
        return error_column;
    }

    std::size_t offset() const noexcept
    {
        return error_offset;
    }
};

class JsonTypeException : public JsonException
{
private:
    std::string expected;
    std::string actual;

public:
    JsonTypeException(const std::string& expected_type, const std::string& actual_type)
        : JsonException(
              "JSON type mismatch: expected " + expected_type + ", got " + actual_type + "."),
          expected(expected_type),
          actual(actual_type)
    {
    }

    const std::string& expected_type() const noexcept
    {
        return expected;
    }

    const std::string& actual_type() const noexcept
    {
        return actual;
    }
};

class JsonKeyNotFoundException : public JsonException
{
private:
    std::string missing_key;

public:
    explicit JsonKeyNotFoundException(const std::string& key)
        : JsonException("JSON key not found: '" + key + "'."),
          missing_key(key)
    {
    }

    const std::string& key() const noexcept
    {
        return missing_key;
    }
};

class JsonIndexOutOfRangeException : public JsonException
{
private:
    std::size_t requested_index;
    std::size_t array_size;

public:
    JsonIndexOutOfRangeException(std::size_t index, std::size_t size)
        : JsonException(
              "JSON array index out of range: " + std::to_string(index) +
              " (size: " + std::to_string(size) + ")."),
          requested_index(index),
          array_size(size)
    {
    }

    std::size_t index() const noexcept
    {
        return requested_index;
    }

    std::size_t size() const noexcept
    {
        return array_size;
    }
};

class JsonFileException : public JsonException
{
private:
    std::string file_path;

public:
    JsonFileException(const std::string& path, const std::string& reason)
        : JsonException("Failed to read JSON file '" + path + "': " + reason + "."),
          file_path(path)
    {
    }

    const std::string& path() const noexcept
    {
        return file_path;
    }
};

} // namespace json
