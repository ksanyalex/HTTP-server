#include "server/item_store.hpp"

#include <atomic>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <thread>
#include <vector>

using namespace http_server;

void check(bool ok, const char* message) {
    if (!ok) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

void testLifecycle() {
    ItemStore store;
    const auto a = store.create("Book", 12);
    check(a.id == 1 && a.version == 1 && a.name == "Book" && a.value == 12,
          "create");
    auto snapshot = store.read(a.id);
    check(snapshot && snapshot->value == 12, "read");
    auto r = store.replace(a.id, "Pen", 20, 1);
    check(r.status == StoreStatus::Ok && r.item && r.item->name == "Pen" &&
          r.item->value == 20 && r.item->version == 2, "replace");
    r = store.replace(a.id, "Wrong", 0, 1);
    check(r.status == StoreStatus::VersionConflict && !r.item, "stale PUT");
    r = store.update(a.id, std::nullopt, 0);
    check(r.status == StoreStatus::Ok && r.item && r.item->name == "Pen" &&
          r.item->value == 0 && r.item->version == 3, "PATCH zero without version");
    r = store.update(a.id, std::string("Pencil"), std::nullopt, 3);
    check(r.status == StoreStatus::Ok && r.item && r.item->value == 0 &&
          r.item->version == 4 && r.item->name == "Pencil", "PATCH name");
    check(store.update(a.id, std::nullopt, 99, 3).status ==
          StoreStatus::VersionConflict, "stale PATCH");
    check(store.update(a.id, std::nullopt, std::nullopt).status ==
          StoreStatus::InvalidInput, "empty PATCH");
    r = store.increment(a.id, -5);
    check(r.status == StoreStatus::Ok && r.item && r.item->value == -5 &&
          r.item->version == 5, "negative delta");
    check(snapshot->name == "Book" && snapshot->version == 1, "snapshot is independent");
    check(store.remove(a.id) && !store.remove(a.id) && !store.read(a.id), "delete");
    check(store.increment(a.id, 1).status == StoreStatus::NotFound, "missing increment");
    check(store.replace(a.id, "X", 0).status == StoreStatus::NotFound, "missing replace");
    check(store.update(a.id, std::nullopt, 1).status == StoreStatus::NotFound, "missing update");
    check(store.create("New", 1).id > a.id, "ID not reused");
}

void testPagination() {
    ItemStore store;
    check(store.list(0, 10).empty(), "empty list");
    const auto a = store.create("A", 1);
    const auto b = store.create("B", 2);
    const auto c = store.create("C", 3);
    auto page = store.list(1, 1);
    check(page.size() == 1 && page[0].id == b.id, "pagination");
    check(store.remove(b.id), "delete middle item");
    page = store.list(0, 100);
    check(page.size() == 2 && page[0].id == a.id && page[1].id == c.id, "ordered list after delete");
    check(store.list(2, 1).empty() && store.list(0, 0).empty(), "pagination bounds");
    check(store.list(std::numeric_limits<std::size_t>::max(), 1).empty(), "large offset");
    check(store.list(0, std::numeric_limits<std::size_t>::max()).size() == 2, "large limit");
}

void testOverflow() {
    ItemStore store;
    const auto hi = store.create("High", std::numeric_limits<std::int64_t>::max());
    const auto lo = store.create("Low", std::numeric_limits<std::int64_t>::min());
    check(store.increment(hi.id, 1).status == StoreStatus::Overflow, "positive overflow");
    check(store.increment(lo.id, -1).status == StoreStatus::Overflow, "negative overflow");
    check(store.read(hi.id)->value == hi.value && store.read(hi.id)->version == 1, "overflow unchanged");
    check(store.read(lo.id)->value == lo.value && store.read(lo.id)->version == 1, "underflow unchanged");
}

void testConcurrentIncrement() {
    ItemStore store;
    const auto id = store.create("Counter", 0).id;
    constexpr int threads = 8, perThread = 12500;
    constexpr int total = threads * perThread;
    std::vector<std::atomic<int>> seen(total + 1);
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; ++t) {
        pool.emplace_back([&] {
            for (int i = 0; i < perThread; ++i) {
                const auto r = store.increment(id, 1);
                check(r.status == StoreStatus::Ok && r.item, "concurrent increment");
                const auto v = r.item->value;
                check(v > 0 && v <= total && r.item->version == static_cast<std::uint64_t>(v) + 1,
                      "increment snapshot");
                check(seen[static_cast<std::size_t>(v)].fetch_add(1) == 0, "duplicate increment result");
            }
        });
    }
    for (auto& thread : pool) thread.join();
    const auto result = store.read(id);
    check(result && result->value == total && result->version == total + 1, "final counter");
    for (int i = 1; i <= total; ++i) check(seen[i].load() == 1, "missing increment");
}

void testConcurrentCreateAndConflict() {
    ItemStore store;
    const auto id = store.create("Target", 0).id;
    std::atomic<int> successes{0};
    std::vector<std::thread> pool;
    for (int t = 0; t < 8; ++t) {
        pool.emplace_back([&] {
            const auto r = store.update(id, std::nullopt, 7, 1);
            if (r.status == StoreStatus::Ok) ++successes;
            else check(r.status == StoreStatus::VersionConflict, "concurrent conflict");
            for (int i = 0; i < 100; ++i) store.create("Item", i);
        });
    }
    for (auto& thread : pool) thread.join();
    check(successes == 1 && store.read(id)->version == 2, "one successful versioned write");
    const auto items = store.list(0, 1000);
    check(items.size() == 801 && store.size() == 801, "concurrent create count");
    for (std::size_t i = 0; i < items.size(); ++i) check(items[i].id == i + 1, "unique monotonic IDs");
}

void testConcurrentDeleteRead() {
    ItemStore store;
    const auto id = store.create("Target", 42).id;
    std::atomic<bool> start{false};
    std::vector<std::thread> pool;
    for (int t = 0; t < 4; ++t) {
        pool.emplace_back([&] {
            while (!start.load()) std::this_thread::yield();
            for (int i = 0; i < 10000; ++i) {
                auto item = store.read(id);
                if (item) check(item->id == id && item->value == 42 && item->name == "Target", "read snapshot");
            }
        });
    }
    start.store(true);
    check(store.remove(id), "concurrent delete");
    for (auto& thread : pool) thread.join();
    check(!store.read(id), "deleted item absent");
}

int main() {
    testLifecycle();
    testPagination();
    testOverflow();
    testConcurrentIncrement();
    testConcurrentCreateAndConflict();
    testConcurrentDeleteRead();
    std::cout << "All ItemStore tests passed\n";
}
