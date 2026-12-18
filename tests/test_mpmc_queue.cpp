
#include "server/mpmc_queue.hpp"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <thread>
#include <vector>

using http_server::MpmcQueue;

void check(bool ok, const char* message) {
    if (!ok) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

void testSequential() {
    MpmcQueue queue(3, 1);

    int value = -1;

    check(!queue.try_pop(value, 0), "Initially empty");
    check(value == -1, "Failed pop leaves value unchanged");

    for (int round = 0; round < 1000; ++round) {
        for (int i = 1; i <= 3; ++i) {
            check(queue.try_push(i, 0), "Push");
        }

        check(!queue.try_push(4, 0), "Full queue");

        for (int i = 1; i <= 3; ++i) {
            check(queue.try_pop(value, 0) && value == i, "FIFO");
        }

        check(!queue.try_pop(value, 0), "Empty again");
    }
}

void testConcurrent(std::size_t capacity, int consumers) {
    constexpr int producers = 4;
    constexpr int per_producer = 10000;
    constexpr int total = producers * per_producer;

    MpmcQueue queue(capacity, producers + consumers);

    std::vector<std::atomic<int>> seen(total);
    std::vector<int> last(producers, -1);

    std::atomic<int> received{0};
    std::atomic<bool> start{false};

    std::vector<std::thread> threads;

    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::seconds(30);

    for (int p = 0; p < producers; ++p) {
        threads.emplace_back([&, p] {
            while (!start.load()) std::this_thread::yield();

            for (int i = 0; i < per_producer; ++i) {
                while (!queue.try_push(p * per_producer + i, p)) {
                    check(std::chrono::steady_clock::now() < deadline,
                          "Producer timeout");

                    std::this_thread::yield();
                }
            }
        });
    }

    for (int c = 0; c < consumers; ++c) {
        threads.emplace_back([&, c] {
            while (!start.load()) std::this_thread::yield();

            while (received.load() < total) {
                int value;

                if (queue.try_pop(value, producers + c)) {
                    check(value >= 0 && value < total, "Value range");
                    check(seen[value].fetch_add(1) == 0, "Duplicate");

                    if (consumers == 1) {
                        const int p = value / per_producer;
                        const int i = value % per_producer;

                        check(i == last[p] + 1, "Producer FIFO");

                        last[p] = i;
                    }

                    received.fetch_add(1);
                } else {
                    check(std::chrono::steady_clock::now() < deadline,
                          "Consumer timeout");

                    std::this_thread::yield();
                }
            }
        });
    }

    start.store(true);

    for (auto& thread : threads) thread.join();

    check(received.load() == total, "Received all tasks");

    for (auto& count : seen) {
        check(count.load() == 1, "Exactly once");
    }

    int value;

    check(!queue.try_pop(value, 0), "Empty after concurrency");
}

int main() {
    testSequential();

    testConcurrent(1, 4);
    testConcurrent(3, 4);
    testConcurrent(128, 4);
    testConcurrent(128, 1);

    std::cout << "All MPMC queue tests passed\n";
}
