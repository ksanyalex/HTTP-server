
#include "server/worker_pool.hpp"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <latch>
#include <thread>
#include <vector>

using http_server::WorkerPool;

void check(bool ok, const char* message) {
    if (!ok) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

void submitEventually(WorkerPool& pool, int value) {
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::seconds(10);

    while (!pool.submit(value)) {
        check(std::chrono::steady_clock::now() < deadline,
              "Submit timeout");

        std::this_thread::yield();
    }
}

void test_basic_submit() {
    std::atomic<int> counter{0};

    WorkerPool pool(4, [&](int) {
        counter.fetch_add(1);
    });

    for (int i = 0; i < 100; ++i) {
        submitEventually(pool, i);
    }

    pool.stop();

    check(counter.load() == 100, "Basic submit");
}

void test_multiple_threads() {
    constexpr int total = 1000;

    std::atomic<int> sum{0};
    std::vector<std::atomic<int>> seen(total);

    WorkerPool pool(8, [&](int value) {
        check(value >= 1 && value <= total, "Task range");
        check(seen[value - 1].fetch_add(1) == 0,
              "Duplicate task");

        sum.fetch_add(value);
    }, 32);

    for (int i = 1; i <= total; ++i) {
        submitEventually(pool, i);
    }

    pool.stop();

    check(sum.load() == 500500, "Task sum");

    for (auto& count : seen) {
        check(count.load() == 1, "Lost task");
    }
}

void test_stop_twice() {
    std::atomic<int> counter{0};

    WorkerPool pool(2, [&](int) {
        counter.fetch_add(1);
    });

    submitEventually(pool, 1);

    pool.stop();
    pool.stop();

    check(counter.load() == 1, "Stop twice");
}

void test_submit_after_stop() {
    std::atomic<int> counter{0};

    WorkerPool pool(2, [&](int) {
        counter.fetch_add(1);
    });

    submitEventually(pool, 1);

    pool.stop();

    check(!pool.submit(2), "Reject after stop");
    check(counter.load() == 1, "No tasks after stop");
}

void test_stop_waits_for_tasks() {
    std::atomic<int> counter{0};

    WorkerPool pool(2, [&](int) {
        std::this_thread::sleep_for(
            std::chrono::milliseconds(10));

        counter.fetch_add(1);
    });

    for (int i = 0; i < 5; ++i) {
        submitEventually(pool, i);
    }

    pool.stop();

    check(counter.load() == 5, "Stop drains tasks");
}

void test_concurrent_submit_and_stop() {
    std::atomic<int> accepted{0};
    std::atomic<int> executed{0};
    std::atomic<bool> done{false};

    std::latch first(1);

    WorkerPool pool(4, [&](int) {
        executed.fetch_add(1);
    }, 32);

    std::thread submitter([&] {
        submitEventually(pool, 0);
        accepted.fetch_add(1);
        first.count_down();

        while (!done.load()) {
            if (pool.submit(1)) {
                accepted.fetch_add(1);
            } else {
                std::this_thread::yield();
            }
        }
    });

    first.wait();

    std::this_thread::sleep_for(
        std::chrono::milliseconds(20));

    pool.stop();

    done.store(true);
    submitter.join();

    check(accepted.load() == executed.load(),
          "Concurrent stop loses tasks");

    check(!pool.submit(2), "Closed pool");
}

void test_full_queue() {
    std::latch entered(1);
    std::latch release(1);

    std::atomic<int> sum{0};

    WorkerPool pool(1, [&](int value) {
        if (value == 1) {
            entered.count_down();
            release.wait();
        }

        sum.fetch_add(value);
    }, 2);

    submitEventually(pool, 1);
    entered.wait();

    check(pool.submit(2), "First queued task");
    check(pool.submit(3), "Second queued task");
    check(!pool.submit(4), "Reject full queue");

    release.count_down();

    pool.stop();

    check(sum.load() == 6, "Full queue drain");
}

void test_parallel_workers() {
    std::latch entered(4);
    std::latch release(1);

    WorkerPool pool(4, [&](int) {
        entered.count_down();
        release.wait();
    });

    for (int i = 0; i < 4; ++i) {
        submitEventually(pool, i);
    }

    entered.wait();
    release.count_down();

    pool.stop();
}

int main() {
    test_basic_submit();
    test_multiple_threads();
    test_stop_twice();
    test_submit_after_stop();
    test_stop_waits_for_tasks();
    test_concurrent_submit_and_stop();
    test_full_queue();
    test_parallel_workers();

    std::cout << "All WorkerPool tests passed\n";
}
