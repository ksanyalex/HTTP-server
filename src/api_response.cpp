
#include "server/api_response.hpp"

#include <string>

namespace http_server {

HttpResponse makeJsonResponse(
    int status,
    const nlohmann::json& body,
    bool keep_alive
) {
    HttpResponse response;

    response.status = status;
    response.body = body.dump();
    response.keep_alive = keep_alive;

    return response;
}

HttpResponse makeErrorResponse(
    int status,
    std::string_view message,
    bool keep_alive
) {
    const nlohmann::json body = {
        {"error", std::string(message)}
    };

    return makeJsonResponse(
        status,
        body,
        keep_alive
    );
}

HttpResponse makeNoContentResponse(
    bool keep_alive
) {
    HttpResponse response;

    response.status = 204;
    response.body.clear();
    response.keep_alive = keep_alive;

    return response;
}

HttpResponse makeMethodNotAllowedResponse(
    std::string_view allow,
    bool keep_alive
) {
    auto response = makeErrorResponse(
        405,
        "Method Not Allowed",
        keep_alive
    );

    response.headers.emplace_back(
        "Allow",
        std::string(allow)
    );

    return response;
}

} // namespace http_server
