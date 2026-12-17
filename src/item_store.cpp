#include "server/item_store.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace http_server {

namespace {
void checkVersionOverflow(const Item& item) {
    if (item.version == std::numeric_limits<std::uint64_t>::max()) {
        throw std::overflow_error("Item version exhausted");
    }
}
}  // namespace

Item ItemStore::create(const std::string& name, std::int64_t value) {
    std::lock_guard lock(mutex_);
    if (next_id_ == 0) {
        throw std::overflow_error("Item IDs exhausted");
    }
    Item item{next_id_, name, value, 1};
    items_.emplace(item.id, item);
    ++next_id_;  // unsigned wrap to 0 marks exhaustion
    return item;
}

std::optional<Item> ItemStore::read(std::uint64_t id) const {
    std::lock_guard lock(mutex_);
    const auto it = items_.find(id);
    if (it == items_.end()) return std::nullopt;
    return it->second;
}

std::vector<Item> ItemStore::list(std::size_t offset, std::size_t limit) const {
    std::lock_guard lock(mutex_);
    std::vector<Item> result;
    if (offset >= items_.size() || limit == 0) return result;
    result.reserve(std::min(limit, items_.size() - offset));
    auto it = items_.begin();
    for (std::size_t i = 0; i < offset; ++i) ++it;
    while (it != items_.end() && result.size() < limit) {
        result.push_back(it->second);
        ++it;
    }
    return result;
}

StoreResult ItemStore::replace(std::uint64_t id, const std::string& name,
                               std::int64_t value,
                               std::optional<std::uint64_t> version) {
    return update(id, name, value, version);
}

StoreResult ItemStore::update(std::uint64_t id,
                              const std::optional<std::string>& name,
                              std::optional<std::int64_t> value,
                              std::optional<std::uint64_t> version) {
    std::lock_guard lock(mutex_);
    const auto it = items_.find(id);
    if (it == items_.end()) return {StoreStatus::NotFound, std::nullopt};
    Item& item = it->second;
    if (version && *version != item.version) {
        return {StoreStatus::VersionConflict, std::nullopt};
    }
    if (!name && !value) return {StoreStatus::InvalidInput, std::nullopt};
    checkVersionOverflow(item);
    Item updated = item;
    if (name) updated.name = *name;
    if (value) updated.value = *value;
    ++updated.version;
    item = updated;
    return {StoreStatus::Ok, std::move(updated)};
}

bool ItemStore::remove(std::uint64_t id) {
    std::lock_guard lock(mutex_);
    return items_.erase(id) != 0;
}

StoreResult ItemStore::increment(std::uint64_t id, std::int64_t delta) {
    std::lock_guard lock(mutex_);
    const auto it = items_.find(id);
    if (it == items_.end()) return {StoreStatus::NotFound, std::nullopt};
    Item& item = it->second;
    constexpr auto min = std::numeric_limits<std::int64_t>::min();
    constexpr auto max = std::numeric_limits<std::int64_t>::max();
    if ((delta > 0 && item.value > max - delta) ||
        (delta < 0 && item.value < min - delta)) {
        return {StoreStatus::Overflow, std::nullopt};
    }
    checkVersionOverflow(item);
    Item updated = item;
    updated.value += delta;
    ++updated.version;
    item = updated;
    return {StoreStatus::Ok, std::move(updated)};
}

std::size_t ItemStore::size() const {
    std::lock_guard lock(mutex_);
    return items_.size();
}

}  // namespace http_server
