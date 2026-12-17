#include "server/item_store.hpp"

#include <atomic>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

using namespace http_server;

void test_create_and_read() {
    std::cout << "Test 1: Create and read item..." << std::endl;
    ItemStore store;
    int id = store.create("hello");
    auto item = store.read(id);
    if (!item.has_value() || item->id != id ||
        item->data != "hello" || item->version != 0) {
        std::cerr << "Error: create/read mismatch" << std::endl;
        std::exit(1);
    }
    std::cout << "[OK] Create and read test passed" << std::endl;
}

void test_read_not_found() {
    std::cout << "Test 2: Read non-existent item..." << std::endl;
    ItemStore store;
    if (store.read(999).has_value()) {
        std::cerr << "Error: should return nullopt" << std::endl;
        std::exit(1);
    }
    std::cout << "[OK] Read not found test passed" << std::endl;
}

void test_update() {
    std::cout << "Test 3: Update item..." << std::endl;
    ItemStore store;
    int id = store.create("old");
    if (!store.update(id, "new", 0)) {
        std::cerr << "Error: update should succeed" << std::endl;
        std::exit(1);
    }
    auto item = store.read(id);
    if (!item.has_value() || item->data != "new" || item->version != 1) {
        std::cerr << "Error: update failed" << std::endl;
        std::exit(1);
    }
    std::cout << "[OK] Update test passed" << std::endl;
}

void test_update_wrong_version() {
    std::cout << "Test 4: Update with wrong version..." << std::endl;
    ItemStore store;
    int id = store.create("data");
    if (store.update(id, "new", 5)) {
        std::cerr << "Error: should reject wrong version" << std::endl;
        std::exit(1);
    }
    auto item = store.read(id);
    if (!item.has_value() || item->data != "data") {
        std::cerr << "Error: data should not change" << std::endl;
        std::exit(1);
    }
    std::cout << "[OK] Wrong version test passed" << std::endl;
}

void test_remove() {
    std::cout << "Test 5: Remove item..." << std::endl;
    ItemStore store;
    int id = store.create("temp");
    if (!store.remove(id)) {
        std::cerr << "Error: remove should succeed" << std::endl;
        std::exit(1);
    }
    if (store.read(id).has_value()) {
        std::cerr << "Error: item should be gone" << std::endl;
        std::exit(1);
    }
    std::cout << "[OK] Remove test passed" << std::endl;
}

void test_remove_not_found() {
    std::cout << "Test 6: Remove non-existent item..." << std::endl;
    ItemStore store;
    if (store.remove(999)) {
        std::cerr << "Error: should return false" << std::endl;
        std::exit(1);
    }
    std::cout << "[OK] Remove not found test passed" << std::endl;
}

void test_multiple_items() {
    std::cout << "Test 7: Multiple items..." << std::endl;
    ItemStore store;
    int id1 = store.create("first");
    int id2 = store.create("second");
    int id3 = store.create("third");
    if (store.size() != 3 || id1 == id2 || id2 == id3 || id1 == id3) {
        std::cerr << "Error: ids/size wrong" << std::endl;
        std::exit(1);
    }
    std::cout << "[OK] Multiple items test passed" << std::endl;
}

// Тест 8. Потокобезопасность: конкурентный create
// 8 потоков по 100 раз create -> 800 объектов, id 1..800 без пропусков
void test_thread_safety_create() {
    std::cout << "Test 8: Thread safety (concurrent create)..." << std::endl;
    ItemStore store;
    const int threads = 8;
    const int per_thread = 100;
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; ++t) {
        pool.emplace_back([&store, per_thread]() {
            for (int i = 0; i < per_thread; ++i) {
                store.create("data");
            }
        });
    }
    for (std::thread& th : pool) {
        th.join();
    }
    if (store.size() != static_cast<std::size_t>(threads * per_thread)) {
        std::cerr << "Error: size should be " << threads * per_thread
                  << ", got " << store.size() << std::endl;
        std::exit(1);
    }
    // все id 1..800 должны существовать (нет дублей/пропусков)
    for (int i = 1; i <= threads * per_thread; ++i) {
        if (!store.read(i).has_value()) {
            std::cerr << "Error: id " << i << " missing (race on next_id_)"
                      << std::endl;
            std::exit(1);
        }
    }
    std::cout << "[OK] Thread safety create test passed" << std::endl;
}

// Тест 9. Потокобезопасность: смешанные операции без краша
// 4 потока create+read+update+remove одновременно
void test_thread_safety_mixed() {
    std::cout << "Test 9: Thread safety (mixed ops)..." << std::endl;
    ItemStore store;
    std::atomic<int> ok{0};
    const int threads = 4;
    const int ops = 200;
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; ++t) {
        pool.emplace_back([&store, &ok, ops, t]() {
            for (int i = 0; i < ops; ++i) {
                int id = store.create("x");
                auto item = store.read(id);
                if (item.has_value()) {
                    if (store.update(id, "y", item->version)) {
                        ok.fetch_add(1);
                    }
                }
                store.remove(id + t);
            }
        });
    }
    for (std::thread& th : pool) {
        th.join();
    }
    // просто проверяем, что не упало и не зависло
    std::cout << "[OK] Thread safety mixed test passed (ok="
              << ok.load() << ")" << std::endl;
}

int main() {
    std::cout << "=== Running ItemStore tests ===" << std::endl;
    test_create_and_read();
    test_read_not_found();
    test_update();
    test_update_wrong_version();
    test_remove();
    test_remove_not_found();
    test_multiple_items();
    test_thread_safety_create();
    test_thread_safety_mixed();
    std::cout << "=== All ItemStore tests passed ===" << std::endl;
    return 0;
}
