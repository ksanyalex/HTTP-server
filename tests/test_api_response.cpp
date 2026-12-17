
#include "server/api_response.hpp"

#include <cstdlib>
#include <iostream>

using namespace http_server;
using json = nlohmann::json;

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

int main() {
    auto response = makeJsonResponse(
        200,
        {{"status", "ok"}},
        true
    );

    check(response.status == 200, "OK status");
    check(response.keep_alive, "Keep-alive");

    auto body = json::parse(response.body);

    check(body["status"] == "ok", "Health body");

    response = makeJsonResponse(
        201,
        {
            {"id", 1},
            {"name", "Book"},
            {"value", 15},
            {"version", 1}
        },
        false
    );

    check(response.status == 201, "Created status");
    check(!response.keep_alive, "Connection close");

    body = json::parse(response.body);

    check(body["id"] == 1, "Item ID");
    check(body["name"] == "Book", "Item name");
    check(body["value"] == 15, "Item value");
    check(body["version"] == 1, "Item version");

    response = makeJsonResponse(
        200,
        json::array(),
        true
    );

    body = json::parse(response.body);

    check(body.is_array(), "Array response");
    check(body.empty(), "Empty array");

    for (int status : {400, 404, 409, 500}) {
        response = makeErrorResponse(
            status,
            "Example error",
            true
        );

        check(response.status == status, "Error status");

        body = json::parse(response.body);

        check(
            body["error"] == "Example error",
            "Error message"
        );

        check(response.keep_alive, "Error keep-alive");
    }

    response = makeNoContentResponse(false);

    check(response.status == 204, "No Content status");
    check(response.body.empty(), "No Content body");
    check(!response.keep_alive, "No Content close");

    response = makeMethodNotAllowedResponse(
        "GET, POST",
        true
    );

    check(response.status == 405, "Method Not Allowed");

    body = json::parse(response.body);

    check(
        body["error"] == "Method Not Allowed",
        "Method error body"
    );

    bool found_allow = false;

    for (const auto& [key, value] : response.headers) {
        if (key == "Allow" && value == "GET, POST") {
            found_allow = true;
        }
    }

    check(found_allow, "Allow header");

    std::cout << "All API response tests passed\n";
}
