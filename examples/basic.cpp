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

    const json::JsonValue root = json::JsonParser::parse(raw);

    const bool directed = root.at_pointer("/graph/directed").as_bool();
    const std::string label = root.at("graph").get_or<std::string>("label", "Untitled");

    std::cout << "Directed: " << std::boolalpha << directed
              << ", label: " << label << "\n";

    const auto& matrix = root.at("adjacency_matrix").as_array();
    if (auto weight = matrix[0][1].try_as_int())
    {
        std::cout << "Edge (0 -> 1) weight: " << *weight << "\n";
    }

    const json::JsonValue summary = json::JsonValue::object({
        {"status", "ok"},
        {"node_count", root.at("vertices").size()},
        {"nodes", json::JsonValue::array({"A", "B"})}
    });

    std::cout << summary.dump(2) << "\n";
    return 0;
}
