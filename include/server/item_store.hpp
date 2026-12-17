#pragma once
#include <cstddef>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

namespace http_server {

// Один объект в хранилище
struct Item {
    int id = 0;
    int version = 0;
    std::string data;
};

// Потокобезопасное хранилище объектов
class ItemStore {
public:
    ItemStore() = default;

    // Создать объект, вернуть его id
    int create(const std::string& data);

    // Прочитать объект по id
    std::optional<Item> read(int id) const;

    // Обновить объект, проверяя version (оптимистичная блокировка)
    bool update(int id, const std::string& new_data, int expected_version);

    // Удалить объект по id
    bool remove(int id);

    // Количество объектов
    std::size_t size() const;

private:
    mutable std::mutex mutex_;
    std::unordered_map<int, Item> items_;
    int next_id_ = 1;
};

}  // namespace http_server
