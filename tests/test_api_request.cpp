
#include "server/api_request.hpp"

#include <cstdlib>
#include <iostream>

using namespace http_server;

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

int main() {
    HttpRequest request;

    auto result = parseApiInput(request, Route::ListItems);

    check(result.error.empty(), "Default pagination");
    check(result.input.offset == 0, "Default offset");
    check(result.input.limit == 100, "Default limit");

    request.query = "offset=10&limit=20";
    result = parseApiInput(request, Route::ListItems);

    check(result.error.empty(), "Custom pagination");
    check(result.input.offset == 10, "Custom offset");
    check(result.input.limit == 20, "Custom limit");

    request.query = "offset=-5";
    result = parseApiInput(request, Route::ListItems);

    check(!result.error.empty(), "Negative offset");

    request.body = R"({"name":"Laptop","value":50})";
    result = parseApiInput(request, Route::CreateItem);

    check(result.error.empty(), "Create item");
    check(result.input.name == "Laptop", "Item name");
    check(result.input.value == 50, "Item value");

    request.body = R"({"name":"Monitor","value":80,"version":3})";
    result = parseApiInput(request, Route::ReplaceItem);

    check(result.error.empty(), "Replace item");
    check(result.input.name == "Monitor", "New name");
    check(result.input.value == 80, "New value");
    check(result.input.version == 3, "Version");

    request.body = R"({"value":0})";
    result = parseApiInput(request, Route::UpdateItem);

    check(result.error.empty(), "Partial update");
    check(!result.input.name, "Name not provided");
    check(!result.input.version, "Version not provided");
    check(result.input.value == 0, "Zero value");

    request.body = R"({"delta":7})";
    result = parseApiInput(request, Route::IncrementItem);

    check(result.error.empty(), "Increment");
    check(result.input.delta == 7, "Delta");

    request.body = "{invalid}";
    result = parseApiInput(request, Route::CreateItem);

    check(!result.error.empty(), "Malformed JSON");

    request.body = R"({"name":"Laptop"})";
    result = parseApiInput(request, Route::CreateItem);

    check(!result.error.empty(), "Missing value");

    request.body = R"({"delta":"seven"})";
    result = parseApiInput(request, Route::IncrementItem);

    check(!result.error.empty(), "Wrong delta type");

    request.body = R"({"value":1.5})";
    result = parseApiInput(request, Route::UpdateItem);

    check(!result.error.empty(), "Fractional value");

    request.body = R"({"value":18446744073709551615})";
    result = parseApiInput(request, Route::UpdateItem);

    check(!result.error.empty(), "Integer overflow");

    std::cout << "All API request tests passed\n";
}
