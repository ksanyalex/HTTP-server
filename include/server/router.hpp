
#pragma once

#include "server/http_request.hpp"
#include <cstdint>
#include <string_view>

namespace http_server {

enum class Route {
    Health,
    ListItems,
    GetItem,
    CreateItem,
    ReplaceItem,
    UpdateItem,
    DeleteItem,
    IncrementItem,
    NotFound,
    MethodNotAllowed
};

struct RouteMatch {
    Route route;
    std::uint64_t id = 0;
    std::string_view allow;
};

class Router {
public:
    static RouteMatch match(const HttpRequest& request);
};

} // namespace http_server
