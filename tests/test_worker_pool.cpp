#include "server/worker_pool.hpp"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

using namespace http_server;

void test_basic_submit() {
    std::cout << "Test 1: Basic submit..." << std::endl;

    WorkerPool pool(4);
    std::atomic<int> counter{0};

    for (int i = 0; i < 100; ++i) {
        pool.submit([&counter]() {
            counter.fetch_add(1);
        });
    }

    pool.stop();

    if (counter.load() != 100) {
        std::cerr << "Error: counter should be 100, got "
                  << counter.load() << std::endl;
        std::exit(1);
    }

    std::cout << "[OK] Basic submit test passed" << std::endl;
}

void test_multiple_threads() {
    std::cout << "Test 2: Multiple threads..." << std::endl;

    WorkerPool pool(8);
    std::atomic<int> sum{0};

    for (int i = 1; i <= 1000; ++i) {
        pool.submit([&sum, i]() {
            sum.fetch_add(i);
        });
    }

    pool.stop();

    // Сумма 1..1000 = 500500
    if (sum.load() != 500500) {
        std::cerr << "Error: sum should be 500500, got "
                  << sum.load() << std::endl;
        std::exit(1);
    }

    std::cout << "[OK] Multiple threads test passed" << std::endl;
}

void test_stop_twice() {
    std::cout << "Test 3: Stop twice is safe..." << std::endl;

    WorkerPool pool(2);
    std::atomic<int> counter{0};
    pool.submit([&counter]() { counter.fetch_add(1); });
    pool.stop();
    pool.stop();  // второй раз не должен упасть или зависнуть

    if (counter.load() != 1) {
        std::cerr << "Error: counter should be 1, got "
                  << counter.load() << std::endl;
        std::exit(1);
    }

    std::cout << "[OK] Stop twice test passed" << std::endl;
}

void test_submit_after_stop() {
    std::cout << "Test 4: Submit after stop is ignored..." << std::endl;

    WorkerPool pool(2);
    std::atomic<int> counter{0};

    pool.submit([&counter]() { counter.fetch_add(1); });
    pool.stop();
    pool.submit([&counter]() { counter.fetch_add(1); });  // должна игнорироваться

    if (counter.load() != 1) {
        std::cerr << "Error: counter should be 1, got "
                  << counter.load() << std::endl;
        std::exit(1);
    }

    std::cout << "[OK] Submit after stop test passed" << std::endl;
}

void test_stop_waits_for_tasks() {
    std::cout << "Test 5: Stop waits for tasks to finish..." << std::endl;

    WorkerPool pool(2);
    std::atomic<int> counter{0};

    // Задачи с задержкой
    for (int i = 0; i < 5; ++i) {
        pool.submit([&counter]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            counter.fetch_add(1);
        });
    }

    pool.stop();  // должен дождаться выполнения всех задач

    if (counter.load() != 5) {
        std::cerr << "Error: counter should be 5, got "
                  << counter.load() << std::endl;
        std::exit(1);
    }

    std::cout << "[OK] Stop waits for tasks test passed" << std::endl;
}

void test_concurrent_submit_and_stop() {
    std::cout << "Test 6: Concurrent submit and stop..." << std::endl;

    WorkerPool pool(4);
    std::atomic<int> counter{0};
    std::atomic<bool> done{false};

    // Один поток постоянно submit'ит задачи
    std::thread submitter([&pool, &counter, &done]() {
        while (!done.load()) {
            pool.submit([&counter]() {
                counter.fetch_add(1);
            });
        }
    });

    // Даём поработать 50 мс
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    done.store(true);
    submitter.join();

    pool.stop();

    // Просто проверяем, что не упало и не зависло, и что хотя бы часть задач выполнилась
    if (counter.load() == 0) {
        std::cerr << "Error: no tasks were executed" << std::endl;
        std::exit(1);
    }

    std::cout << "[OK] Concurrent submit and stop test passed (executed "
              << counter.load() << " tasks)" << std::endl;
}

int main() {
    std::cout << "=== Running WorkerPool tests ===" << std::endl;

    test_basic_submit();
    test_multiple_threads();
    test_stop_twice();
    test_submit_after_stop();
    test_stop_waits_for_tasks();
    test_concurrent_submit_and_stop();

    std::cout << "=== All WorkerPool tests passed ===" << std::endl;
    return 0;
}
