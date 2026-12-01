cmake_minimum_required(VERSION 3.14)
project(cpp_json VERSION 1.0.0 LANGUAGES CXX)

option(CPP_JSON_BUILD_TESTS "Build cpp-json unit and conformance tests" ON)
option(CPP_JSON_BUILD_EXAMPLES "Build cpp-json example programs" ON)

add_library(json STATIC
    src/JsonEncoding.cpp
    src/JsonValue.cpp
    src/JsonParser.cpp
    src/JsonWriter.cpp
    src/JsonSerializer.cpp
)
add_library(cpp_json::json ALIAS json)

target_compile_features(json PUBLIC cxx_std_17)
target_include_directories(json
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

if(MSVC)
    target_compile_options(json PRIVATE /W4 /permissive-)
else()
    target_compile_options(json PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(CPP_JSON_BUILD_TESTS)
    include(CTest)

    add_executable(test_json tests/test_json.cpp)
    target_link_libraries(test_json PRIVATE json)
    if(MSVC)
        target_compile_options(test_json PRIVATE /W4 /permissive-)
    else()
        target_compile_options(test_json PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME cpp_json.unit COMMAND test_json)

    add_executable(test_conformance tests/test_conformance.cpp)
    target_link_libraries(test_conformance PRIVATE json)
    if(MSVC)
        target_compile_options(test_conformance PRIVATE /W4 /permissive-)
    else()
        target_compile_options(test_conformance PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME cpp_json.conformance COMMAND test_conformance)
endif()

if(CPP_JSON_BUILD_EXAMPLES)
    foreach(example_name basic class_mapping streaming_writer)
        add_executable(example_${example_name} examples/${example_name}.cpp)
        target_link_libraries(example_${example_name} PRIVATE json)
        if(MSVC)
            target_compile_options(example_${example_name} PRIVATE /W4 /permissive-)
        else()
            target_compile_options(example_${example_name} PRIVATE -Wall -Wextra -Wpedantic)
        endif()
    endforeach()
endif()
