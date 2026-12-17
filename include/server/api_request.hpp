
#pragma once

#include "server/router.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace http_server {

struct ApiInput {
    std::size_t offset = 0;
    std::size_t limit = 100;

    std::optional<std::string> name;
    std::optional<std::int64_t> value;
    std::optional<std::uint64_t> version;
    std::optional<std::int64_t> delta;
};

struct InputResult {
    ApiInput input;
    std::string_view error;
};

InputResult parseApiInput(const HttpRequest& request, Route route);

} // namespace http_server
