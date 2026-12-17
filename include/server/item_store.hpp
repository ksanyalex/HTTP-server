#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace http_server {

struct Item {
    std::uint64_t id = 0;
    std::string name;
    std::int64_t value = 0;
    std::uint64_t version = 1;
};

enum class StoreStatus { Ok, NotFound, VersionConflict, InvalidInput, Overflow };

struct StoreResult {
    StoreStatus status;
    std::optional<Item> item;
};

class ItemStore {
public:
    Item create(const std::string& name, std::int64_t value);
    std::optional<Item> read(std::uint64_t id) const;
    std::vector<Item> list(std::size_t offset, std::size_t limit) const;
    StoreResult replace(std::uint64_t id, const std::string& name,
                        std::int64_t value,
                        std::optional<std::uint64_t> version = std::nullopt);
    StoreResult update(std::uint64_t id,
                       const std::optional<std::string>& name,
                       std::optional<std::int64_t> value,
                       std::optional<std::uint64_t> version = std::nullopt);
    bool remove(std::uint64_t id);
    StoreResult increment(std::uint64_t id, std::int64_t delta);
    std::size_t size() const;

private:
    mutable std::mutex mutex_;
    std::map<std::uint64_t, Item> items_;
    std::uint64_t next_id_ = 1;
};

}  // namespace http_server
