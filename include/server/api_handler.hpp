
#pragma once

#include "server/http_request.hpp"
#include "server/http_response.hpp"
#include "server/item_store.hpp"

namespace http_server {

HttpResponse handleApiRequest(
    const HttpRequest& request,
    ItemStore& store
);

} // namespace http_server
