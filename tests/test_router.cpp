
#include "server/router.hpp"
#include "server/http_parser.hpp"

#include <cstdlib>
#include <iostream>
#include <string>

using namespace http_server;

void checkRoute(const std::string& method,
                const std::string& target,
                Route expected,
                std::uint64_t id = 0,
                std::string_view allow = {}) {
    HttpParser parser;

    parser.append(method + " " + target +
                  " HTTP/1.1\r\nHost: localhost\r\n\r\n");

    const auto parsed = parser.parseNext();

    if (parsed.status != ParseStatus::Complete || !parsed.request) {
        std::cerr << "Parser failed: " << target << '\n';
        std::exit(1);
    }

    const auto result = Router::match(*parsed.request);

    if (result.route != expected || result.id != id ||
        result.allow != allow) {
        std::cerr << "Wrong route: " << method << ' ' << target << '\n';
        std::exit(1);
    }
}

int main() {
    checkRoute("GET", "/health", Route::Health);
    checkRoute("GET", "/items?offset=0&limit=1", Route::ListItems);
    checkRoute("POST", "/items", Route::CreateItem);
    checkRoute("GET", "/items/42", Route::GetItem, 42);
    checkRoute("PUT", "/items/42", Route::ReplaceItem, 42);
    checkRoute("PATCH", "/items/42", Route::UpdateItem, 42);
    checkRoute("DELETE", "/items/42", Route::DeleteItem, 42);
    checkRoute("POST", "/items/42/increment", Route::IncrementItem, 42);

    checkRoute("DELETE", "/health", Route::MethodNotAllowed, 0, "GET");
    checkRoute("DELETE", "/items", Route::MethodNotAllowed, 0, "GET, POST");
    checkRoute("POST", "/items/42", Route::MethodNotAllowed, 42,
               "GET, PUT, PATCH, DELETE");
    checkRoute("GET", "/items/42/increment",
               Route::MethodNotAllowed, 42, "POST");

    checkRoute("GET", "/unknown", Route::NotFound);
    checkRoute("GET", "/items/", Route::NotFound);
    checkRoute("GET", "/items/abc", Route::NotFound);
    checkRoute("GET", "/items/-1", Route::NotFound);
    checkRoute("GET", "/items/42abc", Route::NotFound);
    checkRoute("GET", "/items/18446744073709551616", Route::NotFound);
    checkRoute("GET", "/items/42/extra", Route::NotFound);

    std::cout << "All router tests passed\n";
}
