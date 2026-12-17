
#include "server/router.hpp"

#include <charconv>
#include <system_error>

namespace http_server {

RouteMatch Router::match(const HttpRequest& request) {
    std::string_view path = request.path;
    const std::string_view method = request.method;

    if (path == "/health") {
        if (method == "GET") return {Route::Health, 0, {}};
        return {Route::MethodNotAllowed, 0, "GET"};
    }

    if (path == "/items") {
        if (method == "GET") return {Route::ListItems, 0, {}};
        if (method == "POST") return {Route::CreateItem, 0, {}};
        return {Route::MethodNotAllowed, 0, "GET, POST"};
    }

    if (!path.starts_with("/items/")) {
        return {Route::NotFound, 0, {}};
    }

    path.remove_prefix(7);
    const auto slash = path.find('/');
    const auto id_text = path.substr(0, slash);

    if (id_text.empty()) return {Route::NotFound, 0, {}};

    std::uint64_t id = 0;
    const auto [ptr, ec] = std::from_chars(
        id_text.data(), id_text.data() + id_text.size(), id);

    if (ec != std::errc{} || ptr != id_text.data() + id_text.size()) {
        return {Route::NotFound, 0, {}};
    }

    if (slash != std::string_view::npos) {
        if (path.substr(slash) != "/increment") {
            return {Route::NotFound, 0, {}};
        }

        if (method == "POST") return {Route::IncrementItem, id, {}};
        return {Route::MethodNotAllowed, id, "POST"};
    }

    if (method == "GET") return {Route::GetItem, id, {}};
    if (method == "PUT") return {Route::ReplaceItem, id, {}};
    if (method == "PATCH") return {Route::UpdateItem, id, {}};
    if (method == "DELETE") return {Route::DeleteItem, id, {}};

    return {Route::MethodNotAllowed, id, "GET, PUT, PATCH, DELETE"};
}

} // namespace http_server
