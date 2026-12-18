
#include "server/api_handler.hpp"
#include "server/api_request.hpp"
#include "server/api_response.hpp"
#include "server/router.hpp"

#include <exception>

namespace http_server {
namespace {

using json = nlohmann::json;

json itemToJson(const Item& item) {
    return {
        {"id", item.id},
        {"name", item.name},
        {"value", item.value},
        {"version", item.version}
    };
}

HttpResponse storeResponse(
    const StoreResult& result,
    bool keep_alive
) {
    switch (result.status) {
        case StoreStatus::Ok:
            if (result.item) {
                return makeJsonResponse(
                    200,
                    itemToJson(*result.item),
                    keep_alive
                );
            }
            break;

        case StoreStatus::NotFound:
            return makeErrorResponse(
                404, "Not Found", keep_alive
            );

        case StoreStatus::VersionConflict:
            return makeErrorResponse(
                409, "Version conflict", keep_alive
            );

        case StoreStatus::InvalidInput:
            return makeErrorResponse(
                400, "Bad Request", keep_alive
            );

        case StoreStatus::Overflow:
            return makeErrorResponse(
                400, "Integer overflow", keep_alive
            );
    }

    return makeErrorResponse(
        500, "Internal Server Error", keep_alive
    );
}

} // namespace

HttpResponse handleApiRequest(
    const HttpRequest& request,
    ItemStore& store
) {
    const bool keep_alive = request.keep_alive;

    try {
        const auto match = Router::match(request);

        if (match.route == Route::NotFound) {
            return makeErrorResponse(
                404, "Not Found", keep_alive
            );
        }

        if (match.route == Route::MethodNotAllowed) {
            return makeMethodNotAllowedResponse(
                match.allow, keep_alive
            );
        }

        const auto parsed =
            parseApiInput(request, match.route);

        if (!parsed.error.empty()) {
            return makeErrorResponse(
                400, parsed.error, keep_alive
            );
        }

        const auto& input = parsed.input;

        switch (match.route) {

            case Route::Health:
                return makeJsonResponse(
                    200,
                    {{"status", "ok"}},
                    keep_alive
                );

            case Route::ListItems: {
                const auto items =
                    store.list(input.offset, input.limit);

                json body = json::array();

                for (const auto& item : items) {
                    body.push_back(itemToJson(item));
                }

                return makeJsonResponse(
                    200, body, keep_alive
                );
            }

            case Route::GetItem: {
                const auto item = store.read(match.id);

                if (!item) {
                    return makeErrorResponse(
                        404, "Not Found", keep_alive
                    );
                }

                return makeJsonResponse(
                    200, itemToJson(*item), keep_alive
                );
            }

            case Route::CreateItem: {
                const auto item = store.create(
                    *input.name,
                    *input.value
                );

                return makeJsonResponse(
                    201, itemToJson(item), keep_alive
                );
            }

            case Route::ReplaceItem:
                return storeResponse(
                    store.replace(
                        match.id,
                        *input.name,
                        *input.value,
                        input.version
                    ),
                    keep_alive
                );

            case Route::UpdateItem:
                return storeResponse(
                    store.update(
                        match.id,
                        input.name,
                        input.value,
                        input.version
                    ),
                    keep_alive
                );

            case Route::DeleteItem:
                if (!store.remove(match.id)) {
                    return makeErrorResponse(
                        404, "Not Found", keep_alive
                    );
                }

                return makeNoContentResponse(keep_alive);

            case Route::IncrementItem:
                return storeResponse(
                    store.increment(
                        match.id,
                        *input.delta
                    ),
                    keep_alive
                );

            default:
                return makeErrorResponse(
                    500, "Internal Server Error", keep_alive
                );
        }

    } catch (const std::exception&) {
        return makeErrorResponse(
            500, "Internal Server Error", false
        );
    }
}

} // namespace http_server
