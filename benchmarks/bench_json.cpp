#include "json/Json.hpp"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <string>

#ifdef WITH_NLOHMANN
#include <nlohmann/json.hpp>
#endif

namespace
{

std::string build_sample_payload(int item_count)
{
    std::string out;
    out.reserve(static_cast<std::size_t>(item_count) * 160);
    out.append(R"({"dataset":"benchmark","version":1,"records":[)");

    for (int i = 0; i < item_count; ++i)
    {
        if (i > 0)
        {
            out.push_back(',');
        }
        out.append(R"({"id":)");
        out.append(std::to_string(i));
        out.append(R"(,"name":"vértice_)");
        out.append(std::to_string(i));
        out.append(R"(","active":)");
        out.append((i % 2 == 0) ? "true" : "false");
        out.append(R"(,"score":)");
        out.append(std::to_string(i * 1.25));
        out.append(R"(,"note":)");
        out.append((i % 5 == 0) ? "null" : R"("sample_payload_tag")");
        out.append(R"(,"neighbors":[1,2,3,4]})");
    }

    out.append("]}");
    return out;
}

template <typename Fn>
double measure_mb_per_sec(std::size_t bytes, int iterations, Fn&& fn)
{
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < iterations; ++i)
    {
        fn();
    }
    const auto end = std::chrono::steady_clock::now();
    const double seconds = std::chrono::duration<double>(end - start).count();
    const double total_mb = (static_cast<double>(bytes) * static_cast<double>(iterations)) / (1024.0 * 1024.0);
    return total_mb / seconds;
}

} // namespace

int main()
{
    constexpr int item_count = 20000;
    constexpr int iterations = 10;

    const std::string payload = build_sample_payload(item_count);
    const double size_mb = static_cast<double>(payload.size()) / (1024.0 * 1024.0);

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "Payload size        : " << size_mb << " MB (" << payload.size() << " bytes)\n";
    std::cout << "sizeof(JsonValue)   : " << sizeof(json::JsonValue) << " bytes\n";

    // Warm up
    json::JsonValue parsed = json::JsonParser::parse(payload);

    const double parse_mb_s = measure_mb_per_sec(payload.size(), iterations, [&]()
    {
        volatile std::size_t count = json::JsonParser::parse(payload).at("records").size();
        (void)count;
    });

    const std::string compact = parsed.dump();
    const double dump_compact_mb_s = measure_mb_per_sec(compact.size(), iterations, [&]()
    {
        volatile std::size_t len = parsed.dump().size();
        (void)len;
    });

    const std::string pretty = parsed.dump(2);
    const double dump_pretty_mb_s = measure_mb_per_sec(pretty.size(), iterations, [&]()
    {
        volatile std::size_t len = parsed.dump(2).size();
        (void)len;
    });

    const double writer_mb_s = measure_mb_per_sec(compact.size(), iterations, [&]()
    {
        std::string out;
        out.reserve(compact.size());
        json::JsonWriter writer(out);
        writer.value(parsed);
        writer.finish();
    });

    std::cout << "\n[cpp-json]\n";
    std::cout << "  parse             : " << parse_mb_s << " MB/s\n";
    std::cout << "  dump (compact)    : " << dump_compact_mb_s << " MB/s\n";
    std::cout << "  dump (indent=2)   : " << dump_pretty_mb_s << " MB/s\n";
    std::cout << "  JsonWriter        : " << writer_mb_s << " MB/s\n";

#ifdef WITH_NLOHMANN
    std::cout << "\nsizeof(nlohmann::json): " << sizeof(nlohmann::json) << " bytes\n";
    nlohmann::json nl_parsed = nlohmann::json::parse(payload);

    const double nl_parse_mb_s = measure_mb_per_sec(payload.size(), iterations, [&]()
    {
        volatile std::size_t count = nlohmann::json::parse(payload).at("records").size();
        (void)count;
    });
    const double nl_dump_mb_s = measure_mb_per_sec(compact.size(), iterations, [&]()
    {
        volatile std::size_t len = nl_parsed.dump().size();
        (void)len;
    });

    std::cout << "\n[nlohmann/json]\n";
    std::cout << "  parse             : " << nl_parse_mb_s << " MB/s\n";
    std::cout << "  dump (compact)    : " << nl_dump_mb_s << " MB/s\n";
#endif

    return 0;
}
