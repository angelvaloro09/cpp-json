#include <iostream>
#include <optional>
#include <string>
#include <vector>
#include <json/Json.hpp>
#include <json/JsonCodec.hpp>

struct VertexDto
{
    int id;
    std::string name;
    std::optional<std::string> note;
};

JSON_DEFINE_TYPE_OMIT_NULLS(VertexDto, id, name, note);

class GraphSummary
{
private:
    bool directed_;
    std::vector<VertexDto> vertices_;

public:
    GraphSummary(bool directed, std::vector<VertexDto> vertices)
        : directed_(directed), vertices_(std::move(vertices))
    {
    }

    bool directed() const noexcept { return directed_; }
    const std::vector<VertexDto>& vertices() const noexcept { return vertices_; }
};

namespace json
{

template <>
struct JsonCodec<GraphSummary>
{
    static GraphSummary from_json(const JsonValue& j)
    {
        return GraphSummary(
            j.at("directed").as<bool>(),
            j.at("vertices").as<std::vector<VertexDto>>());
    }

    static JsonValue to_json(const GraphSummary& summary)
    {
        return JsonValue::object({
            {"directed", summary.directed()},
            {"vertices", json::to_json(summary.vertices())}
        });
    }
};

} // namespace json

int main()
{
    const std::string raw = R"({
        "directed": true,
        "vertices": [
            { "id": 0, "name": "Start" },
            { "id": 1, "name": "Goal", "note": "terminal" }
        ]
    })";

    const GraphSummary graph = json::JsonParser::parse(raw).as<GraphSummary>();
    std::cout << "Loaded " << graph.vertices().size() << " vertices\n";
    std::cout << json::to_json(graph).dump(2) << "\n";
    return 0;
}
