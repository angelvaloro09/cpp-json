#!/usr/bin/env python3
"""Generate 2-file amalgamated distribution: single_include/json.hpp and single_include/json.cpp."""

from pathlib import Path
import re


ROOT = Path(__file__).resolve().parent.parent
INCLUDE_DIR = ROOT / "include" / "json"
SRC_DIR = ROOT / "src"
OUT_DIR = ROOT / "single_include"

HEADER_ORDER = [
    "JsonExceptions.hpp",
    "JsonEncoding.hpp",
    "JsonSerializeOptions.hpp",
    "JsonValue.hpp",
    "JsonParser.hpp",
    "JsonWriter.hpp",
    "JsonCodec.hpp",
]

SOURCE_ORDER = [
    "JsonEncoding.cpp",
    "JsonValue.cpp",
    "JsonParser.cpp",
    "JsonWriter.cpp",
    "JsonSerializer.cpp",
]

LOCAL_INCLUDE_RE = re.compile(r'^\s*#include\s+"(?:json/)?[^"]+"\s*$')
STD_INCLUDE_RE = re.compile(r'^\s*#include\s+<([^>]+)>\s*$')
PRAGMA_ONCE_RE = re.compile(r'^\s*#pragma\s+once\s*$')


def collect_std_includes_and_strip(text: str, seen_std: set[str], std_lines: list[str]) -> str:
    kept_lines: list[str] = []
    for line in text.splitlines():
        if PRAGMA_ONCE_RE.match(line):
            continue
        if LOCAL_INCLUDE_RE.match(line):
            continue
        std_match = STD_INCLUDE_RE.match(line)
        if std_match:
            header_name = std_match.group(1)
            if header_name not in seen_std:
                seen_std.add(header_name)
                std_lines.append(f"#include <{header_name}>")
            continue
        kept_lines.append(line)

    while kept_lines and not kept_lines[0].strip():
        kept_lines.pop(0)
    while kept_lines and not kept_lines[-1].strip():
        kept_lines.pop()

    return "\n".join(kept_lines)


def build_amalgamated_header() -> str:
    seen_std: set[str] = set()
    std_lines: list[str] = []
    sections: list[str] = []

    for filename in HEADER_ORDER:
        content = (INCLUDE_DIR / filename).read_text(encoding="utf-8")
        body = collect_std_includes_and_strip(content, seen_std, std_lines)
        sections.append(f"// --- {filename} ---\n{body}")

    std_lines.sort()
    parts = [
        "#pragma once",
        "",
        "// Amalgamated single-header distribution for cpp-json",
        "",
        "\n".join(std_lines),
        "",
        "\n\n".join(sections),
        "",
    ]
    return "\n".join(parts)


def build_amalgamated_source() -> str:
    seen_std: set[str] = set()
    std_lines: list[str] = []
    sections: list[str] = []

    for filename in SOURCE_ORDER:
        content = (SRC_DIR / filename).read_text(encoding="utf-8")
        body = collect_std_includes_and_strip(content, seen_std, std_lines)
        sections.append(f"// --- {filename} ---\n{body}")

    std_lines.sort()
    parts = [
        "// Amalgamated implementation unit for cpp-json",
        "",
        '#include "json.hpp"',
        "",
        "\n".join(std_lines),
        "",
        "\n\n".join(sections),
        "",
    ]
    return "\n".join(parts)


def main() -> None:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    (OUT_DIR / "json.hpp").write_text(build_amalgamated_header(), encoding="utf-8", newline="\n")
    (OUT_DIR / "json.cpp").write_text(build_amalgamated_source(), encoding="utf-8", newline="\n")
    print("Generated single_include/json.hpp and single_include/json.cpp")


if __name__ == "__main__":
    main()
