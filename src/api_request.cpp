
#include "server/api_request.hpp"

#include <nlohmann/json.hpp>
#include <charconv>
#include <limits>
#include <system_error>

namespace http_server {
namespace {

using json = nlohmann::json;

bool parsePagination(std::string_view query, ApiInput& input) {
    bool has_offset = false;
    bool has_limit = false;

    while (!query.empty()) {
        const auto amp = query.find('&');
        const auto part = query.substr(0, amp);
        const auto eq = part.find('=');

        if (eq == std::string_view::npos) return false;

        const auto key = part.substr(0, eq);
        const auto text = part.substr(eq + 1);

        if (text.empty()) return false;

        std::size_t value = 0;
        const auto end = text.data() + text.size();

        const auto [ptr, ec] =
            std::from_chars(text.data(), end, value);

        if (ec != std::errc{} || ptr != end) return false;

        if (key == "offset" && !has_offset) {
            input.offset = value;
            has_offset = true;
        } else if (key == "limit" && !has_limit) {
            input.limit = value;
            has_limit = true;
        } else {
            return false;
        }

        if (amp == std::string_view::npos) break;

        query.remove_prefix(amp + 1);

        if (query.empty()) return false;
    }

    return true;
}

bool readInteger(const json& field, std::int64_t& value) {
    if (field.is_string()) {
        try {
            const auto text = field.get<std::string>();
            std::size_t pos = 0;

            value = std::stoll(text, &pos);
            return pos == text.size();
        } catch (const std::exception&) {
            return false;
        }
    }
    if (field.is_number_unsigned()) {
        const auto number = field.get<std::uint64_t>();

        if (number > static_cast<std::uint64_t>(
                std::numeric_limits<std::int64_t>::max())) {
            return false;
        }

        value = static_cast<std::int64_t>(number);
        return true;
    }

    if (!field.is_number_integer()) return false;

    value = field.get<std::int64_t>();
    return true;
}

bool readVersion(const json& field, std::uint64_t& version) {
    if (field.is_number_unsigned()) {
        version = field.get<std::uint64_t>();
        return true;
    }

    if (!field.is_number_integer()) return false;

    const auto number = field.get<std::int64_t>();

    if (number < 0) return false;

    version = static_cast<std::uint64_t>(number);
    return true;
}

} // namespace

InputResult parseApiInput(const HttpRequest& request, Route route) {
    InputResult result;
    auto& input = result.input;

    if (route == Route::ListItems) {
        if (!parsePagination(request.query, input)) {
            result.error = "Bad Request";
        }

        return result;
    }

    if (route != Route::CreateItem &&
        route != Route::ReplaceItem &&
        route != Route::UpdateItem &&
        route != Route::IncrementItem) {
        return result;
    }

    const auto data = json::parse(request.body, nullptr, false);

    if (data.is_discarded()) {
        result.error = "Invalid JSON";
        return result;
    }

    if (!data.is_object()) {
        result.error = "Bad Request";
        return result;
    }

    if (route == Route::IncrementItem) {
        std::int64_t delta;

        if (!data.contains("delta") ||
            !readInteger(data["delta"], delta)) {
            result.error = "Bad Request";
            return result;
        }

        input.delta = delta;
        return result;
    }

    if (data.contains("name")) {
        if (!data["name"].is_string()) {
            result.error = "Bad Request";
            return result;
        }

        input.name = data["name"].get<std::string>();
    }

    if (data.contains("value")) {
        std::int64_t value;

        if (!readInteger(data["value"], value)) {
            result.error = "Bad Request";
            return result;
        }

        input.value = value;
    }

    if ((route == Route::ReplaceItem ||
         route == Route::UpdateItem) &&
        data.contains("version")) {

        std::uint64_t version;

        if (!readVersion(data["version"], version)) {
            result.error = "Bad Request";
            return result;
        }

        input.version = version;
    }

    if (route == Route::CreateItem ||
        route == Route::ReplaceItem) {

        if (!input.name || !input.value) {
            result.error = "Bad Request";
        }
    }

    if (route == Route::UpdateItem &&
        !input.name && !input.value) {
        result.error = "Bad Request";
    }

    return result;
}

} // namespace http_server
