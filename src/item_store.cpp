#include "server/item_store.hpp"

namespace http_server {

int ItemStore::create(const std::string& data) {
    std::lock_guard<std::mutex> lock(mutex_);
    Item item;
    item.id = next_id_;
    item.version = 0;
    item.data = data;
    items_[next_id_] = item;
    return next_id_++;
}

std::optional<Item> ItemStore::read(int id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = items_.find(id);
    if (it == items_.end()) {
        return std::nullopt;
    }
    return it->second;
}

bool ItemStore::update(int id, const std::string& new_data, int expected_version) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = items_.find(id);
    if (it == items_.end()) {
        return false;
    }
    if (it->second.version != expected_version) {
        return false;  // version не совпал — конфликт
    }
    it->second.data = new_data;
    it->second.version++;
    return true;
}

bool ItemStore::remove(int id) {
    std::lock_guard<std::mutex> lock(mutex_);
    return items_.erase(id) > 0;
}

std::size_t ItemStore::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return items_.size();
}

}  // namespace http_server
