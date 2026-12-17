
#pragma once

#include "server/http_response.hpp"

#include <nlohmann/json.hpp>
#include <string_view>

namespace http_server {

HttpResponse makeJsonResponse(
    int status,
    const nlohmann::json& body,
    bool keep_alive
);

HttpResponse makeErrorResponse(
    int status,
    std::string_view message,
    bool keep_alive
);

HttpResponse makeNoContentResponse(
    bool keep_alive
);

HttpResponse makeMethodNotAllowedResponse(
    std::string_view allow,
    bool keep_alive
);

} // namespace http_server
