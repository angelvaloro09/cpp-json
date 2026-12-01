#include <iostream>
#include <json/Json.hpp>

int main()
{
    json::JsonWriter writer(std::cout, 2);

    writer.begin_object()
          .key("directed").value(false)
          .key("weighted").value(true)
          .key("vertices")
          .begin_array()
              .begin_object().key("id").value(0).key("name").value("A").end_object()
              .begin_object().key("id").value(1).key("name").value("B").end_object()
          .end_array()
          .key("extra").null_value()
          .end_object();

    writer.finish();
    std::cout << "\n";
    return 0;
}
